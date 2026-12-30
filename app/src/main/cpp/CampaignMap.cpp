#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

enum Decor { Tree, Cactus, SnowPeak, Palm, Volcano, Candy, Building, Island, Crystal, Seaweed,
             Planet, Pillar, Tower, Rainbow };
enum Ambient { Butterflies, Leaves, Heat, Snow, Bubbles, Embers, Sprinkles, Stars, Sparkles };

struct Theme {
    const char *name;
    float r, g, b;
    int decor, ambient;
    float skyR, skyG, skyB;
};
const Theme kThemes[kCampaignWorldCount] = {
        {"SUNNY MEADOWS", .45f, .78f, .38f, Tree, Butterflies, .42f, .76f, .96f},
        {"FOREST ADVENTURE", .18f, .52f, .30f, Tree, Leaves, .24f, .60f, .44f},
        {"DESERT WINDS", .93f, .80f, .50f, Cactus, Heat, .94f, .68f, .36f},
        {"SNOW VALLEY", .40f, .58f, .78f, SnowPeak, Snow, .34f, .58f, .86f},
        {"BEACH PARADISE", .50f, .84f, .88f, Palm, Sparkles, .25f, .79f, .83f},
        {"VOLCANO ZONE", .36f, .15f, .12f, Volcano, Embers, .66f, .28f, .25f},
        {"CANDY LAND", 1.0f, .70f, .85f, Candy, Sprinkles, .97f, .60f, .78f},
        {"NIGHT CITY", .10f, .12f, .30f, Building, Stars, .18f, .24f, .48f},
        {"JUNGLE EXPEDITION", .10f, .46f, .22f, Tree, Leaves, .18f, .48f, .32f},
        {"SKY KINGDOM", .62f, .82f, 1.0f, Island, Sparkles, .44f, .72f, .96f},
        {"ANCIENT RUINS", .64f, .56f, .42f, Pillar, Heat, .79f, .63f, .43f},
        {"CRYSTAL CAVE", .34f, .22f, .56f, Crystal, Sparkles, .42f, .32f, .67f},
        {"UNDERWATER WORLD", .08f, .40f, .68f, Seaweed, Bubbles, .09f, .49f, .70f},
        {"SPACE STATION", .07f, .07f, .20f, Planet, Stars, .12f, .15f, .36f},
        {"MOON BASE", .36f, .37f, .46f, Planet, Stars, .40f, .47f, .62f},
        {"CYBER CITY", .12f, .05f, .28f, Building, Sparkles, .30f, .17f, .51f},
        {"DRAGON MOUNTAIN", .46f, .20f, .18f, Volcano, Embers, .62f, .28f, .35f},
        {"FANTASY KINGDOM", .46f, .36f, .72f, Tower, Sparkles, .62f, .52f, .83f},
        {"RAINBOW DIMENSION", .86f, .66f, .95f, Rainbow, Sprinkles, .78f, .62f, .93f},
        {"BALLOON KINGDOM", .98f, .82f, .36f, Tower, Sparkles, .96f, .72f, .39f}};

float clamp01(float v) { return std::max(0.0f, std::min(1.0f, v)); }
float textWidth(const char *text, float scale) {
    const std::size_t n = std::strlen(text);
    return n ? (static_cast<float>(n - 1) * .82f + 5.0f / 7.0f) * scale : 0.0f;
}
float fitText(const char *text, float width, float height) {
    return std::min(std::max(0.0f, height),
                    std::max(0.0f, width) / std::max(1.0f, textWidth(text, 1.0f)));
}
unsigned hash32(unsigned x) {
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}
float hashUnit(unsigned x) { return static_cast<float>(hash32(x) & 0xFFFF) / 65535.0f; }

constexpr int kRewardSkin[20] = {1, -1, -1, 2, -1, -1, -1, -1, -1, 3, -1, -1, 4, -1, -1, -1, -1, -1, -1, -1};
constexpr int kRewardOutfit[20] = {-1, 1, -1, -1, 2, -1, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 4, -1, 4};
constexpr float kListTop = .16f, kListBottom = .875f, kCardGap = .014f, kCardHeight = .14f;
constexpr int kStagesPerChapter = 5;
}

void Renderer::openCampaignMap() {
    campaignStage_ = 0;
    screen_ = Screen::CampaignMap;
    const int current = std::min(99, std::max(0, campaignHighestUnlocked_ - 1)) / kStagesPerChapter;
    const float h = static_cast<float>(height_);
    mapCam_ = std::max(0.0f, current * h * (kCardHeight + kCardGap) - h * .02f);
    mapVelocity_ = 0.0f;
    mapDragging_ = false;
}

void Renderer::openCampaignChapter(int chapter) {
    campaignStage_ = 0;
    campaignChapter_ = std::max(0, std::min(kCampaignWorldCount - 1, chapter));
    screen_ = Screen::CampaignChapter;
}

bool Renderer::campaignChapterUnlocked(int chapter) const {
    return chapter <= 0 || campaignHighestUnlocked_ > chapter * kStagesPerChapter;
}

void Renderer::updateCampaignMap(float dt) {
    const float h = static_cast<float>(height_);
    if (dt <= 0.0001f) return;
    if (mapDragging_) {
        mapCam_ -= mapFrameDrag_;
        mapVelocity_ = mapVelocity_ * .7f + (-mapFrameDrag_ / dt) * .3f;
        mapFrameDrag_ = 0.0f;
    } else {
        mapCam_ += mapVelocity_ * dt;
        mapVelocity_ *= std::exp(-3.2f * dt);
        if (std::fabs(mapVelocity_) < 8.0f) mapVelocity_ = 0.0f;
    }
    const float content = kCampaignWorldCount * h * (kCardHeight + kCardGap);
    const float maxScroll = std::max(0.0f, content - h * (kListBottom - kListTop));
    if (mapCam_ < 0.0f || mapCam_ > maxScroll) {
        mapCam_ = std::max(0.0f, std::min(maxScroll, mapCam_));
        mapVelocity_ = 0.0f;
    }
}


int Renderer::campaignGoal(int stage) {
    return stage >= 100 ? 80 : 10 + stage * 3 / 5;
}

const char *Renderer::campaignWorldName(int stage) {
    const int world = (std::max(1, std::min(kCampaignStageCount, stage)) - 1) / 5;
    return kThemes[world].name;
}

void Renderer::addStar(float cx, float cy, float radius, Color color) {
    for (int i = 0; i < 10; ++i) {
        const float a0 = -kPi * .5f + i * kPi / 5.0f;
        const float a1 = a0 + kPi / 5.0f;
        const float r0 = i % 2 == 0 ? radius : radius * .45f;
        const float r1 = i % 2 == 0 ? radius * .45f : radius;
        addTriangle(cx, cy, cx + std::cos(a0) * r0, cy + std::sin(a0) * r0,
                    cx + std::cos(a1) * r1, cy + std::sin(a1) * r1, color);
    }
}

void Renderer::drawCampaignEnvironment(float w, float h, float groundTop, int chapter) {
    const int world = chapter >= 0 ? chapter : std::max(0, std::min(kCampaignWorldCount - 1, (campaignStage_ - 1) / 5));
    const Theme &th = kThemes[world];
    const float t = chapter >= 0 ? mapTime_ : elapsedSeconds_;
    for (int i = 0; i < 16; ++i) {
        const float light = .12f * i / 15.0f;
        addRect(0, groundTop * i / 16.0f, w, groundTop * (i + 1) / 16.0f + 1,
                {th.skyR + (1 - th.skyR) * light, th.skyG + (1 - th.skyG) * light,
                 th.skyB + (1 - th.skyB) * light, 1});
    }
    const bool dark = th.ambient == Stars || world == 15;
    if (!dark && th.ambient != Bubbles) {
        for (int i = 0; i < 3; ++i) {
            const float size = w * (.035f + i * .008f);
            const float x = std::fmod(w * (.14f + i * .32f) + t * (8.0f + i * 4.0f), w + size * 4) - size * 2;
            const float y = groundTop * (.15f + i * .12f);
            const Color cloud{1, 1, 1, th.ambient == Embers ? .18f : .45f};
            addCircle(x, y, size * .7f, cloud, 12);
            addCircle(x + size * .7f, y - size * .25f, size, cloud, 12);
            addCircle(x + size * 1.5f, y, size * .7f, cloud, 12);
        }
    }
    for (int i = 0; i < 18; ++i) {
        const float x = w * hashUnit(static_cast<unsigned>(world * 31 + i * 41 + 1));
        const float y = groundTop * (.08f + .70f * hashUnit(static_cast<unsigned>(i * 73 + 3)));
        if (th.ambient == Bubbles) {
            float py = std::fmod(y - t * (16 + i % 4 * 5), groundTop);
            if (py < 0) py += groundTop;
            addCircle(x, py, 7 + i % 4 * 3, {.72f, .96f, 1, .40f}, 12);
            addCircle(x - 3, py - 3, 3, {1, 1, 1, .6f}, 8);
        } else if (dark) {
            addCircle(x, y, 2 + i % 3, {1, 1, 1, .5f + .4f * std::fabs(std::sin(t * 2 + i))}, 8);
        } else if (th.ambient == Snow) {
            const float py = std::fmod(y + t * (35 + i % 4 * 12), groundTop);
            addCircle(x + std::sin(t + i) * 12, py, 4, {1, 1, 1, .9f}, 8);
        } else if (th.ambient == Butterflies) {
            const float px = x + 12 * std::sin(t * 1.5f + i);
            const float flap = .35f + .65f * std::fabs(std::sin(t * 10 + i));
            const Color color = i % 2 ? Color{1, .68f, .22f, .9f} : Color{.86f, .48f, 1, .9f};
            addCircle(px - 5 * flap, y, 5, color, 8);
            addCircle(px + 5 * flap, y, 5, color, 8);
        } else if (th.ambient == Leaves || th.ambient == Sprinkles) {
            const float py = std::fmod(y + t * (22 + i % 4 * 8), groundTop);
            const Color color = th.ambient == Leaves ? Color{.78f, .83f, .27f, .9f} :
                                (i % 2 ? Color{1, .35f, .55f, .9f} : Color{.4f, .8f, 1, .9f});
            addRect(x - 5, py - 2, x + 5, py + 2, color);
        } else if (th.ambient == Embers) {
            float py = std::fmod(y - t * (25 + i % 4 * 10), groundTop);
            if (py < 0) py += groundTop;
            addCircle(x, py, 4, {1, .60f, .18f, .85f}, 8);
        } else if (th.ambient == Heat) {
            addRoundedRect(x - 18, y, x + 18, y + 3, 1.5f, {1, .94f, .72f, .40f});
        } else if (th.ambient == Sparkles) {
            addStar(x, y, 4 + 3 * std::fabs(std::sin(t * 2 + i)), {1, .95f, .7f, .7f});
        }
    }
    const Color ground{th.r * .72f + .08f, th.g * .72f + .08f, th.b * .72f + .08f, 1};
    addRect(0, groundTop, w, h, ground);
    addRect(0, groundTop, w, groundTop + 14,
            {std::min(1.0f, th.r * .90f + .10f), std::min(1.0f, th.g * .90f + .10f),
             std::min(1.0f, th.b * .90f + .10f), 1});
    const float s = std::min(w * .0024f, 2.4f);
    for (int side = 0; side < 2; ++side) {
        const float x = w * (side == 0 ? .15f : .85f);
        const float y = groundTop;
        switch (th.decor) {
            case Tree:
                addRect(x - 8 * s, y - 100 * s, x + 8 * s, y, {.42f, .26f, .12f, 1});
                addCircle(x, y - 125 * s, 45 * s, {th.r * .65f, th.g * .65f, th.b * .65f, 1}, 18);
                addCircle(x - 30 * s, y - 105 * s, 34 * s, {th.r, th.g, th.b, 1}, 16);
                addCircle(x + 30 * s, y - 105 * s, 34 * s, {th.r * .8f, th.g * .8f, th.b * .8f, 1}, 16);
                break;
            case Cactus:
                addRect(x - 10 * s, y - 150 * s, x + 10 * s, y, {.20f, .58f, .30f, 1});
                addRect(x - 40 * s, y - 100 * s, x + 40 * s, y - 82 * s, {.20f, .58f, .30f, 1});
                addRect(x - 40 * s, y - 125 * s, x - 24 * s, y - 90 * s, {.20f, .58f, .30f, 1});
                addRect(x + 24 * s, y - 125 * s, x + 40 * s, y - 90 * s, {.20f, .58f, .30f, 1});
                break;
            case SnowPeak:
                addTriangle(x - 90 * s, y, x, y - 165 * s, x + 90 * s, y, {.37f, .55f, .74f, 1});
                addTriangle(x - 35 * s, y - 101 * s, x, y - 165 * s, x + 35 * s, y - 101 * s, {1, 1, 1, 1});
                break;
            case Palm:
                addRect(x - 7 * s, y - 135 * s, x + 7 * s, y, {.55f, .35f, .17f, 1});
                for (int k = 0; k < 5; ++k) {
                    const float angle = -kPi * (.1f + k * .2f);
                    addTriangle(x, y - 135 * s, x + std::cos(angle) * 65 * s, y - 135 * s + std::sin(angle) * 35 * s,
                                x + std::cos(angle) * 65 * s, y - 118 * s + std::sin(angle) * 35 * s, {.14f, .65f, .30f, 1});
                }
                break;
            case Volcano:
                addTriangle(x - 100 * s, y, x, y - 155 * s, x + 100 * s, y, {.28f, .14f, .16f, 1});
                addRect(x - 8 * s, y - 150 * s, x + 8 * s, y - 25 * s, {1, .42f, .10f, .9f});
                addCircle(x, y - 155 * s, (14 + 3 * std::sin(t * 4)) * s, {1, .62f, .15f, 1}, 14);
                break;
            case Candy:
                addRect(x - 5 * s, y - 110 * s, x + 5 * s, y, {1, 1, 1, 1});
                addCircle(x, y - 145 * s, 43 * s, side ? Color{.42f, .78f, 1, 1} : Color{1, .32f, .55f, 1}, 20);
                addCircle(x, y - 145 * s, 29 * s, {1, 1, 1, 1}, 20);
                addCircle(x, y - 145 * s, 16 * s, side ? Color{.42f, .78f, 1, 1} : Color{1, .32f, .55f, 1}, 16);
                break;
            case Building:
                addRect(x - 38 * s, y - 170 * s, x + 38 * s, y, {.08f, .10f, .25f, 1});
                for (int k = 0; k < 4; ++k) {
                    addRect(x - 25 * s, y - (145 - k * 32) * s, x - 9 * s, y - (130 - k * 32) * s, {1, .82f, .30f, 1});
                    addRect(x + 9 * s, y - (145 - k * 32) * s, x + 25 * s, y - (130 - k * 32) * s, {.35f, .94f, 1, 1});
                }
                break;
            case Island:
                addCircle(x, y - 140 * s, 55 * s, {1, 1, 1, .7f}, 18);
                addTriangle(x - 75 * s, y - 130 * s, x + 75 * s, y - 130 * s, x, y - 55 * s, {.60f, .42f, .28f, 1});
                addRoundedRect(x - 75 * s, y - 145 * s, x + 75 * s, y - 125 * s, 8 * s, {.36f, .77f, .45f, 1});
                break;
            case Crystal:
                addTriangle(x - 55 * s, y, x - 20 * s, y - 140 * s, x + 10 * s, y, {.70f, .45f, .98f, 1});
                addTriangle(x, y, x + 40 * s, y - 115 * s, x + 70 * s, y, {.45f, .85f, 1, 1});
                break;
            case Seaweed:
                for (int k = 0; k < 5; ++k) {
                    const float bx = x + (k - 2) * 15 * s;
                    addRect(bx - 4 * s, y - (65 + k % 3 * 20) * s, bx + 4 * s, y, {.15f, .72f, .45f, 1});
                    addCircle(bx, y - (65 + k % 3 * 20) * s, 8 * s, {.25f, .85f, .56f, 1}, 10);
                }
                break;
            case Planet:
                addCircle(x, groundTop * .30f, 55 * s, side ? Color{.95f, .62f, .30f, 1} : Color{.60f, .73f, 1, 1}, 20);
                addRect(x - 80 * s, groundTop * .30f - 3 * s, x + 80 * s, groundTop * .30f + 3 * s, {1, 1, 1, .65f});
                break;
            case Pillar:
                addRect(x - 23 * s, y - 145 * s, x + 23 * s, y, {.82f, .76f, .62f, 1});
                addRect(x - 33 * s, y - 155 * s, x + 33 * s, y - 140 * s, {.70f, .64f, .50f, 1});
                break;
            case Tower:
                addRect(x - 35 * s, y - 150 * s, x + 35 * s, y, {.88f, .82f, 1, 1});
                addTriangle(x - 45 * s, y - 150 * s, x, y - 215 * s, x + 45 * s, y - 150 * s, {.85f, .25f, .45f, 1});
                addRect(x - 8 * s, y - 105 * s, x + 8 * s, y - 75 * s, {.2f, .1f, .35f, 1});
                break;
            case Rainbow: {
                static const Color colors[] = {{1, .30f, .35f, 1}, {1, .70f, .20f, 1},
                                                {1, .95f, .35f, 1}, {.35f, .85f, .50f, 1},
                                                {.38f, .65f, 1, 1}};
                for (int k = 0; k < 5; ++k)
                    addCircle(x, y - 90 * s, (70 - k * 10) * s, colors[k], 24);
                addCircle(x, y - 90 * s, 20 * s, {th.skyR, th.skyG, th.skyB, 1}, 20);
                break;
            }
        }
    }
    if (!saveWritable_) addText("SAVE DATA ERROR", w * .08f, h - 35.0f, 18, {1, .2f, .2f, 1});
}

void Renderer::drawCampaignMap() {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    auto tint = [](const Theme &th, float scale) {
        return Color{th.skyR * scale, th.skyG * scale, th.skyB * scale, 1};
    };
    drawMenuBackground();
    flush();
    vertices_.clear();
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, static_cast<GLint>(h * (1.0f - kListBottom)), width_,
              static_cast<GLsizei>(h * (kListBottom - kListTop)));

    auto centered = [&](const char *label, float cx, float y, float scale, Color color) {
        addText(label, cx - textWidth(label, scale) * .5f, y, scale, color);
    };
    const float cardH = h * kCardHeight, pitch = h * (kCardHeight + kCardGap);
    const float pulse = .5f + .5f * std::sin(mapTime_ * 3.0f);
    for (int c = 0; c < kCampaignWorldCount; ++c) {
        const float y0 = h * kListTop + c * pitch - mapCam_, y1 = y0 + cardH;
        if (y1 < h * kListTop - 4 || y0 > h * kListBottom + 4) continue;
        const Theme &th = kThemes[c];
        const bool unlocked = campaignChapterUnlocked(c);
        int cleared = 0, stars = 0;
        for (int k = 0; k < kStagesPerChapter; ++k) {
            const uint32_t earned = save_.campaignStars[c * kStagesPerChapter + k];
            cleared += earned > 0 ? 1 : 0;
            stars += static_cast<int>(earned);
        }
        const bool complete = cleared == kStagesPerChapter;
        const float l = w * .05f, r = w * .95f;
        const float pad = cardH * .12f;
        drawUiCard(l, y0, r, y1, unlocked ? tint(th, .72f) : Color{.50f, .55f, .62f, 1});

        const float size = cardH * .70f;
        const float tx0 = l + pad * 1.4f, ty0 = y0 + (cardH - size) * .5f - cardH * .02f;
        addRoundedRect(tx0 - 3, ty0 - 3, tx0 + size + 3, ty0 + size + 3, size * .2f, {1, 1, 1, 1});
        addRoundedRect(tx0, ty0, tx0 + size, ty0 + size, size * .18f,
                       unlocked ? Color{th.skyR, th.skyG, th.skyB, 1} : Color{.68f, .72f, .78f, 1});
        addRoundedRect(tx0, ty0 + size * .64f, tx0 + size, ty0 + size, size * .18f,
                       unlocked ? Color{th.r * .85f, th.g * .85f, th.b * .85f, 1} : Color{.58f, .62f, .68f, 1});
        const float cx = tx0 + size * .5f, cy = ty0 + size * .45f;
        if (unlocked) {
            char number[8];
            std::snprintf(number, sizeof(number), "%d", c + 1);
            const float scale = fitText(number, size * .70f, size * .42f);
            centered(number, cx + 2, cy - scale * .5f + 2, scale, {.10f, .20f, .35f, .45f});
            centered(number, cx, cy - scale * .5f, scale, {1, 1, 1, 1});
        } else {
            const Color dark{.36f, .40f, .48f, 1};
            addCircle(cx, cy - size * .10f, size * .17f, dark, 20);
            addCircle(cx, cy - size * .10f, size * .10f, {.68f, .72f, .78f, 1}, 20);
            addRoundedRect(cx - size * .21f, cy - size * .02f, cx + size * .21f, cy + size * .26f,
                           size * .05f, dark);
            addCircle(cx, cy + size * .10f, size * .04f, {.85f, .88f, .92f, 1}, 10);
        }

        const float textL = tx0 + size + pad * 1.2f, textR = r - pad * 1.4f;
        char label[48];
        std::snprintf(label, sizeof(label), "CHAPTER %d", c + 1);
        addBoldText(label, textL, y0 + cardH * .13f, std::min(w * .032f, cardH * .15f), {1, .92f, .62f, 1});
        const float nameScale = fitText(th.name, textR - textL, std::min(w * .05f, cardH * .20f));
        addText(th.name, textL, y0 + cardH * .31f, nameScale, {1, 1, 1, 1});
        if (unlocked) {
            const float barY = y0 + cardH * .60f, barH = cardH * .09f;
            addRoundedRect(textL, barY, textR, barY + barH, barH * .5f, {1, 1, 1, .30f});
            if (cleared > 0)
                addRoundedRect(textL, barY, textL + (textR - textL) * cleared / kStagesPerChapter,
                               barY + barH, barH * .5f, {1, .80f, .22f, 1});
            std::snprintf(label, sizeof(label), "%d / %d STAGES    %d / %d STARS", cleared,
                          kStagesPerChapter, stars, kStagesPerChapter * 3);
            addText(label, textL, y0 + cardH * .76f,
                    fitText(label, textR - textL, std::min(w * .031f, cardH * .14f)), {1, 1, 1, 1});
            const char *tag = complete ? "COMPLETE" : "PLAY";
            const float tagScale = std::min(w * .024f, cardH * .11f);
            const float tagW = textWidth(tag, tagScale) + tagScale * 1.6f;
            const float tagY = y0 + cardH * .10f;
            addRoundedRect(textR - tagW, tagY, textR, tagY + tagScale * 1.9f, tagScale * .95f,
                           complete ? Color{.25f, .72f, .42f, 1}
                                    : Color{1, .70f + .08f * pulse, .18f, 1});
            addText(tag, textR - tagW + tagScale * .8f, tagY + tagScale * .45f, tagScale, {1, 1, 1, 1});
        } else {
            std::snprintf(label, sizeof(label), "FINISH CHAPTER %d TO UNLOCK", c);
            addText(label, textL, y0 + cardH * .66f,
                    fitText(label, textR - textL, std::min(w * .032f, cardH * .15f)), {1, 1, 1, 1});
        }
    }
    flush();
    vertices_.clear();
    glDisable(GL_SCISSOR_TEST);

    drawUiHeader("CAMPAIGN", h * .035f, h * .125f);
    int totalStars = 0;
    for (int i = 0; i < kCampaignStageCount; ++i) totalStars += static_cast<int>(save_.campaignStars[i]);
    char text[48];
    std::snprintf(text, sizeof(text), "STARS %d / %d", totalStars, kCampaignStageCount * 3);
    const float sub = fitText(text, w * .8f, std::min(w * .035f, h * .018f));
    centered(text, w * .5f, h * .132f, sub, {.10f, .25f, .43f, 1});

    const float bw = w * .38f;
    drawUiCard(w * .08f, h * .90f, w * .08f + bw, h * .965f, {.18f, .52f, .75f, 1});
    centered("BACK", w * .08f + bw * .5f, h * .9325f - w * .02f, w * .04f, {1, 1, 1, 1});
    drawUiCard(w * .92f - bw, h * .90f, w * .92f, h * .965f, {.19f, .52f, .38f, 1});
    centered("CONTINUE", w * .92f - bw * .5f, h * .9325f - w * .02f,
             fitText("CONTINUE", bw * .85f, w * .04f), {1, 1, 1, 1});
}

void Renderer::drawCampaignChapter() {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    const int c = campaignChapter_;
    const Theme &th = kThemes[c];
    auto tint = [](const Theme &th, float scale) {
        return Color{th.skyR * scale, th.skyG * scale, th.skyB * scale, 1};
    };
    drawCampaignEnvironment(w, h, h * .82f, c);

    auto centered = [&](const char *label, float cx, float y, float scale, Color color) {
        addText(label, cx - textWidth(label, scale) * .5f, y, scale, color);
    };
    char label[64];
    std::snprintf(label, sizeof(label), "CHAPTER %d", c + 1);
    drawUiHeader(label, h * .035f, h * .115f);
    int stars = 0, cleared = 0;
    for (int k = 0; k < kStagesPerChapter; ++k) {
        const uint32_t earned = save_.campaignStars[c * kStagesPerChapter + k];
        stars += static_cast<int>(earned);
        cleared += earned > 0 ? 1 : 0;
    }
    const float nameScale = fitText(th.name, w * .86f, std::min(w * .05f, h * .024f));
    centered(th.name, w * .5f + 2, h * .128f + 2, nameScale, {0, 0, .1f, .45f});
    centered(th.name, w * .5f, h * .128f, nameScale, {1, 1, 1, 1});
    if (cleared == kStagesPerChapter) std::snprintf(label, sizeof(label), "CHAPTER COMPLETE   %d / 15", stars);
    else std::snprintf(label, sizeof(label), "STARS %d / 15", stars);
    const float starScale = fitText(label, w * .86f, std::min(w * .034f, h * .017f));
    centered(label, w * .5f, h * .158f, starScale,
             cleared == kStagesPerChapter ? Color{1, .88f, .30f, 1} : Color{1, 1, 1, .92f});

    const float rowH = h * .105f, pitch = h * .125f, pulse = .5f + .5f * std::sin(mapTime_ * 3.0f);
    for (int k = 0; k < kStagesPerChapter; ++k) {
        const int stage = c * kStagesPerChapter + k + 1;
        const bool unlocked = stage <= campaignHighestUnlocked_;
        const uint32_t earned = save_.campaignStars[stage - 1];
        const bool current = unlocked && earned == 0 && stage == campaignHighestUnlocked_;
        const float l = w * .07f, r = w * .93f, y0 = h * .19f + k * pitch, y1 = y0 + rowH;
        const float mid = (y0 + y1) * .5f;
        if (current)
            addRoundedRect(l - 10 - 4 * pulse, y0 - 10 - 4 * pulse, r + 10 + 4 * pulse, y1 + 10 + 4 * pulse,
                           rowH * .35f, {1, .86f, .30f, .45f + .25f * pulse});
        drawUiCard(l, y0, r, y1, unlocked ? tint(th, .72f) : Color{.50f, .55f, .62f, 1});

        const float radius = rowH * .32f, bx = l + rowH * .62f;
        addCircle(bx, mid - rowH * .02f, radius * 1.10f, {1, 1, 1, 1}, 24);
        addCircle(bx, mid - rowH * .02f, radius,
                  unlocked ? Color{1, .70f, .20f, 1} : Color{.66f, .70f, .76f, 1}, 24);
        if (unlocked) {
            std::snprintf(label, sizeof(label), "%d", stage);
            const float scale = fitText(label, radius * 1.5f, radius * .95f);
            centered(label, bx, mid - rowH * .02f - scale * .5f, scale, {1, 1, 1, 1});
        } else {
            const Color dark{.36f, .40f, .48f, 1};
            addCircle(bx, mid - rowH * .10f, radius * .38f, dark, 16);
            addCircle(bx, mid - rowH * .10f, radius * .22f, {.66f, .70f, .76f, 1}, 16);
            addRoundedRect(bx - radius * .48f, mid - rowH * .04f, bx + radius * .48f, mid + rowH * .20f,
                           radius * .10f, dark);
        }

        const float textL = bx + radius * 1.5f;
        const float starsW = rowH * 1.25f;
        if (stage == kCampaignStageCount) std::snprintf(label, sizeof(label), "FINAL BOSS");
        else std::snprintf(label, sizeof(label), "STAGE %d", stage);
        addText(label, textL, y0 + rowH * .17f,
                fitText(label, r - starsW - textL - rowH * .2f, std::min(w * .045f, rowH * .30f)), {1, 1, 1, 1});
        if (unlocked) std::snprintf(label, sizeof(label), "POP %d BALLOONS", campaignGoal(stage));
        else std::snprintf(label, sizeof(label), "LOCKED");
        addText(label, textL, y0 + rowH * .58f,
                fitText(label, r - starsW - textL - rowH * .2f, std::min(w * .034f, rowH * .22f)),
                {1, .92f, .70f, 1});
        for (int s = 0; s < 3; ++s)
            addStar(r - rowH * .22f - (2 - s) * rowH * .40f, mid, rowH * .17f,
                    static_cast<uint32_t>(s) < earned ? Color{1, .82f, .22f, 1} : Color{.25f, .32f, .45f, .55f});
    }

    const bool hasPrev = c > 0, hasNext = c < kCampaignWorldCount - 1;
    const bool nextOpen = hasNext && campaignChapterUnlocked(c + 1);
    const Color gray{.55f, .58f, .66f, 1};
    drawUiCard(w * .05f, h * .90f, w * .27f, h * .965f, hasPrev ? Color{.25f, .48f, .72f, 1} : gray);
    centered("PREV", w * .16f, h * .9325f - w * .017f, w * .034f, {1, 1, 1, hasPrev ? 1.0f : .55f});
    drawUiCard(w * .32f, h * .90f, w * .68f, h * .965f, {.18f, .52f, .75f, 1});
    centered("CHAPTERS", w * .50f, h * .9325f - w * .017f, w * .034f, {1, 1, 1, 1});
    drawUiCard(w * .73f, h * .90f, w * .95f, h * .965f,
               nextOpen ? Color{.19f, .52f, .38f, 1} : gray);
    centered(nextOpen || !hasNext ? "NEXT" : "LOCKED", w * .84f, h * .9325f - w * .017f, w * .034f,
             {1, 1, 1, nextOpen ? 1.0f : .55f});
}

void Renderer::handleCampaignTap(float x, float y) {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    if (screen_ == Screen::CampaignChapter) {
        const int c = campaignChapter_;
        if (y >= h * .90f && y <= h * .965f) {
            if (x >= w * .05f && x <= w * .27f && c > 0) {
                campaignChapter_ = c - 1;
            } else if (x >= w * .32f && x <= w * .68f) {
                screen_ = Screen::CampaignMap;
                mapDragging_ = false;
            } else if (x >= w * .73f && x <= w * .95f && c < kCampaignWorldCount - 1) {
                if (campaignChapterUnlocked(c + 1)) campaignChapter_ = c + 1;
                else audio_.play(Audio::Zap);
            }
            return;
        }
        for (int k = 0; k < kStagesPerChapter; ++k) {
            const float y0 = h * .19f + k * h * .125f;
            if (x < w * .07f || x > w * .93f || y < y0 || y > y0 + h * .105f) continue;
            const int stage = c * kStagesPerChapter + k + 1;
            if (stage <= campaignHighestUnlocked_) {
                audio_.play(Audio::Bounce);
                startCampaignStage(stage);
            } else {
                audio_.play(Audio::Zap);
            }
            return;
        }
        return;
    }
    if (y >= h * .90f && y <= h * .965f) {
        if (x >= w * .08f && x <= w * .46f) {
            screen_ = Screen::MainMenu;
        } else if (x >= w * .54f && x <= w * .92f) {
            openCampaignChapter((std::min(kCampaignStageCount, campaignHighestUnlocked_) - 1) / kStagesPerChapter);
        }
        return;
    }
    if (y < h * kListTop || y > h * kListBottom) return;
    const float pitch = h * (kCardHeight + kCardGap);
    for (int c = 0; c < kCampaignWorldCount; ++c) {
        const float y0 = h * kListTop + c * pitch - mapCam_;
        if (x < w * .05f || x > w * .95f || y < y0 || y > y0 + h * kCardHeight) continue;
        if (campaignChapterUnlocked(c)) {
            audio_.play(Audio::Bounce);
            openCampaignChapter(c);
        } else {
            audio_.play(Audio::Zap);
        }
        return;
    }
}

void Renderer::startCampaignStage(int stage) {
    stage = std::max(1, std::min(kCampaignStageCount, stage));
    if (stage > campaignHighestUnlocked_) return;
    campaignStage_ = stage;
    campaignMisses_ = 0;
    campaignPopCount_ = 0;
    campaignResultStars_ = 0;
    campaignResultBonus_ = 0;
    save_.campaignLivesLost = 0;
    const int world = (stage - 1) / 5;
    static const Mode worldModes[4] = {Mode::Classic, Mode::Bomb, Mode::Speed, Mode::Weather};
    mode_ = stage == 100 ? Mode::Chaos : worldModes[world % 4];
    resetGame();
    lives_ = std::max(lives_, 2);
}

void Renderer::finishCampaignStage() {
    const int stage = campaignStage_;
    const int index = stage - 1;
    const int goal = campaignGoal(stage);
    int stars = 1;
    if (score_ >= goal * 13 / 10) ++stars;
    if (save_.campaignLivesLost == 0) ++stars;
    const bool firstClear = save_.campaignStars[index] == 0;
    save_.campaignStars[index] = std::max(save_.campaignStars[index], static_cast<uint32_t>(stars));
    save_.campaignBestScores[index] = std::max(save_.campaignBestScores[index], score_);
    const int stageCoins = firstClear ? 10 + stage * 2 : (10 + stage * 2) / 3;
    gainCoins(stageCoins);
    save_.campaignXP += 25 + stage;
    campaignHighestUnlocked_ = std::min(kCampaignStageCount, std::max(campaignHighestUnlocked_, stage + 1));
    int bonus = 0;
    const int world = index / 5;
    if (stage % 5 == 0 && !((save_.campaignWorldRewards >> world) & 1u)) {
        save_.campaignWorldRewards |= 1u << world;
        bonus = world == 0 ? 500 : world == 1 ? 750 : world == 4 ? 1000 : world == 19 ? 5000 : 400 + world * 25;
        gainCoins(bonus);
        if (kRewardSkin[world] >= 0) save_.skinsUnlocked |= 1u << kRewardSkin[world];
        if (kRewardOutfit[world] >= 0) save_.outfitsUnlocked |= 1u << kRewardOutfit[world];
        if (world == 19) save_.campaignFinalTrophy = 1;
    }
    campaignResultStars_ = stars;
    campaignResultBonus_ = bonus;
    writeSave();
    audio_.play(Audio::LevelUp);
    audio_.play(Audio::Cheer);
    screen_ = Screen::GameOver;
}
