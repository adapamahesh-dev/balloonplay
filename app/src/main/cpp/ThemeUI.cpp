#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t kThemeMagic = 0x54484D31;

struct ThemeFile {
    uint32_t magic = kThemeMagic;
    float hue = .55f, saturation = .45f, value = 1.0f;
    int32_t enabled = 0;
};

struct Hsv { float h, s, v; };

const Hsv kPresets[] = {{.98f, .55f, 1.0f}, {.07f, .65f, 1.0f}, {.13f, .65f, 1.0f},
                        {.35f, .55f, .90f}, {.50f, .60f, .90f}, {.60f, .60f, 1.0f},
                        {.75f, .50f, .90f}, {.90f, .50f, 1.0f}};
constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

float clamp01(float value) { return std::max(0.0f, std::min(1.0f, value)); }
}

Renderer::Color Renderer::hsvColor(float h, float s, float v) {
    h = h - std::floor(h);
    const float scaled = h * 6.0f;
    const int sector = static_cast<int>(scaled) % 6;
    const float f = scaled - std::floor(scaled);
    const float p = v * (1 - s), q = v * (1 - f * s), t = v * (1 - (1 - f) * s);
    switch (sector) {
        case 0: return {v, t, p, 1};
        case 1: return {q, v, p, 1};
        case 2: return {p, v, t, 1};
        case 3: return {p, q, v, 1};
        case 4: return {t, p, v, 1};
        default: return {v, p, q, 1};
    }
}

Renderer::Color Renderer::themeColor(float toWhite, float scale) const {
    const Color c = hsvColor(themeHue_, themeSat_, themeVal_);
    return {(c.r + (1 - c.r) * toWhite) * scale, (c.g + (1 - c.g) * toWhite) * scale,
            (c.b + (1 - c.b) * toWhite) * scale, 1};
}

void Renderer::loadTheme() {
    if (themePath_.empty()) return;
    FILE *file = std::fopen(themePath_.c_str(), "rb");
    if (file == nullptr) return;
    ThemeFile data;
    if (std::fread(&data, sizeof(data), 1, file) == 1 && data.magic == kThemeMagic) {
        themeHue_ = clamp01(data.hue);
        themeSat_ = clamp01(data.saturation);
        themeVal_ = clamp01(data.value);
        themeOn_ = data.enabled != 0;
    }
    std::fclose(file);
}

void Renderer::writeTheme() const {
    if (themePath_.empty()) return;
    ThemeFile data;
    data.hue = themeHue_;
    data.saturation = themeSat_;
    data.value = themeVal_;
    data.enabled = themeOn_ ? 1 : 0;
    if (FILE *file = std::fopen(themePath_.c_str(), "wb")) {
        std::fwrite(&data, sizeof(data), 1, file);
        std::fclose(file);
    }
}

std::array<float, 4> Renderer::themeStripRect(int strip) const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const float top = h * (.42f + strip * .12f);
    return {w * .10f, top, w * .90f, top + h * .05f};
}

std::array<float, 4> Renderer::themePresetRect(int index) const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const float slot = w * .84f / kPresetCount, size = slot * .82f;
    const float x = w * .08f + slot * index + (slot - size) * .5f;
    return {x, h * .78f, x + size, h * .78f + size};
}

std::array<float, 4> Renderer::themeButtonRect(int index) const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    return {w * (index ? .54f : .08f), h * .88f, w * (index ? .92f : .46f), h * .955f};
}

void Renderer::handleThemeTouch(float x, float y, bool press) {
    const float h = static_cast<float>(height_);
    float *values[] = {&themeHue_, &themeSat_, &themeVal_};
    if (press) {
        themeStrip_ = -1;
        for (int i = 0; i < 3; ++i) {
            const auto r = themeStripRect(i);
            if (x >= r[0] - h * .02f && x <= r[2] + h * .02f &&
                y >= r[1] - h * .02f && y <= r[3] + h * .02f) {
                themeStrip_ = i;
                break;
            }
        }
        if (themeStrip_ < 0) {
            for (int i = 0; i < kPresetCount; ++i) {
                const auto r = themePresetRect(i);
                if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) {
                    themeHue_ = kPresets[i].h;
                    themeSat_ = kPresets[i].s;
                    themeVal_ = kPresets[i].v;
                    themeOn_ = true;
                    writeTheme();
                    return;
                }
            }
            const auto reset = themeButtonRect(0), done = themeButtonRect(1);
            if (x >= reset[0] && x <= reset[2] && y >= reset[1] && y <= reset[3]) {
                themeOn_ = false;
                themeHue_ = .55f;
                themeSat_ = .45f;
                themeVal_ = 1.0f;
                writeTheme();
            } else if (x >= done[0] && x <= done[2] && y >= done[1] && y <= done[3]) {
                writeTheme();
                screen_ = Screen::Settings;
            }
            return;
        }
    }
    if (themeStrip_ >= 0) {
        const auto r = themeStripRect(themeStrip_);
        *values[themeStrip_] = clamp01((x - r[0]) / (r[2] - r[0]));
        themeOn_ = true;
    }
}

void Renderer::drawThemeScreen() {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    drawMenuBackground();
    drawUiHeader("THEME COLOR", h * .035f, h * .145f);

    const Color current = hsvColor(themeHue_, themeSat_, themeVal_);
    drawUiCard(w * .20f, h * .19f, w * .80f, h * .32f, current);
    const char *preview = themeOn_ ? "YOUR THEME" : "DEFAULT THEME";
    const float previewSize = std::min(w * .05f, w * .5f / (std::strlen(preview) * .82f));
    const float brightness = current.r * .3f + current.g * .59f + current.b * .11f;
    const Color textColor = brightness > .6f ? Color{.15f, .2f, .35f, 1} : Color{1, 1, 1, 1};
    addText(preview, (w - std::strlen(preview) * previewSize * .82f) * .5f,
            h * .25f - previewSize * .5f, previewSize, textColor);

    static const char *labels[] = {"COLOR", "INTENSITY", "BRIGHTNESS"};
    const float values[] = {themeHue_, themeSat_, themeVal_};
    const Color ink{.10f, .25f, .43f, 1};
    for (int strip = 0; strip < 3; ++strip) {
        const auto r = themeStripRect(strip);
        const float labelSize = std::min(w * .035f, h * .018f);
        addText(labels[strip], r[0], r[1] - labelSize * 1.6f, labelSize, ink);
        addRoundedRect(r[0] - 5, r[1] - 5, r[2] + 5, r[3] + 5, (r[3] - r[1]) * .5f, {1, 1, 1, .95f});
        const int segments = 48;
        for (int i = 0; i < segments; ++i) {
            const float f = (i + .5f) / segments;
            const Color c = strip == 0 ? hsvColor(f, 1, 1)
                          : strip == 1 ? hsvColor(themeHue_, f, themeVal_)
                                       : hsvColor(themeHue_, themeSat_, f);
            const float x0 = r[0] + (r[2] - r[0]) * i / segments;
            const float x1 = r[0] + (r[2] - r[0]) * (i + 1) / segments + 1;
            addRect(x0, r[1], std::min(x1, r[2]), r[3], c);
        }
        const float hx = r[0] + (r[2] - r[0]) * values[strip], hy = (r[1] + r[3]) * .5f;
        addCircle(hx, hy, (r[3] - r[1]) * .62f, {1, 1, 1, 1}, 24);
        addCircle(hx, hy, (r[3] - r[1]) * .46f, current, 24);
    }

    const float presetLabel = std::min(w * .035f, h * .018f);
    addText("QUICK PICKS", w * .10f, h * .745f, presetLabel, ink);
    for (int i = 0; i < kPresetCount; ++i) {
        const auto r = themePresetRect(i);
        const float size = r[2] - r[0];
        addRoundedRect(r[0] - 4, r[1] - 4, r[2] + 4, r[3] + 4, size * .3f, {1, 1, 1, 1});
        addRoundedRect(r[0], r[1], r[2], r[3], size * .26f,
                       hsvColor(kPresets[i].h, kPresets[i].s, kPresets[i].v));
    }

    const char *buttonLabels[] = {"RESET", "DONE"};
    const Color fills[] = {{.55f, .55f, .70f, 1}, {1, .70f, .20f, 1}};
    for (int i = 0; i < 2; ++i) {
        const auto r = themeButtonRect(i);
        drawUiCard(r[0], r[1], r[2], r[3], fills[i]);
        const float size = std::min(w * .045f, (r[2] - r[0]) * .6f / (std::strlen(buttonLabels[i]) * .82f));
        addText(buttonLabels[i], (r[0] + r[2] - std::strlen(buttonLabels[i]) * size * .82f) * .5f,
                (r[1] + r[3] - size) * .5f, size, {1, 1, 1, 1});
    }
}
