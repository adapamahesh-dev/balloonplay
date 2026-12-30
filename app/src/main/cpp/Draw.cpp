#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
const char *kModeNames[] = {"CLASSIC", "SPEED", "BOMB", "ICE", "COIN RUSH", "CHALLENGE",
                            "SURVIVAL", "CHAOS", "WEATHER", "NIGHT", "PARTY", "2 PLAYER"};
const char *kPowerNames[] = {"LIFE", "FREEZE", "MAGNET", "DOUBLE", "WIND", "AUTO", "TURBO", "LUCKY", "CLONE"};
const char *kPowerLabels[] = {"LIFE", "ICE", "MAG", "2X", "WIND", "AUTO", "TURBO", "LUCK", "CLONE"};
const char *kAchievementNames[] = {"FIRST POINT", "LEVEL 5", "LEVEL 10", "CENTURY", "COMBO 25",
                                   "COIN COLLECTOR", "POWER HUNTER", "SURVIVOR", "DAILY HERO"};
const char *kAchievementInfo[] = {"SCORE A POINT", "REACH LEVEL 5", "REACH LEVEL 10", "SCORE 100",
                                  "25 HITS IN A ROW", "HOLD 100 COINS", "3 POWER UPS IN A GAME",
                                  "PLAY 2 MINUTES", "30 POINTS IN CHALLENGE"};
float fitText(const char *text, float width, float maximum) {
    return std::min(maximum, width / std::max(1.0f, std::strlen(text) * .82f));
}
}

void Renderer::drawEnvironment(int env, float w, float h, float groundTop) {
    struct Palette { Color sky, ground, edge; };
    static const Palette palettes[] = {
            {{.43f, .78f, .96f, 1}, {.20f, .67f, .34f, 1}, {.12f, .52f, .26f, 1}},
            {{.50f, .84f, .98f, 1}, {.95f, .84f, .55f, 1}, {.85f, .72f, .42f, 1}},
            {{.35f, .16f, .45f, 1}, {.78f, .58f, .35f, 1}, {.60f, .40f, .20f, 1}},
            {{.96f, .55f, .35f, 1}, {.30f, .30f, .34f, 1}, {.20f, .20f, .24f, 1}},
            {{.42f, .62f, .90f, 1}, {.58f, .70f, .86f, 1}, {.42f, .54f, .76f, 1}},
            {{.30f, .85f, .88f, 1}, {.93f, .82f, .52f, 1}, {.20f, .70f, .38f, 1}},
            {{.02f, .02f, .10f, 1}, {.45f, .45f, .50f, 1}, {.30f, .30f, .36f, 1}},
            {{.34f, .58f, .84f, 1}, {.62f, .76f, .90f, 1}, {.42f, .60f, .80f, 1}},
            {{.45f, .30f, .75f, 1}, {.30f, .60f, .30f, 1}, {.20f, .45f, .22f, 1}},
            {{.30f, .08f, .08f, 1}, {.20f, .10f, .08f, 1}, {1.0f, .40f, .10f, 1}},
            {{.04f, .07f, .18f, 1}, {.15f, .19f, .28f, 1}, {.25f, .30f, .42f, 1}}
    };
    Palette p = palettes[env];
    if (themeOn_ && env == 0) p.sky = themeColor(.10f, 1);
    const float t = elapsedSeconds_;
    for (int i = 0; i < 24; ++i) {
        const float glow = (i / 23.0f) * .18f;
        addRect(0, groundTop * i / 24.0f, w, groundTop * (i + 1) / 24.0f + 1,
                {p.sky.r + (1 - p.sky.r) * glow, p.sky.g + (1 - p.sky.g) * glow,
                 p.sky.b + (1 - p.sky.b) * glow, 1});
    }
    addRect(0, groundTop, w, h, p.ground);
    addRect(0, groundTop, w, groundTop + 14, p.edge);
    addRect(0, groundTop + 14, w, groundTop + 18, {1, 1, 1, .18f});

    auto cloud = [&](float baseX, float y, float scale, float speed, Color color) {
        const float x = std::fmod(baseX + t * speed, w + 300.0f) - 150.0f;
        addCircle(x, y, 34 * scale, color);
        addCircle(x + 34 * scale, y - 14 * scale, 42 * scale, color);
        addCircle(x + 74 * scale, y, 32 * scale, color);
        addRect(x, y, x + 74 * scale, y + 32 * scale, color);
    };
    auto stars = [&](int count, float alpha) {
        for (int i = 0; i < count; ++i) {
            const float twinkle = .6f + .4f * std::sin(t * 2.0f + i);
            addCircle(w * std::fmod(.05f + i * .0837f, .95f), 60.0f + std::fmod(i * 71.0f, groundTop * .6f),
                      3.5f, {1, 1, 1, alpha * twinkle}, 10);
        }
    };
    auto sea = [&]() {
        addRect(0, groundTop - 80, w, groundTop, {.10f, .50f, .85f, 1});
        for (int i = 0; i < 8; ++i) {
            const float x = std::fmod(i * w / 7.0f + t * 30.0f, w + 100.0f) - 50.0f;
            addRect(x, groundTop - 55 + (i % 3) * 14, x + 70, groundTop - 49 + (i % 3) * 14, {1, 1, 1, .6f});
        }
    };
    auto palm = [&](float x) {
        addRect(x - 9, groundTop - 190, x + 9, groundTop, {.50f, .33f, .18f, 1});
        for (int i = 0; i < 5; ++i) {
            const float a = -kPi * (.1f + i * .2f);
            addTriangle(x, groundTop - 190, x + std::cos(a) * 110 - 10, groundTop - 190 + std::sin(a) * 60 + 30,
                        x + std::cos(a) * 110 + 10, groundTop - 190 + std::sin(a) * 60 + 20, {.12f, .62f, .25f, 1});
        }
        addCircle(x - 8, groundTop - 182, 8, {.4f, .25f, .1f, 1}, 10);
        addCircle(x + 9, groundTop - 180, 8, {.4f, .25f, .1f, 1}, 10);
    };
    auto tower = [&](float x, float width, float height, Color body, Color roof) {
        addRect(x, groundTop - height, x + width, groundTop, body);
        addTriangle(x - 10, groundTop - height, x + width * .5f, groundTop - height - width * .9f,
                    x + width + 10, groundTop - height, roof);
        addRect(x + width * .4f, groundTop - height * .6f, x + width * .6f, groundTop - height * .6f + 34,
                {.1f, .1f, .25f, 1});
    };

    switch (env) {
        case 0: {
            cloud(w * .1f, 105, 1.0f, 12, {1, 1, 1, .85f});
            cloud(w * .6f, 190, .7f, 8, {1, 1, 1, .7f});
            addCircle(w * .83f, 78, 48, {1.0f, .88f, .28f, 1});
            const float slideX = w * .75f;
            addRect(slideX, groundTop - 120, slideX + 11, groundTop, {.25f, .34f, .56f, 1});
            addTriangle(slideX + 8, groundTop - 116, slideX + 98, groundTop - 24, slideX + 78, groundTop - 14,
                        {.96f, .37f, .25f, 1});
            addRect(slideX - 22, groundTop - 120, slideX + 38, groundTop - 108, {.96f, .68f, .18f, 1});
            break;
        }
        case 1:
            addCircle(w * .80f, 100, 52, {1.0f, .90f, .35f, 1});
            cloud(w * .15f, 130, .9f, 10, {1, 1, 1, .85f});
            sea();
            addRect(w * .18f - 3, groundTop - 120, w * .18f + 3, groundTop + 40, {.5f, .35f, .2f, 1});
            addTriangle(w * .18f - 90, groundTop - 110, w * .18f, groundTop - 190, w * .18f + 90, groundTop - 110,
                        {.95f, .30f, .35f, 1});
            addTriangle(w * .18f - 30, groundTop - 110, w * .18f, groundTop - 190, w * .18f + 30, groundTop - 110,
                        {1, 1, 1, 1});
            break;
        case 2: {
            stars(14, .8f);
            const float cx = w * .5f;
            for (int i = 0; i < 6; ++i) {
                const float l = cx - 260 + i * 86.7f;
                addTriangle(l, groundTop - 40, l + 43.3f, groundTop - 280, l + 86.7f, groundTop - 40,
                            i % 2 ? Color{1, 1, 1, 1} : Color{.9f, .15f, .25f, 1});
            }
            addRect(cx - 260, groundTop - 70, cx + 260, groundTop, {.85f, .2f, .3f, 1});
            addRect(cx - 40, groundTop - 70, cx + 40, groundTop, {.15f, .05f, .2f, 1});
            addRect(cx - 2, groundTop - 340, cx + 2, groundTop - 280, {.9f, .9f, .9f, 1});
            addTriangle(cx + 2, groundTop - 340, cx + 50, groundTop - 322, cx + 2, groundTop - 304, {1, .8f, .2f, 1});
            break;
        }
        case 3: {
            addCircle(w * .5f, groundTop - 40, 150, {1.0f, .78f, .35f, .8f});
            for (int i = 0; i < 6; ++i) {
                const float left = w * (.02f + i * .17f);
                const float bh = 100.0f + (i * 53 % 170);
                addRect(left, groundTop - bh, left + w * .13f, groundTop, {.20f, .15f, .25f, 1});
                for (int row = 0; row < 3; ++row)
                    addRect(left + 14, groundTop - bh + 20 + row * 34, left + 30, groundTop - bh + 36 + row * 34,
                            {1, .85f, .4f, .85f});
            }
            addRect(w * .88f, groundTop - 90, w * .88f + 5, groundTop, {.2f, .2f, .24f, 1});
            addCircle(w * .88f + 2, groundTop - 94, 7, std::sin(t * 5) > 0 ? Color{1, .2f, .2f, 1} : Color{.4f, 0, 0, 1}, 10);
            break;
        }
        case 4:
            cloud(w * .05f, 120, 1.3f, 14, {1, 1, 1, .45f});
            cloud(w * .5f, 220, 1.0f, 9, {1, 1, 1, .40f});
            cloud(w * .8f, 90, .8f, 18, {1, .95f, 1, .40f});
            tower(w * .1f, 70, 150, {1, .95f, .8f, 1}, {.95f, .75f, .2f, 1});
            tower(w * .78f, 80, 190, {1, .95f, .8f, 1}, {.95f, .75f, .2f, 1});
            for (int i = 0; i < 6; ++i) addCircle(w * (.1f + i * .16f), groundTop + 4, 46, {.58f, .70f, .86f, 1});
            break;
        case 5:
            addCircle(w * .5f, 90, 50, {1.0f, .92f, .4f, 1});
            sea();
            palm(w * .14f);
            palm(w * .86f);
            break;
        case 6:
            stars(26, 1.0f);
            addCircle(w * .75f, 170, 80, {.85f, .45f, .25f, 1});
            addCircle(w * .72f, 150, 22, {.7f, .3f, .15f, 1});
            addRect(w * .75f - 130, 164, w * .75f + 130, 174, {.95f, .8f, .6f, .8f});
            for (int i = 0; i < 4; ++i)
                addCircle(w * (.15f + i * .25f), groundTop + 40 + (i % 2) * 40, 26, {.33f, .33f, .38f, 1});
            break;
        case 7:
            addCircle(w * .82f, 112, 54, {1, 1, 1, .92f});
            addTriangle(0, groundTop, w * .28f, groundTop - 210, w * .56f, groundTop, {.30f, .48f, .66f, 1});
            addTriangle(w * .36f, groundTop, w * .68f, groundTop - 270, w, groundTop, {.24f, .40f, .61f, 1});
            addTriangle(w * .14f, groundTop - 106, w * .28f, groundTop - 210, w * .42f, groundTop - 106, {.82f, .91f, .98f, 1});
            addTriangle(w * .52f, groundTop - 136, w * .68f, groundTop - 270, w * .84f, groundTop - 136, {.82f, .91f, .98f, 1});
            for (int i = 0; i < 24; ++i) {
                const float y = std::fmod(i * 97.0f + t * (40.0f + i % 4 * 12.0f), groundTop);
                addCircle(std::fmod(i * 61.0f + std::sin(t + i) * 20.0f + w, w), y, 4, {1, 1, 1, .9f}, 8);
            }
            break;
        case 8: {
            stars(10, .8f);
            addCircle(w * .15f, 120, 40, {1, .95f, .7f, 1});
            const Color stone{.78f, .76f, .86f, 1}, roof{.55f, .20f, .65f, 1};
            addRect(w * .3f, groundTop - 190, w * .7f, groundTop, stone);
            tower(w * .22f, 70, 260, stone, roof);
            tower(w * .66f, 70, 260, stone, roof);
            tower(w * .44f, 80, 330, stone, roof);
            addRect(w * .46f, groundTop - 90, w * .54f, groundTop, {.25f, .12f, .3f, 1});
            addTriangle(w * .5f, groundTop - 450, w * .5f + 40, groundTop - 435, w * .5f, groundTop - 420, {1, .8f, .2f, 1});
            break;
        }
        case 9: {
            addTriangle(w * .1f, groundTop, w * .5f, groundTop - 340, w * .9f, groundTop, {.25f, .15f, .15f, 1});
            addCircle(w * .5f, groundTop - 340, 38 + 4 * std::sin(t * 4), {1, .45f, .1f, .9f});
            addRect(w * .5f - 12, groundTop - 340, w * .5f + 12, groundTop, {1, .4f, .05f, .8f});
            for (int i = 0; i < 12; ++i) {
                const float y = groundTop - 340 - std::fmod(i * 53.0f + t * 70.0f, 360.0f);
                addCircle(w * .5f + std::sin(t + i * 2.0f) * 90.0f, y, 5, {1, .6f, .2f, .8f}, 8);
            }
            for (int i = 0; i < 5; ++i)
                addRect(w * (.05f + i * .2f), groundTop + 40, w * (.05f + i * .2f) + 90, groundTop + 48, {1, .45f, .1f, 1});
            break;
        }
        default: {
            addCircle(w * .18f, 120, 48, {.86f, .91f, 1.0f, 1});
            addCircle(w * .15f, 110, 48, {.04f, .07f, .18f, 1});
            stars(18, .9f);
            for (int i = 0; i < 6; ++i) {
                const float left = w * (.03f + i * .17f);
                const float bh = 90.0f + (i % 3) * 58.0f;
                addRect(left, groundTop - bh, left + w * .12f, groundTop, {.09f, .12f, .20f, 1});
                addRect(left + w * .03f, groundTop - bh + 24, left + w * .05f, groundTop - bh + 44, {1.0f, .80f, .28f, .8f});
            }
            break;
        }
    }
    if (!saveWritable_) addText("SAVE DATA ERROR", w * .08f, height_ - 35.0f, 18, {1, .2f, .2f, 1});
}

void Renderer::drawBalloon(const FallingObject &b, int index) {
    if (!b.active) return;
    static const Color skins[5][6] = {
            {{.96f, .20f, .39f, 1}, {.62f, .25f, .96f, 1}, {.20f, .72f, .36f, 1}, {1.0f, .55f, .10f, 1}, {.10f, .65f, .92f, 1}, {.96f, .35f, .65f, 1}},
            {{1, .45f, .70f, 1}, {1, .65f, .80f, 1}, {.95f, .35f, .55f, 1}, {1, .75f, .85f, 1}, {.85f, .30f, .60f, 1}, {1, .55f, .75f, 1}},
            {{.10f, .55f, .90f, 1}, {.20f, .75f, .95f, 1}, {.05f, .40f, .75f, 1}, {.30f, .85f, .90f, 1}, {.15f, .65f, .80f, 1}, {.40f, .60f, 1, 1}},
            {{.15f, .70f, .30f, 1}, {.30f, .80f, .40f, 1}, {.10f, .55f, .25f, 1}, {.55f, .85f, .30f, 1}, {.20f, .65f, .45f, 1}, {.40f, .75f, .20f, 1}},
            {{1, .80f, .15f, 1}, {.95f, .65f, .10f, 1}, {1, .88f, .35f, 1}, {.90f, .55f, .10f, 1}, {1, .75f, .25f, 1}, {.98f, .70f, .05f, 1}}
    };
    const float r = b.radius;
    Color color = skins[std::max(0, std::min(4, static_cast<int>(save_.skin)))][index % 6];
    if (mode_ == Mode::Ice) color = {.36f, .80f, 1, 1};
    const float pulse = std::sin(b.age * 6.0f);
    switch (b.type) {
        case 1: color = {.5f + .5f * std::sin(b.age * 4.0f), .5f + .5f * std::sin(b.age * 4.0f + 2.1f),
                         .5f + .5f * std::sin(b.age * 4.0f + 4.2f), 1}; break;
        case 2: color = {.95f, .35f, .70f, 1}; break;
        case 3: color = {.92f, .95f, 1, .35f + .5f * (.5f + .5f * std::sin(b.age * 2.5f))}; break;
        case 4: color = {1, .90f, .20f, 1}; break;
        case 5: color = {.90f, .15f, .20f, 1}; break;
        case 6: color = {1, .40f, .08f, 1}; break;
        case 7: color = {.35f, .90f, 1, 1}; break;
        case 8: color = {.25f, .45f, .95f, 1}; break;
        case 9: color = {.98f, .95f, .72f, 1}; break;
        default: break;
    }
    progression::Balloon collectible{};
    const bool custom = b.type == 0 && progression_.selectedBalloon != 0 &&
                        progression::getBalloon(progression_.selectedBalloon, collectible);
    if (custom) {
        color = {collectible.primary.r / 255.0f, collectible.primary.g / 255.0f,
                 collectible.primary.b / 255.0f, 1};
    }
    const int mastery = progression::masteryLevel(progression_.masteryXp[progression_.selectedBalloon]);
    if (mastery >= 5) {
        for (int i = 1; i <= 3; ++i)
            addCircle(b.x - b.velocityX * .025f * i, b.y - b.velocityY * .025f * i,
                      r * (.22f - i * .04f), {color.r, color.g, color.b, .35f});
    }
    if (mastery >= 20) addCircle(b.x, b.y, r * 1.35f, {color.r, color.g, color.b, .22f});
    if (mastery >= 40) addCircle(b.x, b.y, r * 1.18f, {1, .84f, .25f, .28f});
    if (mode_ == Mode::Night) addCircle(b.x, b.y, r * 1.7f, {1, .95f, .6f, .18f});
    addRect(b.x - 1.5f, b.y + r, b.x + 1.5f, b.y + r + 65, {.9f, .9f, .95f, std::min(1.0f, color.a + .3f)});
    addCircle(b.x, b.y, r, color);
    if (custom) {
        const Color accent{collectible.secondary.r / 255.0f, collectible.secondary.g / 255.0f,
                           collectible.secondary.b / 255.0f, 1};
        switch (collectible.pattern) {
            case progression::Pattern::Solid:
                addCircle(b.x, b.y + r * .22f, r * .22f, accent, 12);
                break;
            case progression::Pattern::Stripes:
                addRect(b.x - r * .75f, b.y - r * .12f, b.x + r * .75f, b.y + r * .12f, accent);
                break;
            case progression::Pattern::Dots:
                for (int i = -1; i <= 1; ++i) addCircle(b.x + i * r * .42f, b.y + r * .18f, r * .12f, accent, 10);
                break;
            case progression::Pattern::Stars:
                addStar(b.x, b.y + r * .12f, r * .42f, accent);
                break;
            case progression::Pattern::Swirl:
                addCircle(b.x, b.y + r * .1f, r * .48f, accent, 16);
                addCircle(b.x + r * .12f, b.y, r * .32f, color, 16);
                break;
        }
    }
    if (mastery >= 10) addStar(b.x, b.y - r * .35f, r * .15f, {1, 1, 1, .9f});
    if (mastery >= 50) {
        addRect(b.x - r * .3f, b.y - r * 1.08f, b.x + r * .3f, b.y - r * .95f, {1, .85f, .2f, 1});
        addTriangle(b.x - r * .3f, b.y - r, b.x, b.y - r * 1.3f,
                    b.x + r * .3f, b.y - r, {1, .85f, .2f, 1});
    }
    addCircle(b.x - r * .3f, b.y - r * .32f, r * .22f, {1, 1, 1, .65f * color.a});
    switch (b.type) {
        case 2:
            addRect(b.x - r * .8f, b.y - 4, b.x + r * .8f, b.y + 4, {1, .9f, .2f, 1});
            addRect(b.x - 4, b.y - r * .8f, b.x + 4, b.y + r * .8f, {1, .9f, .2f, 1});
            break;
        case 4:
            addTriangle(b.x + 4, b.y - r * .6f, b.x - r * .4f, b.y + 4, b.x + 2, b.y + 2, {.4f, .3f, 0, 1});
            addTriangle(b.x - 2, b.y - 2, b.x + r * .4f, b.y - 2, b.x - 4, b.y + r * .6f, {.4f, .3f, 0, 1});
            break;
        case 6:
            addCircle(b.x, b.y + r * .15f, r * .5f, {1, .85f, .2f, 1});
            addTriangle(b.x - r * .4f, b.y - r * .7f, b.x, b.y - r - 8 - 5 * pulse, b.x + r * .4f, b.y - r * .7f, {1, .7f, .1f, 1});
            break;
        case 7:
            addTriangle(b.x, b.y - r * .55f, b.x - r * .4f, b.y, b.x + r * .4f, b.y, {1, 1, 1, .9f});
            addTriangle(b.x, b.y + r * .55f, b.x - r * .4f, b.y, b.x + r * .4f, b.y, {.8f, .95f, 1, .9f});
            break;
        case 8:
            if (b.shield) addCircle(b.x, b.y, r * 1.25f, {.5f, .75f, 1, .35f});
            break;
        case 9:
            addCircle(b.x - r * .35f, b.y + r * .2f, r * .6f, {.12f, .12f, .25f, .0f});
            addCircle(b.x + r * .25f, b.y + r * .25f, r * .12f, {.8f, .75f, .5f, 1}, 10);
            addCircle(b.x + r * .1f, b.y - r * .15f, r * .08f, {.8f, .75f, .5f, 1}, 10);
            break;
        default: break;
    }
}

void Renderer::drawObstacle(const Obstacle &o) {
    const float d = o.velocityX >= 0 ? 1.0f : -1.0f;
    const float r = o.radius;
    const float flap = std::sin(o.age * 14.0f);
    switch (o.kind) {
        case 0:
            addCircle(o.x, o.y, r * .6f, {.15f, .15f, .2f, 1});
            addTriangle(o.x - 6, o.y, o.x + 6, o.y, o.x, o.y - r * (1.0f + .6f * flap), {.25f, .25f, .35f, 1});
            addTriangle(o.x + d * r * .5f, o.y - 3, o.x + d * r * .5f, o.y + 3, o.x + d * r * .95f, o.y, {1, .6f, .1f, 1});
            break;
        case 1:
            addTriangle(o.x - r * 1.3f, o.y - r * (.2f + .5f * flap), o.x, o.y - 8, o.x, o.y + 10, {.45f, .30f, .15f, 1});
            addTriangle(o.x + r * 1.3f, o.y - r * (.2f + .5f * flap), o.x, o.y - 8, o.x, o.y + 10, {.45f, .30f, .15f, 1});
            addCircle(o.x, o.y, r * .5f, {.35f, .22f, .1f, 1});
            addCircle(o.x + d * r * .3f, o.y - r * .15f, r * .25f, {1, 1, 1, 1});
            addTriangle(o.x + d * r * .45f, o.y - r * .2f, o.x + d * r * .45f, o.y - r * .05f, o.x + d * r * .8f, o.y - r * .1f, {1, .8f, .1f, 1});
            break;
        case 2:
            addRect(o.x - r * 1.2f, o.y - r * .2f, o.x + r * 1.2f, o.y + r * .2f, {.95f, .95f, 1, 1});
            addTriangle(o.x - r * .3f, o.y, o.x + r * .3f, o.y, o.x - d * r * .2f, o.y + r * .9f, {.85f, .2f, .25f, 1});
            addTriangle(o.x - d * r * 1.2f, o.y - r * .2f, o.x - d * r * .8f, o.y - r * .2f, o.x - d * r * 1.2f, o.y - r * .7f, {.85f, .2f, .25f, 1});
            for (int i = -2; i <= 2; ++i) addCircle(o.x + i * r * .3f + d * r * .1f, o.y - r * .02f, 4, {.3f, .6f, .9f, 1}, 8);
            break;
        case 3:
            addCircle(o.x, o.y, r * .7f, {.85f, .25f, .25f, 1});
            addRect(o.x - d * r * 1.5f, o.y - 5, o.x - d * r * .4f, o.y + 5, {.7f, .15f, .15f, 1});
            addRect(o.x - r * (.9f + .5f * std::cos(o.age * 30.0f)), o.y - r * .85f,
                    o.x + r * (.9f + .5f * std::cos(o.age * 30.0f)), o.y - r * .75f, {.2f, .2f, .2f, 1});
            addRect(o.x - r * .6f, o.y + r * .8f, o.x + r * .6f, o.y + r * .86f, {.2f, .2f, .2f, 1});
            addCircle(o.x + d * r * .25f, o.y - r * .1f, r * .3f, {.7f, .9f, 1, 1});
            break;
        case 4:
            addRect(o.x - r * .6f, o.y - r * .25f, o.x + r * .6f, o.y + r * .25f, {.15f, .15f, .2f, 1});
            for (int s = -1; s <= 1; s += 2) {
                addRect(o.x + s * r * .6f - 2, o.y - r * .5f, o.x + s * r * .6f + 2, o.y, {.3f, .3f, .35f, 1});
                addRect(o.x + s * r * (.6f + .5f * std::fabs(std::cos(o.age * 30.0f))) - 3, o.y - r * .55f,
                        o.x + s * r * (.6f - .5f * std::fabs(std::cos(o.age * 30.0f))) + 3, o.y - r * .5f, {.6f, .6f, .7f, 1});
            }
            addCircle(o.x, o.y, r * .15f, {1, .2f, .2f, 1}, 8);
            break;
        case 5:
            addTriangle(o.x, o.y - r, o.x - r * .7f, o.y, o.x + r * .7f, o.y, {1, .35f, .55f, 1});
            addTriangle(o.x, o.y + r, o.x - r * .7f, o.y, o.x + r * .7f, o.y, {1, .8f, .2f, 1});
            for (int i = 1; i <= 4; ++i)
                addCircle(o.x - d * i * 4 + std::sin(o.age * 4 + i) * 6, o.y + r + i * 14, 5, {.3f, .6f, 1, 1}, 8);
            break;
        case 6:
            addCircle(o.x, o.y, r * .6f, {.25f, .25f, .32f, 1});
            addCircle(o.x - r * .6f, o.y + r * .1f, r * .45f, {.30f, .30f, .38f, 1});
            addCircle(o.x + r * .6f, o.y + r * .1f, r * .45f, {.30f, .30f, .38f, 1});
            if (std::sin(o.age * 8) > 0) {
                addTriangle(o.x - 8, o.y + r * .6f, o.x + 14, o.y + r * .6f, o.x - 2, o.y + r * 1.3f, {1, .95f, .3f, 1});
            }
            break;
        case 7:
            for (int i = 0; i < 6; ++i) {
                const float half = 16.0f + (5 - i) * 8.0f;
                const float cx = o.x + std::sin(o.age * 6 + i) * 10.0f;
                addRect(cx - half, o.y - 80 + i * 26, cx + half, o.y - 56 + i * 26, {.6f, .6f, .65f, .9f});
            }
            break;
        case 8:
            if (o.velocityY < 0) {
                addRect(o.x - 3, o.y, o.x + 3, o.y + 28, {1, .6f, .2f, 1});
                addCircle(o.x, o.y, 8, {1, .9f, .4f, 1}, 10);
            } else {
                const float fade = std::max(0.0f, 1.0f - o.age);
                for (int i = 0; i < 14; ++i) {
                    const float a = i * 2 * kPi / 14;
                    addCircle(o.x + std::cos(a) * o.radius, o.y + std::sin(a) * o.radius, 6,
                              i % 2 ? Color{1, .3f, .3f, fade} : Color{1, .9f, .3f, fade}, 8);
                }
            }
            break;
        default:
            addCircle(o.x, o.y, r * .6f, {.60f, .65f, .75f, 1});
            addCircle(o.x - r * .6f, o.y + r * .1f, r * .45f, {.65f, .70f, .80f, 1});
            addCircle(o.x + r * .6f, o.y + r * .1f, r * .45f, {.65f, .70f, .80f, 1});
            break;
    }
}

void Renderer::drawCharacter(float cx, float feet, float s, Color shirt, float armRaise, int character) {
    const auto x = [&](float offset) { return cx + offset * s; };
    const auto y = [&](float offset) { return feet + offset * s; };
    const float leftHandX = -43.0f - 5.0f * armRaise;
    const float rightHandX = 43.0f + 5.0f * armRaise;
    const float handY = -35.0f - 80.0f * armRaise;
    Color skin{.95f, .68f, .46f, 1};
    Color legs{.13f, .20f, .48f, 1};
    Color eye{.15f, .12f, .10f, 1};
    if (character == 1) { skin = {.72f, .78f, .86f, 1}; legs = {.38f, .43f, .52f, 1}; eye = {.2f, .9f, 1, 1}; }
    else if (character == 2) { skin = {.45f, .88f, .42f, 1}; legs = {.22f, .55f, .28f, 1}; eye = {.05f, .05f, .08f, 1}; }
    else if (character == 3) { skin = {.95f, .68f, .46f, 1}; legs = {.10f, .10f, .14f, 1}; }
    else if (character == 4) { skin = {.72f, .45f, .90f, 1}; legs = {.45f, .25f, .62f, 1}; eye = {1, 1, 1, 1}; }
    addRect(x(-24), y(-70), x(24), y(-18), shirt);
    addRect(x(-22), y(-18), x(-8), feet, legs);
    addRect(x(8), y(-18), x(22), feet, legs);
    addTriangle(x(-22), y(-62), x(leftHandX - 5), y(handY + 3), x(leftHandX + 5), y(handY - 3), skin);
    addTriangle(x(22), y(-62), x(rightHandX + 5), y(handY + 3), x(rightHandX - 5), y(handY - 3), skin);
    addCircle(x(leftHandX), y(handY), 7 * s, skin);
    addCircle(x(rightHandX), y(handY), 7 * s, skin);
    if (character == 1) {
        addRect(x(-24), y(-118), x(24), y(-72), skin);
        addRect(x(-17), y(-106), x(-3), y(-94), eye);
        addRect(x(3), y(-106), x(17), y(-94), eye);
        addRect(x(-12), y(-86), x(12), y(-80), {.25f, .28f, .35f, 1});
        addRect(x(-2), y(-134), x(2), y(-118), {.38f, .43f, .52f, 1});
        addCircle(cx, y(-136), 6 * s, {1, .3f, .3f, 1});
        addRect(x(-12), y(-60), x(12), y(-44), {.2f, .9f, 1, 1});
    } else if (character == 2) {
        addCircle(cx, y(-98), 27 * s, skin);
        addRect(x(-1.5f), y(-136), x(1.5f), y(-118), skin);
        addCircle(cx, y(-138), 5 * s, {1, .9f, .3f, 1});
        addTriangle(x(-22), y(-100), x(-6), y(-104), x(-12), y(-86), eye);
        addTriangle(x(22), y(-100), x(6), y(-104), x(12), y(-86), eye);
    } else if (character == 3) {
        addCircle(cx, y(-94), 24 * s, {.12f, .12f, .16f, 1});
        addRect(x(-18), y(-102), x(18), y(-90), skin);
        addCircle(x(-8), y(-96), 3.5f * s, eye);
        addCircle(x(8), y(-96), 3.5f * s, eye);
        addRect(x(-24), y(-110), x(24), y(-104), {.85f, .15f, .15f, 1});
        addRect(x(20), y(-110), x(40), y(-104), {.85f, .15f, .15f, 1});
    } else if (character == 4) {
        addCircle(cx, y(-96), 28 * s, skin);
        addTriangle(x(-24), y(-112), x(-14), y(-118), x(-26), y(-140), skin);
        addTriangle(x(24), y(-112), x(14), y(-118), x(26), y(-140), skin);
        addCircle(cx, y(-102), 10 * s, {1, 1, 1, 1});
        addCircle(cx, y(-102), 5 * s, {.1f, .05f, .15f, 1});
        addRect(x(-14), y(-84), x(14), y(-78), {1, 1, 1, 1});
    } else {
        addCircle(cx, y(-94), 24 * s, skin);
        addCircle(x(-9), y(-100), 4 * s, eye);
        addCircle(x(9), y(-100), 4 * s, eye);
        addRect(x(-20), y(-124), x(20), y(-112), {.19f, .12f, .08f, 1});
    }
}

void Renderer::drawKid(float kidX, Color shirt, float hitAnimationSeconds, int character) {
    drawCharacter(kidX, height_ - kGroundHeight + 8.0f, kKidScale, shirt,
                  std::min(1.0f, hitAnimationSeconds / .26f), character);
}

void Renderer::drawMenuBackground() {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    const float unit = std::min(w, h);
    const float t = mapTime_;
    for (int i = 0; i < 24; ++i) {
        const float f = i / 23.0f;
        Color sky{.60f + .25f * f, .86f + .10f * f, 1.0f - .06f * f, 1};
        if (themeOn_) {
            const Color top = themeColor(.20f, 1), bottom = themeColor(.60f, 1);
            sky = {top.r + (bottom.r - top.r) * f, top.g + (bottom.g - top.g) * f,
                   top.b + (bottom.b - top.b) * f, 1};
        }
        addRect(0, h * i / 24.0f, w, h * (i + 1) / 24.0f + 1, sky);
    }

    auto stroke = [&](float x1, float y1, float x2, float y2, float width, Color color) {
        const float dx = x2 - x1, dy = y2 - y1;
        const float length = std::sqrt(dx * dx + dy * dy);
        if (length <= 0) return;
        const float nx = -dy * width * .5f / length, ny = dx * width * .5f / length;
        addTriangle(x1 + nx, y1 + ny, x1 - nx, y1 - ny, x2 + nx, y2 + ny, color);
        addTriangle(x1 - nx, y1 - ny, x2 - nx, y2 - ny, x2 + nx, y2 + ny, color);
    };

    const float sunX = w * .87f, sunY = h * .10f, sunR = unit * .055f;
    for (int i = 0; i < 12; ++i) {
        const float a = i * (2 * kPi / 12) + t * .025f;
        stroke(sunX + std::cos(a) * sunR * 1.35f, sunY + std::sin(a) * sunR * 1.35f,
               sunX + std::cos(a) * sunR * 2.0f, sunY + std::sin(a) * sunR * 2.0f,
               unit * .008f, {1, .82f, .35f, .48f});
    }
    addCircle(sunX, sunY, sunR * 1.25f, {1, .91f, .55f, .35f}, 24);
    addCircle(sunX, sunY, sunR, {1, .87f, .32f, .90f}, 24);
    addCircle(sunX - sunR * .25f, sunY - sunR * .3f, sunR * .25f, {1, 1, .85f, .65f}, 10);

    const Color rainbow[] = {{1,.39f,.48f,.28f}, {1,.68f,.27f,.28f},
                             {1,.88f,.34f,.28f}, {.35f,.83f,.59f,.28f},
                             {.32f,.70f,.97f,.28f}, {.68f,.49f,.92f,.28f}};
    const float rainbowX = w * .18f, rainbowY = h * .63f;
    const float outer = unit * .48f, band = unit * .025f;
    for (int c = 0; c < 6; ++c) {
        const float r1 = outer - c * band, r2 = r1 - band;
        for (int i = 0; i < 20; ++i) {
            const float a = kPi + kPi * i / 20.0f, b = kPi + kPi * (i + 1) / 20.0f;
            const float x1 = rainbowX + std::cos(a) * r1, y1 = rainbowY + std::sin(a) * r1;
            const float x2 = rainbowX + std::cos(b) * r1, y2 = rainbowY + std::sin(b) * r1;
            const float x3 = rainbowX + std::cos(a) * r2, y3 = rainbowY + std::sin(a) * r2;
            const float x4 = rainbowX + std::cos(b) * r2, y4 = rainbowY + std::sin(b) * r2;
            addTriangle(x1, y1, x2, y2, x3, y3, rainbow[c]);
            addTriangle(x2, y2, x4, y4, x3, y3, rainbow[c]);
        }
    }

    for (int i = 0; i < 5; ++i) {
        const float x = std::fmod(w * (.24f * i) + t * (unit * .006f + i * unit * .001f), w * 1.4f) - w * .2f;
        const float y = h * (.18f + i * .16f);
        const float r = unit * (.045f + .008f * (i % 2));
        const Color cloud{1, 1, 1, .55f};
        addCircle(x, y, r * .7f, cloud, 12);
        addCircle(x + r * .7f, y - r * .2f, r, cloud, 12);
        addCircle(x + r * 1.5f, y, r * .7f, cloud, 12);
        addRect(x, y, x + r * 1.5f, y + r * .55f, cloud);
    }

    const Color festival[] = {{1,.37f,.48f,.75f}, {1,.72f,.24f,.75f},
                              {.27f,.75f,.91f,.75f}, {.72f,.48f,.91f,.75f},
                              {.32f,.80f,.58f,.75f}};
    for (int i = 0; i < 3; ++i) {
        const float r = unit * (.038f + .006f * (i % 2));
        const float x = w * (.16f + .34f * i) + std::sin(t * .22f + i) * unit * .025f;
        const float y = h * (.33f + .22f * i) + std::sin(t * .28f + i * 2) * unit * .018f;
        addTriangle(x - r * .85f, y, x + r * .85f, y, x, y + r * 1.35f, festival[i]);
        addCircle(x, y, r, festival[i], 16);
        addCircle(x, y - r * .06f, r * .53f, {1, .94f, .72f, .35f}, 12);
        stroke(x - r * .3f, y + r * .95f, x - r * .2f, y + r * 1.55f, unit * .002f, {1, 1, 1, .75f});
        stroke(x + r * .3f, y + r * .95f, x + r * .2f, y + r * 1.55f, unit * .002f, {1, 1, 1, .75f});
        addRect(x - r * .28f, y + r * 1.5f, x + r * .28f, y + r * 1.8f, {.72f, .45f, .23f, .8f});
    }
    for (int i = 0; i < 7; ++i) {
        const float r = unit * (.016f + .004f * (i % 3));
        const float x = w * (.07f + .14f * i) + std::sin(t * .45f + i) * unit * .018f;
        const float y = h * (1.08f - std::fmod(.16f * i + t * (.008f + i * .0007f), 1.2f));
        stroke(x, y + r, x + r * .12f, y + r * 2.3f, unit * .0018f, {1, 1, 1, .75f});
        addTriangle(x - r * .22f, y + r * .85f, x + r * .22f, y + r * .85f,
                    x, y + r * 1.2f, festival[i % 5]);
        addCircle(x, y, r, festival[i % 5], 16);
        addCircle(x - r * .3f, y - r * .3f, r * .22f, {1, 1, 1, .7f}, 8);
    }

    for (int i = 0; i < 2; ++i) {
        const float x = std::fmod(w * (.25f + i * .55f) + t * unit * .012f, w * 1.3f) - w * .15f;
        const float y = h * (.25f + i * .54f) + std::sin(t * .35f + i) * unit * .01f;
        const float r = unit * .035f;
        addCircle(x - r * .55f, y, r * .65f, festival[(i + 2) % 5], 12);
        addCircle(x + r * .55f, y, r * .65f, festival[(i + 2) % 5], 12);
        addRect(x - r * .55f, y - r * .65f, x + r * .55f, y + r * .65f, festival[(i + 2) % 5]);
        addTriangle(x - r * 1.2f, y, x - r * 1.65f, y - r * .55f,
                    x - r * 1.65f, y + r * .55f, {1, .76f, .37f, .8f});
        addRect(x - r * .35f, y + r * .65f, x + r * .4f, y + r * .95f, {.85f, .53f, .32f, .8f});
        addCircle(x + r * .35f, y - r * .15f, r * .16f, {1, 1, 1, .8f}, 8);
    }
    for (int i = 0; i < 4; ++i) {
        const float x = w * (.15f + .21f * i) + std::sin(t * .25f + i) * unit * .025f;
        const float y = h * (.12f + .19f * i);
        const float s = unit * .012f;
        const float flap = std::sin(t * 2 + i) * s * .25f;
        stroke(x - s, y - s * .3f - flap, x, y, unit * .0025f, {.32f, .55f, .68f, .65f});
        stroke(x, y, x + s, y - s * .3f - flap, unit * .0025f, {.32f, .55f, .68f, .65f});
    }
    for (int i = 0; i < 3; ++i) {
        const float x = w * (.2f + i * .3f), y = h * (.23f + i * .25f);
        const float pulse = .65f + .35f * std::sin(t * 1.5f + i * 2);
        for (int j = 0; j < 8; ++j) {
            const float a = j * (2 * kPi / 8);
            stroke(x + std::cos(a) * unit * .012f, y + std::sin(a) * unit * .012f,
                   x + std::cos(a) * unit * .026f * pulse, y + std::sin(a) * unit * .026f * pulse,
                   unit * .003f, festival[(i + j) % 5]);
        }
    }
    for (int i = 0; i < 24; ++i) {
        const float x = w * std::fmod(.07f + i * .137f, .92f) + std::sin(t * .7f + i) * unit * .01f;
        const float y = h * std::fmod(.04f + i * .173f + t * .008f, 1.0f);
        const float s = unit * (.004f + .001f * (i % 3));
        addRect(x, y, x + s * (i % 2 ? 1.7f : 1.0f), y + s * (i % 2 ? 1.0f : 1.7f), festival[i % 5]);
    }
    const float weather = std::fmod(t, 96.0f);
    if (weather >= 24.0f && weather < 48.0f) {
        const float fade = std::min(1.0f, std::min((weather - 24.0f) / 3.0f, (48.0f - weather) / 3.0f));
        for (int i = 0; i < 22; ++i) {
            const float x = w * std::fmod(i * .317f + t * .015f, 1.0f);
            const float y = h * std::fmod(i * .137f + t * .10f, 1.0f);
            stroke(x, y, x - unit * .008f, y + unit * .03f, unit * .0025f,
                   {.57f,.78f,.94f,.55f * fade});
        }
    } else if (weather >= 72.0f) {
        const float fade = std::min(1.0f, std::min((weather - 72.0f) / 3.0f, (96.0f - weather) / 3.0f));
        for (int i = 0; i < 22; ++i) {
            const float x = w * std::fmod(i * .317f, 1.0f) + std::sin(t + i) * unit * .015f;
            const float y = h * std::fmod(i * .137f + t * .025f, 1.0f);
            addCircle(x, y, unit * (.003f + .001f * (i % 3)), {1,1,1,.75f * fade}, 8);
        }
    }
}

void Renderer::drawUiCard(float left, float top, float right, float bottom, Color fill) {
    const float w = right - left, h = bottom - top;
    const float radius = std::min(w * .07f, h * .20f);
    const float inset = std::min(w, h) * .035f;
    addRoundedRect(left, top + h * .045f, right, bottom + h * .045f, radius, {.38f, .50f, .66f, .25f});
    addRoundedRect(left, top, right, bottom, radius, {.98f, .86f, .52f, 1});
    addRoundedRect(left + inset, top + inset, right - inset, bottom - inset * 1.6f,
                   std::max(0.0f, radius - inset), fill);
    addRoundedRect(left + w * .06f, top + h * .08f, right - w * .06f, top + h * .14f,
                   h * .025f, {1, 1, 1, .18f});
}

void Renderer::drawUiHeader(const char *title, float top, float bottom) {
    const float w = static_cast<float>(width_);
    drawUiCard(w * .055f, top, w * .945f, bottom, themeOn_ ? themeColor(0, .65f) : Color{.16f, .46f, .72f, 1});
    const float scale = std::min(std::min(w * .065f, (bottom - top) * .38f),
                                 w * .78f / std::max(1.0f, std::strlen(title) * .82f));
    const float x = (w - std::strlen(title) * scale * .82f) * .5f;
    const float y = (top + bottom - scale) * .5f;
    addText(title, x + scale * .03f, y + scale * .08f, scale, {.10f, .22f, .37f, .65f});
    addText(title, x, y, scale, {1, .95f, .78f, 1});
}

void Renderer::drawMenu(const char *title, const char *subtitle, const char *const *names,
                        const char *const *descriptions, int count, int columns, bool showBest) {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    drawMenuBackground();
    const float headerTop = h * .035f, headerBottom = h * .145f;
    drawUiHeader(title, headerTop, headerBottom);
    const float subtitleScale = fitText(subtitle, w * .85f, std::min(w * .035f, h * .020f));
    addBoldText(subtitle, (w - std::strlen(subtitle) * subtitleScale * .82f) * .5f,
            h * .168f, subtitleScale, {.10f, .25f, .43f, 1});
    static const Color accents[] = {{.18f,.52f,.75f,1}, {.78f,.42f,.12f,1}, {.48f,.32f,.70f,1},
                                    {.16f,.54f,.38f,1}, {.75f,.30f,.44f,1}, {.64f,.45f,.12f,1}};
    for (int i = 0; i < count; ++i) {
        const auto r = menuRect(i, count, columns);
        const float height = r[3] - r[1];
        const float cardWidth = r[2] - r[0];
        const float padding = cardWidth * .08f;
        const Color accent = accents[i % 6];
        const float reveal = std::max(0.0f, std::min(1.0f, (screenAnimationTime_ - i * .035f) * 4.0f));
        drawUiCard(r[0], r[1], r[2], r[3], accent);
        addRoundedRect(r[0] + padding, r[1] + height * .12f,
                       r[0] + padding + cardWidth * .13f, r[1] + height * .15f,
                       height * .015f, {1, .92f, .60f, .7f + .3f * std::sin(mapTime_ * 1.8f + i)});
        const float nameScale = fitText(names[i], cardWidth - 2 * padding,
                                    std::min(w * .046f, height * (showBest ? .19f : .22f)));
        addBoldText(names[i], r[0] + padding, r[1] + height * .25f, nameScale, {1, 1, 1, .65f + .35f * reveal});
        const float descScale = fitText(descriptions[i], cardWidth - 2 * padding,
                                    std::min(w * .032f, height * .16f));
        addBoldText(descriptions[i], r[0] + padding, r[1] + height * .57f, descScale,
                {1, .96f, .88f, .82f + .18f * reveal});
        if (showBest && i < kModeCount - 1) {
            char label[20];
            std::snprintf(label, sizeof(label), "BEST %d", save_.highScores[i]);
            const float bestScale = fitText(label, cardWidth - 2 * padding, std::min(w * .025f, height * .12f));
            addText(label, r[0] + padding, r[1] + height * .77f, bestScale, {1, .85f, .38f, 1});
        }
    }
    const char *hint = "TAP A CARD TO SELECT";
    const float hintScale = fitText(hint, w * .8f, std::min(w * .032f, h * .018f));
    addBoldText(hint, (w - std::strlen(hint) * hintScale * .82f) * .5f, h * .945f,
            hintScale, {.10f, .25f, .43f, 1});
    if (!saveWritable_) addText("SAVE DATA ERROR", w * .08f, h * .97f, hintScale, {1, .3f, .3f, 1});
}

void Renderer::drawListScreen(const char *title) {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    drawMenuBackground();
    drawUiHeader(title, h * .035f, h * .135f);
    const bool board = screen_ == Screen::Leaderboard;
    const int rows = board ? kBoardSize : kAchievementCount;
    const float top = h * .205f, bottom = h * .90f;
    const float gap = h * .007f;
    const float rowHeight = (bottom - top - (rows - 1) * gap) / rows;
    if (board) {
        char daily[32];
        std::snprintf(daily, sizeof(daily), "DAILY BEST %d", save_.dailyBest);
        const float scale = std::min(w * .032f, h * .019f);
        addText(daily, w * .08f, h * .16f, scale, {.10f, .25f, .43f, 1});
    }
    for (int i = 0; i < rows; ++i) {
        const float y = top + i * (rowHeight + gap);
        drawUiCard(w * .055f, y, w * .945f, y + rowHeight,
                   i % 2 ? Color{.23f, .50f, .66f, 1} : Color{.25f, .43f, .68f, 1});
        char text[48];
        if (board) {
            std::snprintf(text, sizeof(text), "%d", i + 1);
            const float scale = std::min(w * .035f, rowHeight * .32f);
            addText(text, w * .09f, y + (rowHeight - scale) * .5f, scale, {1, .86f, .35f, 1});
            if (save_.boardScores[i] > 0) {
                const int mode = std::max(0, std::min(kModeCount - 1, save_.boardModes[i]));
                const float modeScale = std::min(scale, w * .45f / std::max(1.0f, std::strlen(kModeNames[mode]) * .82f));
                addText(kModeNames[mode], w * .20f, y + (rowHeight - modeScale) * .5f, modeScale, {1, 1, 1, 1});
                std::snprintf(text, sizeof(text), "%d", save_.boardScores[i]);
                const float scoreScale = std::min(scale, w * .20f / std::max(1.0f, std::strlen(text) * .82f));
                addText(text, w * .91f - std::strlen(text) * scoreScale * .82f,
                        y + (rowHeight - scoreScale) * .5f, scoreScale, {1, .86f, .35f, 1});
            } else {
                addText("-", w * .20f, y + (rowHeight - scale) * .5f, scale, {1, 1, 1, .5f});
            }
        } else {
            const bool done = (save_.achievements & (1u << i)) != 0;
            addCircle(w * .105f, y + rowHeight * .5f, rowHeight * .16f,
                      done ? Color{.35f, .87f, .56f, 1} : Color{.36f, .46f, .60f, 1}, 12);
            const float nameScale = std::min(w * .033f, rowHeight * .27f);
            const float infoScale = std::min(w * .025f, rowHeight * .20f);
            addText(kAchievementNames[i], w * .17f, y + rowHeight * .16f, nameScale,
                    done ? Color{1, .86f, .35f, 1} : Color{1, 1, 1, 1});
            addText(kAchievementInfo[i], w * .17f, y + rowHeight * .58f, infoScale, {.77f, .88f, 1, 1});
        }
    }
    const char *back = "TAP TO GO BACK";
    const float scale = std::min(w * .032f, h * .018f);
    addText(back, (w - std::strlen(back) * scale * .82f) * .5f, h * .945f, scale, {.10f, .25f, .43f, 1});
}

void Renderer::drawCustomize() {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    drawMenuBackground();
    drawUiHeader("CUSTOMIZE", h * .035f, h * .135f);
    char coins[24];
    std::snprintf(coins, sizeof(coins), "COINS %d", save_.coins);
    const float labelScale = std::min(w * .035f, h * .022f);
    addText(coins, w * .08f, h * .17f, labelScale, {.10f, .25f, .43f, 1});
    addText("BALLOON SKINS", w * .08f, h * .25f, labelScale, {.10f, .25f, .43f, 1});
    addText("CHARACTERS", w * .08f, h * .48f, labelScale, {.10f, .25f, .43f, 1});
    static const Color skinColors[5][2] = {
            {{.96f, .20f, .39f, 1}, {.10f, .65f, .92f, 1}}, {{1, .45f, .70f, 1}, {.85f, .30f, .60f, 1}},
            {{.10f, .55f, .90f, 1}, {.30f, .85f, .90f, 1}}, {{.15f, .70f, .30f, 1}, {.55f, .85f, .30f, 1}},
            {{1, .80f, .15f, 1}, {.90f, .55f, .10f, 1}}};
    static const Color shirts[5] = {{.20f, .39f, .88f, 1}, {.55f, .62f, .72f, 1}, {.20f, .62f, .60f, 1}, {.16f, .16f, .22f, 1}, {.55f, .30f, .75f, 1}};
    for (int row = 0; row < 2; ++row) {
        const uint32_t unlocked = row == 0 ? save_.skinsUnlocked : save_.outfitsUnlocked;
        const int selected = row == 0 ? save_.skin : save_.outfit;
        for (int i = 0; i < 5; ++i) {
            const auto c = customizeCell(row, i);
            const float cx = (c[0] + c[2]) * .5f, cy = (c[1] + c[3]) * .5f, size = c[2] - c[0];
            if (selected == i) addRoundedRect(c[0] - 5, c[1] - 5, c[2] + 5, c[3] + 5, size * .12f, {1, .86f, .25f, 1});
            drawUiCard(c[0], c[1], c[2], c[3], {.25f, .53f, .72f, 1});
            if (row == 0) {
                addCircle(cx - size * .12f, cy, size * .26f, skinColors[i][0]);
                addCircle(cx + size * .18f, cy + size * .05f, size * .22f, skinColors[i][1]);
            } else {
                drawCharacter(cx, cy + size * .36f, size * .0056f, shirts[i], 0, i);
            }
            if (!(unlocked & (1u << i))) {
                addRoundedRect(c[0], c[1], c[2], c[3], size * .12f, {0, 0, 0, .45f});
                char cost[8];
                std::snprintf(cost, sizeof(cost), "%d", kItemCost);
                const float costScale = size * .20f;
                addText(cost, cx - std::strlen(cost) * costScale * .41f, c[3] - costScale * 1.5f, costScale, {1, .86f, .25f, 1});
            }
        }
    }
    const int selectedSkin = std::max(0, std::min(4, static_cast<int>(save_.skin)));
    const int selectedOutfit = std::max(0, std::min(4, static_cast<int>(save_.outfit)));
    const float previewY = h * .665f;
    const float previewScale = std::min(w * .065f, h * .034f);
    const float bob = std::sin(mapTime_ * 2.4f) * previewScale * .06f;
    drawUiCard(w * .12f, h * .63f, w * .88f, h * .705f, {.26f, .52f, .68f, 1});
    addRoundedRect(w * .14f, h * .635f, w * .86f, h * .645f, w * .01f, {.58f, .84f, 1, .6f});
    addCircle(w * .30f, previewY - previewScale * .12f + bob, previewScale * .38f, skinColors[selectedSkin][0], 16);
    addCircle(w * .35f, previewY + previewScale * .02f - bob, previewScale * .30f, skinColors[selectedSkin][1], 16);
    drawCharacter(w * .62f, previewY + previewScale * .85f + bob, previewScale * .0125f, shirts[selectedOutfit], 0, selectedOutfit);
    const char *hint = "TAP LOCKED ITEM TO BUY";
    const float hintScale = std::min(w * .030f, w * .84f / (std::strlen(hint) * .82f));
    addText(hint, (w - std::strlen(hint) * hintScale * .82f) * .5f, h * .72f, hintScale, {.10f, .25f, .43f, 1});
    drawUiCard(w * .25f, h * .82f, w * .75f, h * .91f, {.18f, .55f, .76f, 1});
    const float backScale = std::min(w * .045f, h * .030f);
    addText("BACK", (w - 4 * backScale * .82f) * .5f,
            h * .865f - backScale * .5f, backScale, {1, 1, 1, 1});
}

void Renderer::drawScene() {
    vertices_.clear();
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    const float groundTop = h - kGroundHeight;
    const bool inGame = screen_ == Screen::Playing || screen_ == Screen::Paused || screen_ == Screen::GameOver;
    const int env = !inGame ? 0 : (mode_ == Mode::Night ? 10 : (level_ - 1) % kEnvironments);
    if (inGame && campaignStage_ > 0) drawCampaignEnvironment(w, h, groundTop);
    else if (inGame) drawEnvironment(env, w, h, groundTop);

    if (screen_ == Screen::MainMenu) {
        drawHomeScreen();
        return;
    }
    if (screen_ == Screen::ModeMenu) {
        drawModeMenu();
        return;
    }
    if (screen_ == Screen::Settings) {
        const char *names[] = {save_.soundOn ? "SOUND ON" : "SOUND OFF", "THEME COLOR", "BACK"};
        const char *details[] = {"TAP TO TOGGLE", "PICK ANY COLOR", "RETURN TO HOME"};
        drawMenu("SETTINGS", "MAKE IT YOURS", names, details, 3, 1, false);
        return;
    }
    if (screen_ == Screen::Theme) {
        drawThemeScreen();
        return;
    }
    if (screen_ == Screen::MultiplayerMenu) {
        const char *names[] = {"OFFLINE 2 PLAYER", "BACK"};
        const char *descriptions[] = {"SHARE ONE SCREEN", "RETURN TO MAIN MENU"};
        drawMenu("MULTIPLAYER", "CHOOSE A TYPE", names, descriptions, 2, 1, false);
        return;
    }
    if (screen_ == Screen::OnlineUnavailable) {
        drawMenuBackground();
        drawUiHeader("ONLINE PLAY", h * .035f, h * .135f);
        drawUiCard(w * .08f, h * .32f, w * .92f, h * .66f, {.40f, .35f, .68f, 1});
        const char *soon = "COMING SOON";
        const float scale = std::min(w * .06f, w * .72f / (std::strlen(soon) * .82f));
        addText(soon, (w - std::strlen(soon) * scale * .82f) * .5f, h * .43f, scale, {1, .95f, .8f, 1});
        const char *back = "TAP TO GO BACK";
        const float backScale = std::min(w * .035f, w * .72f / (std::strlen(back) * .82f));
        addText(back, (w - std::strlen(back) * backScale * .82f) * .5f, h * .56f, backScale, {1, 1, 1, 1});
        return;
    }
    if (screen_ == Screen::CampaignMap) { drawCampaignMap(); return; }
    if (screen_ == Screen::CampaignChapter) { drawCampaignChapter(); return; }
    if (screen_ == Screen::Leaderboard) { drawListScreen("LEADERBOARD"); return; }
    if (screen_ == Screen::Achievements) { drawListScreen("ACHIEVEMENTS"); return; }
    if (screen_ == Screen::Customize) { drawCustomize(); return; }
    if (screen_ == Screen::ProgressionMenu) { drawProgressionMenu(); return; }
    if (screen_ == Screen::ComingSoon) {
        drawMenuBackground();
        drawUiCard(w * .08f, h * .23f, w * .92f, h * .76f, {1,.91f,.95f,1});
        const float x = w * .5f, y = h * .42f + std::sin(mapTime_ * 1.8f) * h * .006f;
        addCircle(x, y, w * .25f, {1,.84f,.52f,.35f}, 32);
        addRoundedRect(x - w * .16f, y - w * .04f, x + w * .16f, y + w * .18f,
                       w * .025f, {1,.48f,.65f,1});
        addRoundedRect(x - w * .18f, y - w * .09f, x + w * .18f, y - w * .02f,
                       w * .02f, {1,.66f,.74f,1});
        addRect(x - w * .025f, y - w * .09f, x + w * .025f, y + w * .18f, {1,.83f,.32f,1});
        addCircle(x - w * .05f, y - w * .12f, w * .05f, {1,.83f,.32f,1}, 20);
        addCircle(x + w * .05f, y - w * .12f, w * .05f, {1,.83f,.32f,1}, 20);
        addStar(x - w * .24f, y - w * .12f, w * .025f, {1,.78f,.24f,1});
        addStar(x + w * .24f, y + w * .10f, w * .025f, {.55f,.76f,1,1});
        const char *soon = "COMING SOON";
        const float scale = fitText(soon, w * .68f, std::min(w * .06f, h * .03f));
        addText(soon, (w - std::strlen(soon) * scale * .82f) * .5f,
                h * .60f, scale, {.24f,.38f,.58f,1});
        const char *back = "BACK";
        const float backScale = std::min(w * .035f, h * .018f);
        addText(back, (w - std::strlen(back) * backScale * .82f) * .5f,
                h * .82f, backScale, {.13f,.29f,.43f,1});
        return;
    }
    if (screen_ == Screen::Collection) { drawCollection(); return; }
    if (screen_ == Screen::SkyHub) { drawSkyHub(); return; }

    if (campaignStage_ == kCampaignStageCount && bossHealth_ > 0 && bossPhase_ == 0) {
        addRect(std::max(0.0f, bossTargetX_ - w * .16f), 0,
                std::min(w, bossTargetX_ + w * .16f), std::max(0.0f, groundTop),
                {1, .2f, .1f, .25f + .12f * std::sin(elapsedSeconds_ * 10)});
    }
    for (size_t i = 0; i < balloons_.size(); ++i) drawBalloon(balloons_[i], static_cast<int>(i));
    for (const auto &o : obstacles_) drawObstacle(o);
    if (mode_ == Mode::TwoPlayer) {
        drawKid(kidX_, {.20f, .39f, .88f, 1}, kidHitAnimationSeconds_, 0);
        drawKid(secondKidX_, {.78f, .28f, .76f, 1}, secondKidHitAnimationSeconds_, 0);
    } else {
        static const Color shirts[5] = {{.20f, .39f, .88f, 1}, {.55f, .62f, .72f, 1}, {.20f, .62f, .60f, 1}, {.16f, .16f, .22f, 1}, {.55f, .30f, .75f, 1}};
        const int outfit = std::max(0, std::min(4, static_cast<int>(save_.outfit)));
        drawKid(kidX_, shirts[outfit], kidHitAnimationSeconds_, outfit);
    }
    if (powerTimers_[kPowerUpTypes - 1] > 0) {
        const float fade = powerTimers_[kPowerUpTypes - 1] < 3.0f && static_cast<int>(powerTimers_[kPowerUpTypes - 1] * 6) % 2 ? .4f : 1.0f;
        static const Color cloneShirts[5] = {{.20f, .39f, .88f, 1}, {.55f, .62f, .72f, 1}, {.20f, .62f, .60f, 1}, {.16f, .16f, .22f, 1}, {.55f, .30f, .75f, 1}};
        const int cloneOutfit = mode_ == Mode::TwoPlayer ? 0 : std::max(0, std::min(4, static_cast<int>(save_.outfit)));
        Color cloneShirt = cloneShirts[cloneOutfit];
        cloneShirt.a = fade;
        drawKid(cloneX_, cloneShirt, cloneHitAnimationSeconds_, cloneOutfit);
    }
    if (hazard_.active) {
        addRect(hazard_.x - 30, hazard_.y - 23, hazard_.x + 30, hazard_.y + 23, {.96f, .32f, .20f, 1});
        addText("+2", hazard_.x - 20, hazard_.y - 13, 24, {1, 1, 1, 1});
    }
    if (bonus_.active) {
        addRect(bonus_.x - 30, bonus_.y - 23, bonus_.x + 30, bonus_.y + 23, {.20f, .67f, .34f, 1});
        addText("+3", bonus_.x - 20, bonus_.y - 13, 24, {1, 1, 1, 1});
    }
    if (powerUp_.active) {
        const float pulse = 1.0f + .08f * std::sin(elapsedSeconds_ * 8.0f);
        addCircle(powerUp_.x, powerUp_.y, powerUp_.radius * 1.3f * pulse, {1, 1, 1, .35f});
        addCircle(powerUp_.x, powerUp_.y, powerUp_.radius, {.55f, .25f, .85f, 1});
        const char *label = kPowerLabels[powerUpKind_];
        addText(label, powerUp_.x - std::strlen(label) * 18 * .82f * .5f, powerUp_.y - 9, 18, {1, 1, 1, 1});
    }

    if (mode_ == Mode::Weather) {
        const float skyHeight = std::max(1.0f, groundTop);
        if (weather_ == 1 || weather_ == 5) {
            for (int i = 0; i < 70; ++i) {
                const float y = std::fmod(i * 53.7f + elapsedSeconds_ * 900.0f, skyHeight);
                addRect(std::fmod(i * 131.9f, w), y, std::fmod(i * 131.9f, w) + 3, y + 24, {.5f, .7f, 1, .6f});
            }
        } else if (weather_ == 2) {
            for (int i = 0; i < 45; ++i)
                addCircle(std::fmod(i * 131.9f + elapsedSeconds_ * 20, w),
                          std::fmod(i * 53.7f + elapsedSeconds_ * 90, skyHeight), 4, {1, 1, 1, .85f}, 8);
        } else if (weather_ == 3) {
            for (int i = 0; i < 20; ++i) {
                const float x = std::fmod(i * 97.0f + elapsedSeconds_ * 180, w);
                const float y = std::fmod(i * 71.0f, skyHeight);
                addRect(x, y, x + 45, y + 3, {.9f, 1, 1, .7f});
            }
        } else if (weather_ == 4) {
            for (int i = 0; i < 18; ++i) {
                const float x = std::fmod(i * 121.0f + elapsedSeconds_ * 130, w);
                const float y = std::fmod(i * 89.0f + elapsedSeconds_ * 300, skyHeight);
                addCircle(x, y, 6, {1, .35f, .1f, .9f}, 8);
                addRect(x - 15, y - 15, x, y - 9, {1, .8f, .2f, .8f});
            }
        } else if (weather_ == 6 || weather_ == 7) {
            static const Color bands[] = {{1,.3f,.4f,.35f}, {1,.8f,.2f,.35f},
                                          {.3f,1,.5f,.35f}, {.3f,.7f,1,.35f}, {.8f,.4f,1,.35f}};
            for (int i = 0; i < 5; ++i) {
                const float y = skyHeight * (.08f + .035f * i) + std::sin(elapsedSeconds_ + i) * 8;
                addRect(0, y, w, y + std::max(4.0f, skyHeight * .025f), bands[weather_ == 6 ? i : 4 - i]);
            }
        } else {
            addCircle(w * .85f, std::max(20.0f, skyHeight * .08f), 24, {1, .9f, .2f, .9f});
        }
    }
    if (campaignStage_ == kCampaignStageCount && bossHealth_ > 0) {
        const float r = bossRadius(), x = w * .5f, y = bossY();
        addCircle(x, y, r, bossPhase_ == 1 ? Color{.95f, .35f, .2f, 1} : Color{.35f, .15f, .55f, 1});
        addCircle(x - r * .32f, y - r * .15f, r * .12f, {1, 1, 1, 1});
        addCircle(x + r * .32f, y - r * .15f, r * .12f, {1, 1, 1, 1});
        addRect(x - r * .35f, y + r * .32f, x + r * .35f, y + r * .42f, {1, .85f, .3f, 1});
        addRect(x - r, y - r - 12, x + r, y - r - 4, {.15f, .1f, .2f, .9f});
        addRect(x - r, y - r - 12, x - r + 2 * r * bossHealth_ / 12.0f, y - r - 4, {1, .25f, .2f, 1});
        char phase[32];
        std::snprintf(phase, sizeof(phase), "%s %d", bossPhase_ == 0 ?
                      (bossAttack_ == 0 ? "SLAM WARNING" : "SWEEP WARNING") : "TAP BOSS",
                      static_cast<int>(std::max(0.0f, bossPhaseTime_)) + 1);
        const float textScale = std::max(8.0f, std::min(16.0f, w / 15.0f));
        addText(phase, std::max(0.0f, x - std::strlen(phase) * textScale * .41f), y + r + 5, textScale, {1, 1, 1, 1});
    }
    for (const auto &p : particles_) {
        Color c = p.color;
        c.a *= std::min(1.0f, p.life / p.maxLife + .2f);
        addCircle(p.x, p.y, p.size, c, 8);
    }
    if (lightning_ > 0) addRect(0, 0, w, h, {1, 1, 1, std::min(.7f, lightning_ * 2.5f)});

    char scoreLabel[16], highLabel[16];
    std::snprintf(scoreLabel, sizeof(scoreLabel), "%d", score_);
    std::snprintf(highLabel, sizeof(highLabel), "%d", campaignStage_ > 0 ? save_.campaignBestScores[campaignStage_ - 1] : save_.highScores[static_cast<int>(mode_)]);
    const auto pause = pauseRect();
    const float hudTop = pause[1], hudBottom = pause[3], hudHeight = hudBottom - hudTop;
    drawUiCard(w * .03f, hudTop, w * .48f, hudBottom, {.15f, .45f, .70f, 1});
    drawUiCard(w * .50f, hudTop, w * .82f, hudBottom, {.47f, .34f, .68f, 1});
    const float headingScale = std::min(w * .025f, hudHeight * .17f);
    addText("SCORE", w * .06f, hudTop + hudHeight * .22f, headingScale, {1, .95f, .78f, 1});
    addText("BEST", w * .28f, hudTop + hudHeight * .22f, headingScale, {1, .95f, .78f, 1});
    const float scoreScale = fitText(scoreLabel, w * .18f, std::min(w * .052f, hudHeight * .36f));
    const float bestScale = fitText(highLabel, w * .17f, std::min(w * .048f, hudHeight * .34f));
    addText(scoreLabel, w * .06f, hudTop + hudHeight * .51f, scoreScale, {1, 1, 1, 1});
    addText(highLabel, w * .28f, hudTop + hudHeight * .51f, bestScale, {1, 1, 1, 1});
    char label[32];
    int infoLine = 0;
    auto hudInfo = [&](const char *text, Color color) {
        const float scale = fitText(text, w * .27f, std::min(w * .026f, hudHeight * .14f));
        addText(text, w * .525f, hudTop + hudHeight * (.12f + .17f * infoLine++), scale, color);
    };
    std::snprintf(label, sizeof(label), "LEVEL %d", level_);
    hudInfo(label, {1, 1, 1, 1});
    std::snprintf(label, sizeof(label), "COINS %d", save_.coins);
    hudInfo(label, {1, .90f, .52f, 1});
    if (lives_ > 0) {
        std::snprintf(label, sizeof(label), "LIVES %d", lives_);
        hudInfo(label, {1, .82f, .82f, 1});
    }
    if (combo_ >= 5) {
        std::snprintf(label, sizeof(label), "COMBO %d", combo_);
        hudInfo(label, {1, 1, 1, 1});
    }
    if (mode_ == Mode::Weather) {
        static const char *weatherNames[kWeatherCount] = {"SUNNY", "RAIN", "SNOW", "WIND", "METEOR", "LIGHTNING", "RAINBOW", "AURORA"};
        hudInfo(weatherNames[std::max(0, std::min(kWeatherCount - 1, weather_))], {.85f, .94f, 1, 1});
    }
    if (screen_ == Screen::Playing || screen_ == Screen::Paused) {
        drawUiCard(pause[0], pause[1], pause[2], pause[3], {.75f, .42f, .16f, 1});
        const float cx = (pause[0] + pause[2]) * .5f;
        const float barWidth = (pause[2] - pause[0]) * .10f;
        addRoundedRect(cx - barWidth * 2.0f, hudTop + hudHeight * .32f,
                       cx - barWidth, hudTop + hudHeight * .70f, barWidth * .4f, {1, 1, 1, 1});
        addRoundedRect(cx + barWidth, hudTop + hudHeight * .32f,
                       cx + barWidth * 2.0f, hudTop + hudHeight * .70f, barWidth * .4f, {1, 1, 1, 1});
    }
    float extraY = hudBottom + h * .008f;
    if (campaignStage_ > 0 && (screen_ == Screen::Playing || screen_ == Screen::Paused)) {
        const float goal = static_cast<float>(campaignGoal(campaignStage_));
        const float progress = std::min(1.0f, campaignPopCount_ / goal);
        const float barHeight = std::min(h * .040f, w * .09f);
        drawUiCard(w * .03f, extraY, w * .97f, extraY + barHeight, {.20f, .52f, .67f, 1});
        const int remaining = std::max(0, campaignGoal(campaignStage_) - campaignPopCount_);
        if (campaignStage_ == kCampaignStageCount && bossHealth_ <= 0)
            std::snprintf(label, sizeof(label), "BOSS DOWN LEFT %d", remaining);
        else
            std::snprintf(label, sizeof(label), "STAGE %d LEFT %d", campaignStage_, remaining);
        const float labelScale = fitText(label, w * .54f, std::min(w * .026f, barHeight * .34f));
        addText(label, w * .06f, extraY + (barHeight - labelScale) * .5f, labelScale, {1, 1, 1, 1});
        const float left = w * .64f, right = w * .93f;
        addRoundedRect(left, extraY + barHeight * .34f, right, extraY + barHeight * .66f,
                       barHeight * .16f, {.10f, .29f, .40f, 1});
        if (progress > 0.0f)
            addRoundedRect(left, extraY + barHeight * .34f, left + (right - left) * progress,
                           extraY + barHeight * .66f, barHeight * .16f, {.40f, .90f, .55f, 1});
        extraY += barHeight + h * .008f;
    }
    if (mode_ == Mode::Party) {
        std::snprintf(label, sizeof(label), "TIME %d", std::max(0, 180 - static_cast<int>(elapsedSeconds_)));
        const float barHeight = std::min(h * .035f, w * .08f);
        drawUiCard(w * .34f, extraY, w * .66f, extraY + barHeight, {.75f, .42f, .16f, 1});
        const float scale = fitText(label, w * .26f, barHeight * .40f);
        addText(label, (w - std::strlen(label) * scale * .82f) * .5f,
                extraY + (barHeight - scale) * .5f, scale, {1, 1, 1, 1});
        extraY += barHeight + h * .008f;
    }
    if (frenzyTime_ > 0) {
        std::snprintf(label, sizeof(label), "FRENZY %d SLOW X2 SAFE", static_cast<int>(frenzyTime_) + 1);
        addText(label, 8, h - 35, std::max(7.0f, std::min(18.0f, w / 23.0f)), {1, .95f, .25f, 1});
    }
    if (!saveWritable_) addText("SAVE DATA ERROR", 8, h - 65, 18, {1, .2f, .2f, 1});
    if (legendaryMessageTime_ > 0) {
        const char *result = legendaryWon_ ? "LEGENDARY 100 COINS" : "LEGENDARY NO PRIZE";
        const float scale = std::max(8.0f, std::min(20.0f, w / 18.0f));
        addRect(0, h * .55f - 6, w, h * .55f + scale + 6, {.08f, .08f, .2f, .9f});
        addText(result, std::max(0.0f, (w - std::strlen(result) * scale * .82f) * .5f), h * .55f, scale, {1, .85f, .25f, 1});
    }
    if (mode_ == Mode::TwoPlayer) {
        addRect(w * .5f - 2, extraY, w * .5f + 2, groundTop, {1, 1, 1, .6f});
        const float rowHeight = std::min(h * .035f, w * .08f);
        for (int i = 0; i < 2; ++i) {
            const float left = w * (i == 0 ? .03f : .65f), right = w * (i == 0 ? .35f : .97f);
            drawUiCard(left, extraY, right, extraY + rowHeight,
                       i == 0 ? Color{.18f, .52f, .75f, 1} : Color{.65f, .32f, .57f, 1});
            std::snprintf(label, sizeof(label), "P%d %d", i + 1, i == 0 ? playerOneScore_ : playerTwoScore_);
            const float scale = fitText(label, (right - left) * .8f, rowHeight * .4f);
            addText(label, (left + right - std::strlen(label) * scale * .82f) * .5f,
                    extraY + (rowHeight - scale) * .5f, scale, {1, 1, 1, 1});
        }
        extraY += rowHeight + h * .008f;
    }
    float powerY = extraY;
    const float powerHeight = std::min(h * .033f, w * .075f);
    for (int i = 1; i < kPowerUpTypes; ++i) {
        if (powerTimers_[i] <= 0) continue;
        std::snprintf(label, sizeof(label), "%s %d", kPowerNames[i], static_cast<int>(powerTimers_[i]) + 1);
        drawUiCard(w * .03f, powerY, w * .30f, powerY + powerHeight, {.47f, .34f, .68f, 1});
        const float scale = fitText(label, w * .23f, powerHeight * .38f);
        addText(label, w * .05f, powerY + (powerHeight - scale) * .5f, scale, {1, 1, 1, 1});
        powerY += powerHeight + h * .004f;
    }
    for (const auto &popup : popups_) {
        const float scale = 26.0f;
        const float width = std::strlen(popup.text) * scale * .82f;
        addText(popup.text, popup.x - width * .5f, popup.y, scale, {1, .95f, .3f, std::min(1.0f, popup.life * 2.0f)});
    }
    if (screen_ == Screen::Paused) {
        addRect(0, 0, w, h, {.08f, .16f, .28f, .55f});
        drawUiCard(w * .08f, h * .35f, w * .92f, h * .74f, {.22f, .43f, .62f, 1});
        const char *title = "PAUSED";
        const float titleScale = fitText(title, w * .65f, std::min(w * .075f, h * .045f));
        addText(title, (w - std::strlen(title) * titleScale * .82f) * .5f,
                h * .395f, titleScale, {1, .95f, .78f, 1});
        const char *hint = "YOUR GAME IS PAUSED";
        const float hintScale = fitText(hint, w * .70f, std::min(w * .028f, h * .017f));
        addText(hint, (w - std::strlen(hint) * hintScale * .82f) * .5f,
                h * .47f, hintScale, {1, 1, 1, 1});
        const auto resume = resumeRect();
        drawUiCard(resume[0], resume[1], resume[2], resume[3], {.19f, .52f, .38f, 1});
        const char *text = "RESUME";
        const float scale = fitText(text, w * .48f, std::min(w * .05f, (resume[3] - resume[1]) * .40f));
        addText(text, (w - std::strlen(text) * scale * .82f) * .5f,
                (resume[1] + resume[3] - scale) * .5f, scale, {1, 1, 1, 1});
        const auto menu = pauseMenuRect();
        drawUiCard(menu[0], menu[1], menu[2], menu[3], {.62f, .30f, .38f, 1});
        const char *menuText = "MAIN MENU";
        const float menuScale = fitText(menuText, w * .48f, std::min(w * .05f, (menu[3] - menu[1]) * .40f));
        addText(menuText, (w - std::strlen(menuText) * menuScale * .82f) * .5f,
                (menu[1] + menu[3] - menuScale) * .5f, menuScale, {1, 1, 1, 1});
    }
    if (screen_ == Screen::GameOver) {
        addRect(0, 0, w, h, {.08f, .16f, .28f, .45f});
        drawUiCard(w * .08f, h * .27f, w * .92f, reviveAvailable() ? h * .83f : h * .73f, {.22f, .43f, .62f, 1});
        const bool campaign = campaignStage_ > 0;
        const bool cleared = campaign && campaignResultStars_ > 0;
        const bool chapterEnd = campaign && cleared && campaignStage_ % 5 == 0;
        const char *result = campaign ? (chapterEnd ? (campaignStage_ == kCampaignStageCount ? "GAME COMPLETE" : "CHAPTER COMPLETE")
                                                    : (cleared ? "STAGE CLEAR" : "STAGE FAILED")) :
                                       (mode_ == Mode::Party ? "PARTY OVER" : "GAME OVER");
        const float resultScale = std::min(w * .05f, w * .72f / (std::strlen(result) * .82f));
        addText(result, (w - std::strlen(result) * resultScale * .82f) * .5f,
                h * .30f, resultScale, {1, .92f, .66f, 1});
        if (campaign) {
            for (int k = 0; k < 3; ++k)
                addStar(w * .5f + (k - 1) * 70, h * .345f, 26 + (k < campaignResultStars_ ? 4 * std::sin(mapTime_ * 5 + k) : 0),
                        k < campaignResultStars_ ? Color{1, .88f, .2f, 1} : Color{.28f, .32f, .45f, 1});
        }
        std::snprintf(label, sizeof(label), "SCORE %d", score_);
        addText(label, w * .30f, h * .385f, 24, {1, 1, 1, 1});
        std::snprintf(label, sizeof(label), "COINS +%d", sessionCoins_);
        addText(label, w * .34f, h * .43f, 18, {1, .86f, .25f, 1});
        if (campaign && campaignResultBonus_ > 0) {
            std::snprintf(label, sizeof(label), "WORLD BONUS +%d", campaignResultBonus_);
            addText(label, w * .22f, h * .445f, 18, {.5f, 1, .6f, 1});
        }
        drawUiCard(w * .22f, h * .47f, w * .78f, h * .55f, {.24f, .58f, .35f, 1});
        const bool hasNext = cleared && campaignStage_ < kCampaignStageCount;
        const char *primary = campaign ? (hasNext ? (chapterEnd ? "NEXT CHAPTER" : "NEXT STAGE") : (cleared ? "REPLAY" : "RETRY")) : "TRY AGAIN";
        const float primaryScale = std::min(w * .035f, w * .48f / (std::strlen(primary) * .82f));
        addText(primary, (w - std::strlen(primary) * primaryScale * .82f) * .5f,
                h * .51f - primaryScale * .5f, primaryScale, {1, 1, 1, 1});
        drawUiCard(w * .22f, h * .59f, w * .78f, h * .67f, {.25f, .48f, .72f, 1});
        const char *secondary = campaign ? "CHAPTER" : "MAIN MENU";
        const float secondaryScale = std::min(w * .035f, w * .48f / (std::strlen(secondary) * .82f));
        addText(secondary, (w - std::strlen(secondary) * secondaryScale * .82f) * .5f,
                h * .63f - secondaryScale * .5f, secondaryScale, {1, 1, 1, 1});
        if (reviveAvailable()) {
            const auto ad = adRewardRect();
            drawUiCard(ad[0], ad[1], ad[2], ad[3], {.80f, .52f, .10f, 1});
            const char *adText = "WATCH AD: EXTRA LIFE";
            const float adScale = fitText(adText, (ad[2] - ad[0]) * .9f, std::min(w * .035f, (ad[3] - ad[1]) * .30f));
            addBoldText(adText, (w - std::strlen(adText) * adScale * .82f) * .5f,
                        (ad[1] + ad[3] - adScale) * .5f, adScale, {1, 1, 1, 1});
        }
    }
    if (adTimer_ > 0.0f) {
        addRect(0, 0, w, h, {.04f, .05f, .12f, .94f});
        const char *adTitle = "SAMPLE AD";
        const float titleScale = fitText(adTitle, w * .7f, std::min(w * .08f, h * .05f));
        addBoldText(adTitle, (w - std::strlen(adTitle) * titleScale * .82f) * .5f, h * .38f, titleScale, {1, .86f, .25f, 1});
        std::snprintf(label, sizeof(label), "%d", static_cast<int>(std::ceil(adTimer_)));
        const float countScale = std::min(w * .2f, h * .12f);
        addBoldText(label, (w - std::strlen(label) * countScale * .82f) * .5f, h * .46f, countScale, {1, 1, 1, 1});
        const char *adNote = "EXTRA LIFE AFTER THE AD";
        const float noteScale = fitText(adNote, w * .8f, std::min(w * .035f, h * .02f));
        addBoldText(adNote, (w - std::strlen(adNote) * noteScale * .82f) * .5f, h * .62f, noteScale, {.8f, .9f, 1, 1});
        addRoundedRect(w * .2f, h * .68f, w * .8f, h * .70f, h * .01f, {.2f, .25f, .4f, 1});
        addRoundedRect(w * .2f, h * .68f, w * (.2f + .6f * (1.0f - adTimer_ / 5.0f)), h * .70f, h * .01f, {1, .75f, .2f, 1});
    }
}
