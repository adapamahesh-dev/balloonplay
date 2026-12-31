#include "Renderer.h"

#include <algorithm>
#include <android/log.h>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <jni.h>
#include <atomic>

#include <game-activity/native_app_glue/android_native_app_glue.h>

namespace {
const char *kVertexShader = R"(#version 300 es
in vec2 aPosition;
in vec4 aColor;
in vec2 aTexCoord;
in float aTextured;
uniform vec2 uResolution;
out vec4 vColor;
out vec2 vTexCoord;
out float vTextured;
void main() {
    vec2 clip = (aPosition / uResolution) * 2.0 - 1.0;
    gl_Position = vec4(clip.x, -clip.y, 0.0, 1.0);
    vColor = aColor;
    vTexCoord = aTexCoord;
    vTextured = aTextured;
})";

const char *kFragmentShader = R"(#version 300 es
precision highp float;
in vec4 vColor;
in vec2 vTexCoord;
in float vTextured;
uniform sampler2D uAtlas;
out vec4 outColor;
void main() {
    float coverage = vTextured > 0.5 ? texture(uAtlas, vTexCoord).r : 1.0;
    outColor = vec4(vColor.rgb, vColor.a * coverage);
})";

constexpr int kAtlasColumns = 16;
constexpr int kCellWidth = 96;
constexpr int kCellHeight = 144;
constexpr int kAtlasWidth = kAtlasColumns * kCellWidth;
constexpr int kAtlasHeight = 6 * kCellHeight;

GLuint compileShader(GLenum type, const char *source) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}
}

Renderer::Renderer(android_app *app) : app_(app) {
    if (app_->activity->internalDataPath != nullptr) {
        savePath_ = std::string(app_->activity->internalDataPath) + "/save_data.bin";
        legacyPath_ = std::string(app_->activity->internalDataPath) + "/mode_high_scores.bin";
    }
    if (app_->activity->internalDataPath != nullptr)
        themePath_ = std::string(app_->activity->internalDataPath) + "/theme.bin";
    loadSave();
    loadTheme();
    audio_.setEnabled(save_.soundOn != 0);
    audio_.start();
    initRenderer();
}

Renderer::~Renderer() {
    if (screen_ == Screen::Playing || screen_ == Screen::Paused) writeSave();
    audio_.stop();
    if (glyphAtlas_ != 0) glDeleteTextures(1, &glyphAtlas_);
    if (program_ != 0) {
        glDeleteProgram(program_);
    }
    if (display_ != EGL_NO_DISPLAY) {
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (context_ != EGL_NO_CONTEXT) eglDestroyContext(display_, context_);
        if (surface_ != EGL_NO_SURFACE) eglDestroySurface(display_, surface_);
        eglTerminate(display_);
    }
}

void Renderer::initRenderer() {
    constexpr EGLint attributes[] = {
            EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE
    };
    display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(display_, nullptr, nullptr);

    EGLint count = 0;
    eglChooseConfig(display_, attributes, nullptr, 0, &count);
    std::vector<EGLConfig> configs(count);
    eglChooseConfig(display_, attributes, configs.data(), count, &count);
    EGLConfig config = configs.front();

    surface_ = eglCreateWindowSurface(display_, config, app_->window, nullptr);
    constexpr EGLint contextAttributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    context_ = eglCreateContext(display_, config, EGL_NO_CONTEXT, contextAttributes);
    assert(eglMakeCurrent(display_, surface_, surface_, context_) == EGL_TRUE);

    GLuint vertex = compileShader(GL_VERTEX_SHADER, kVertexShader);
    GLuint fragment = compileShader(GL_FRAGMENT_SHADER, kFragmentShader);
    program_ = glCreateProgram();
    glAttachShader(program_, vertex);
    glAttachShader(program_, fragment);
    glLinkProgram(program_);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    positionAttribute_ = glGetAttribLocation(program_, "aPosition");
    colorAttribute_ = glGetAttribLocation(program_, "aColor");
    resolutionUniform_ = glGetUniformLocation(program_, "uResolution");
    texCoordAttribute_ = glGetAttribLocation(program_, "aTexCoord");
    texturedAttribute_ = glGetAttribLocation(program_, "aTextured");
    atlasUniform_ = glGetUniformLocation(program_, "uAtlas");
    initGlyphAtlas();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

namespace {
std::atomic<int> gAdResult{0};
}

extern "C" JNIEXPORT void JNICALL
Java_com_msd_baloonplay_MainActivity_nativeAdResult(JNIEnv *, jobject, jint result) {
    gAdResult = result;
}

bool Renderer::requestRewardedAd() {
    JavaVM *vm = app_->activity->vm;
    JNIEnv *env = nullptr;
    bool attached = false;
    if (vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) return false;
        attached = true;
    }
    bool ok = false;
    if (env != nullptr) {
        jobject activity = app_->activity->javaGameActivity;
        jclass cls = env->GetObjectClass(activity);
        jmethodID method = cls != nullptr ? env->GetMethodID(cls, "showRewardedAd", "()V") : nullptr;
        if (method != nullptr) {
            gAdResult = 0;
            env->CallVoidMethod(activity, method);
            ok = !env->ExceptionCheck();
        }
        if (env->ExceptionCheck()) env->ExceptionClear();
    }
    if (attached) vm->DetachCurrentThread();
    return ok;
}

void Renderer::initGlyphAtlas() {
    JavaVM *vm = app_->activity->vm;
    JNIEnv *env = nullptr;
    bool attached = false;
    const jint state = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6);
    if (state == JNI_EDETACHED) {
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK) env = nullptr;
        else attached = true;
    } else if (state != JNI_OK) {
        env = nullptr;
    }

    std::vector<uint8_t> pixels;
    if (env != nullptr) {
        jobject activity = app_->activity->javaGameActivity;
        jclass cls = env->GetObjectClass(activity);
        jmethodID method = cls != nullptr
                           ? env->GetMethodID(cls, "createGlyphAtlas", "()[B") : nullptr;
        jbyteArray atlas = method != nullptr
                           ? static_cast<jbyteArray>(env->CallObjectMethod(activity, method)) : nullptr;
        if (!env->ExceptionCheck() && atlas != nullptr &&
            env->GetArrayLength(atlas) == kAtlasWidth * kAtlasHeight) {
            pixels.resize(kAtlasWidth * kAtlasHeight);
            env->GetByteArrayRegion(atlas, 0, static_cast<jsize>(pixels.size()),
                                    reinterpret_cast<jbyte *>(pixels.data()));
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            pixels.clear();
        }
        if (atlas != nullptr) env->DeleteLocalRef(atlas);
        if (cls != nullptr) env->DeleteLocalRef(cls);
        if (attached) vm->DetachCurrentThread();
    }
    if (pixels.empty()) {
        __android_log_print(ANDROID_LOG_WARN, "Renderer", "System font atlas unavailable; using fallback");
        return;
    }
    glyphWidths_[0] = .35f;
    for (int index = 1; index < 95; ++index) {
        const int cellX = (index % kAtlasColumns) * kCellWidth;
        const int cellY = (index / kAtlasColumns) * kCellHeight;
        int right = 8;
        for (int y = 0; y < kCellHeight; ++y)
            for (int x = 0; x < kCellWidth; ++x)
                if (pixels[(cellY + y) * kAtlasWidth + cellX + x] > 8)
                    right = std::max(right, x);
        glyphWidths_[index] = static_cast<float>(right - 7) / 96.0f;
    }

    glGenTextures(1, &glyphAtlas_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphAtlas_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // Limit mipmaps so independent glyph cells cannot bleed into one another.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kAtlasWidth, kAtlasHeight, 0,
                 GL_RED, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    if (glGetError() != GL_NO_ERROR) {
        __android_log_print(ANDROID_LOG_WARN, "Renderer", "Font texture upload failed; using fallback");
        glDeleteTextures(1, &glyphAtlas_);
        glyphAtlas_ = 0;
    }
}

void Renderer::updateRenderArea() {
    EGLint width = 0;
    EGLint height = 0;
    eglQuerySurface(display_, surface_, EGL_WIDTH, &width);
    eglQuerySurface(display_, surface_, EGL_HEIGHT, &height);
    if (width != width_ || height != height_) {
        width_ = width;
        height_ = height;
        glViewport(0, 0, width_, height_);
        if (width_ > 0 && screen_ == Screen::Playing && balloons_.empty()) resetGame();
    }
}


void Renderer::render() {
    updateRenderArea();
    const auto now = std::chrono::steady_clock::now();
    float delta = lastFrameTime_ != std::chrono::steady_clock::time_point{}
                  ? std::min(std::chrono::duration<float>(now - lastFrameTime_).count(), 0.05f)
                  : 0.0f;
    lastFrameTime_ = now;
    mapTime_ += delta;
    if (adTimer_ > 0.0f) {
        adTimer_ -= delta;
        const int adResult = gAdResult.exchange(0);
        if (adResult == 1) {
            adTimer_ = 0.0f;
            reviveFromAd();
        } else if (adResult == 2 || adTimer_ <= 0.0f) {
            adTimer_ = 0.0f;
            addPopup("AD NOT AVAILABLE", width_ * .5f, height_ * .3f);
        }
    }
    if (screen_ != animationScreen_) {
        animationScreen_ = screen_;
        screenAnimationTime_ = 0.0f;
    } else {
        screenAnimationTime_ += delta;
    }
    if (screen_ == Screen::MainMenu && homeTapTime_ > 0.0f) {
        homeTapTime_ = std::max(0.0f, homeTapTime_ - delta);
        if (homeTapTime_ == 0.0f) {
            const int action = homeTapIndex_;
            homeTapIndex_ = -1;
            activateHomeAction(action);
        }
    }
    if (screen_ == Screen::CampaignMap) updateCampaignMap(delta);
    updateGame(delta);
    audio_.setFrenzy(screen_ == Screen::Playing && frenzyTime_ > 0.0f);

    glClearColor(0.43f, 0.78f, 0.96f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    drawScene();
    flush();
    if (eglSwapBuffers(display_, surface_) != EGL_TRUE && eglGetError() == EGL_CONTEXT_LOST) {
        // All GL names belong to the lost context. Rebuild them with the new context.
        eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroyContext(display_, context_);
        eglDestroySurface(display_, surface_);
        eglTerminate(display_);
        display_ = EGL_NO_DISPLAY;
        context_ = EGL_NO_CONTEXT;
        surface_ = EGL_NO_SURFACE;
        program_ = 0;
        glyphAtlas_ = 0;
        width_ = height_ = 0;
        initRenderer();
    }
}

void Renderer::addRect(float left, float top, float right, float bottom, Color color) {
    vertices_.insert(vertices_.end(), {
            {left, top, color.r, color.g, color.b, color.a}, {right, top, color.r, color.g, color.b, color.a},
            {right, bottom, color.r, color.g, color.b, color.a}, {left, top, color.r, color.g, color.b, color.a},
            {right, bottom, color.r, color.g, color.b, color.a}, {left, bottom, color.r, color.g, color.b, color.a}
    });
}

void Renderer::addRoundedRect(float left, float top, float right, float bottom, float radius, Color color) {
    radius = std::max(0.0f, std::min(radius, std::min((right - left) * .5f, (bottom - top) * .5f)));
    if (radius <= 0.0f) {
        addRect(left, top, right, bottom, color);
        return;
    }
    addRect(left + radius, top, right - radius, bottom, color);
    addRect(left, top + radius, left + radius, bottom - radius, color);
    addRect(right - radius, top + radius, right, bottom - radius, color);
    const float centersX[] = {right - radius, left + radius, left + radius, right - radius};
    const float centersY[] = {bottom - radius, bottom - radius, top + radius, top + radius};
    for (int corner = 0; corner < 4; ++corner) {
        for (int segment = 0; segment < 4; ++segment) {
            const float a = (corner * 4 + segment) * kPi / 8.0f;
            const float b = a + kPi / 8.0f;
            addTriangle(centersX[corner], centersY[corner],
                        centersX[corner] + std::cos(a) * radius, centersY[corner] + std::sin(a) * radius,
                        centersX[corner] + std::cos(b) * radius, centersY[corner] + std::sin(b) * radius, color);
        }
    }
}

void Renderer::addTriangle(float x1, float y1, float x2, float y2, float x3, float y3, Color color) {
    vertices_.insert(vertices_.end(), {
            {x1, y1, color.r, color.g, color.b, color.a}, {x2, y2, color.r, color.g, color.b, color.a},
            {x3, y3, color.r, color.g, color.b, color.a}
    });
}

void Renderer::addCircle(float x, float y, float radius, Color color, int segments) {
    for (int i = 0; i < segments; ++i) {
        float a = 2.0f * kPi * i / segments;
        float b = 2.0f * kPi * (i + 1) / segments;
        addTriangle(x, y, x + std::cos(a) * radius, y + std::sin(a) * radius,
                    x + std::cos(b) * radius, y + std::sin(b) * radius, color);
    }
}

void Renderer::addGlyph(char character, float x, float y, float scale, Color color) {
    if (glyphAtlas_ != 0) {
        unsigned char code = static_cast<unsigned char>(character);
        if (code < 33 || code > 126) code = '?';
        const int index = code - 32;
        // Keep the filtered mipmap footprint inside this glyph's padded cell.
        constexpr float inset = 4.0f;
        const float u0 = ((index % kAtlasColumns) * kCellWidth + inset) / kAtlasWidth;
        const float v0 = ((index / kAtlasColumns) * kCellHeight + inset) / kAtlasHeight;
        const float u1 = ((index % kAtlasColumns + 1) * kCellWidth - inset) / kAtlasWidth;
        const float v1 = ((index / kAtlasColumns + 1) * kCellHeight - inset) / kAtlasHeight;
        const float left = x + scale * (inset - 8.0f) / 96.0f;
        const float top = y + scale * (inset - 12.0f) / 96.0f;
        const float right = x + scale * (kCellWidth - inset - 8.0f) / 96.0f;
        const float bottom = y + scale * (kCellHeight - inset - 12.0f) / 96.0f;
        vertices_.insert(vertices_.end(), {
            {left, top, color.r, color.g, color.b, color.a, u0, v0, 1},
            {right, top, color.r, color.g, color.b, color.a, u1, v0, 1},
            {right, bottom, color.r, color.g, color.b, color.a, u1, v1, 1},
            {left, top, color.r, color.g, color.b, color.a, u0, v0, 1},
            {right, bottom, color.r, color.g, color.b, color.a, u1, v1, 1},
            {left, bottom, color.r, color.g, color.b, color.a, u0, v1, 1}
        });
        return;
    }
    if (character >= 'a' && character <= 'z') character = static_cast<char>(character - 'a' + 'A');
    if (character == '-') {
        addRect(x, y + scale * .43f, x + scale * .6f, y + scale * .57f, color);
        return;
    }
    if (character == ':') {
        addRect(x + scale * .2f, y + scale * .25f, x + scale * .35f, y + scale * .4f, color);
        addRect(x + scale * .2f, y + scale * .6f, x + scale * .35f, y + scale * .75f, color);
        return;
    }
    if (character == '!') {
        addRect(x + scale * .2f, y, x + scale * .38f, y + scale * .65f, color);
        addRect(x + scale * .2f, y + scale * .78f, x + scale * .38f, y + scale, color);
        return;
    }
    if (character == '+') {
        addRect(x, y + scale * .43f, x + scale * .7f, y + scale * .57f, color);
        addRect(x + scale * .28f, y + scale * .15f, x + scale * .42f, y + scale * .85f, color);
        return;
    }
    if (character == '.') {
        addRect(x + scale * .2f, y + scale * .8f, x + scale * .35f, y + scale, color);
        return;
    }
    if (character == '/') {
        for (int i = 0; i < 7; ++i)
            addRect(x + scale * (.55f - i * .07f), y + scale * i / 7.0f,
                    x + scale * (.65f - i * .07f), y + scale * (i + 1) / 7.0f, color);
        return;
    }
    if (character == '%') {
        addCircle(x + scale * .16f, y + scale * .18f, scale * .12f, color, 12);
        addCircle(x + scale * .53f, y + scale * .82f, scale * .12f, color, 12);
        for (int i = 0; i < 7; ++i)
            addRect(x + scale * (.55f - i * .07f), y + scale * i / 7.0f,
                    x + scale * (.65f - i * .07f), y + scale * (i + 1) / 7.0f, color);
        return;
    }
    static const char *glyphs[][7] = {
            {"01110","10001","10001","10001","10001","10001","01110"}, // 0
            {"00100","01100","00100","00100","00100","00100","01110"}, // 1
            {"01110","10001","00001","00010","00100","01000","11111"}, // 2
            {"11110","00001","00001","01110","00001","00001","11110"}, // 3
            {"00010","00110","01010","10010","11111","00010","00010"}, // 4
            {"11111","10000","11110","00001","00001","10001","01110"}, // 5
            {"00110","01000","10000","11110","10001","10001","01110"}, // 6
            {"11111","00001","00010","00100","01000","01000","01000"}, // 7
            {"01110","10001","10001","01110","10001","10001","01110"}, // 8
            {"01110","10001","10001","01111","00001","00010","11100"}, // 9
            {"01110","10001","10001","11111","10001","10001","10001"}, // A
            {"11110","10001","10001","11110","10001","10001","11110"}, // B
            {"01111","10000","10000","10000","10000","10000","01111"}, // C
            {"11110","10001","10001","10001","10001","10001","11110"}, // D
            {"11111","10000","10000","11110","10000","10000","11111"}, // E
            {"11111","10000","10000","11110","10000","10000","10000"}, // F
            {"01111","10000","10000","10111","10001","10001","01111"}, // G
            {"10001","10001","10001","11111","10001","10001","10001"}, // H
            {"01110","00100","00100","00100","00100","00100","01110"}, // I
            {"00001","00001","00001","00001","10001","10001","01110"}, // J
            {"10001","10010","10100","11000","10100","10010","10001"}, // K
            {"10000","10000","10000","10000","10000","10000","11111"}, // L
            {"10001","11011","10101","10101","10001","10001","10001"}, // M
            {"10001","11001","10101","10011","10001","10001","10001"}, // N
            {"01110","10001","10001","10001","10001","10001","01110"}, // O
            {"11110","10001","10001","11110","10000","10000","10000"}, // P
            {"01110","10001","10001","10001","10101","10010","01101"}, // Q
            {"11110","10001","10001","11110","10100","10010","10001"}, // R
            {"01111","10000","10000","01110","00001","00001","11110"}, // S
            {"11111","00100","00100","00100","00100","00100","00100"}, // T
            {"10001","10001","10001","10001","10001","10001","01110"}, // U
            {"10001","10001","10001","10001","10001","01010","00100"}, // V
            {"10001","10001","10001","10101","10101","10101","01010"}, // W
            {"10001","10001","01010","00100","01010","10001","10001"}, // X
            {"10001","10001","01010","00100","00100","00100","00100"}, // Y
            {"11111","00001","00010","00100","01000","10000","11111"}  // Z
    };
    int index = character >= '0' && character <= '9' ? character - '0' :
                character >= 'A' && character <= 'Z' ? character - 'A' + 10 : -1;
    if (index < 0) return;
    const float pixel = scale / 7.0f;
    for (int row = 0; row < 7; ++row) for (int column = 0; column < 5; ++column)
        if (glyphs[index][row][column] == '1')
            addRect(x + column * pixel, y + row * pixel, x + (column + 1) * pixel, y + (row + 1) * pixel, color);
}

void Renderer::addBoldText(const char *text, float x, float y, float scale, Color color) {
    addText(text, x, y, scale, color);
    addText(text, x + scale * .04f, y, scale, color);
}

void Renderer::addText(const char *text, float x, float y, float scale, Color color) {
    const std::size_t length = std::strlen(text);
    if (length == 0) return;
    if (glyphAtlas_ == 0) {
        for (std::size_t i = 0; i < length; ++i)
            if (text[i] != ' ') addGlyph(text[i], x + i * scale * .82f, y, scale, color);
        return;
    }
    auto width = [&](unsigned char code) {
        return glyphWidths_[code >= 32 && code <= 126 ? code - 32 : '?' - 32];
    };
    float total = 0.0f;
    for (std::size_t i = 0; i < length; ++i) total += width(static_cast<unsigned char>(text[i]));
    const float spacing = std::max(0.0f, (.82f * length - total) / length);
    for (std::size_t i = 0; i < length; ++i) {
        if (text[i] != ' ') addGlyph(text[i], x, y, scale, color);
        x += (width(static_cast<unsigned char>(text[i])) + spacing) * scale;
    }
}


void Renderer::flush() {
    if (vertices_.empty()) return;
    glUseProgram(program_);
    glUniform2f(resolutionUniform_, static_cast<float>(width_), static_cast<float>(height_));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, glyphAtlas_);
    glUniform1i(atlasUniform_, 0);
    glVertexAttribPointer(positionAttribute_, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), vertices_.data());
    glVertexAttribPointer(colorAttribute_, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const char *>(vertices_.data()) + 2 * sizeof(float));
    glVertexAttribPointer(texCoordAttribute_, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const char *>(vertices_.data()) + 6 * sizeof(float));
    glVertexAttribPointer(texturedAttribute_, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const char *>(vertices_.data()) + 8 * sizeof(float));
    glEnableVertexAttribArray(positionAttribute_);
    glEnableVertexAttribArray(colorAttribute_);
    glEnableVertexAttribArray(texCoordAttribute_);
    glEnableVertexAttribArray(texturedAttribute_);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices_.size()));
    glDisableVertexAttribArray(positionAttribute_);
    glDisableVertexAttribArray(colorAttribute_);
    glDisableVertexAttribArray(texCoordAttribute_);
    glDisableVertexAttribArray(texturedAttribute_);
}
