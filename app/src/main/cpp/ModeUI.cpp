#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
float fitText(const char *text, float width, float maxSize) {
    // Leave room for proportional atlas glyphs as well as the fallback font.
    return std::min(maxSize, width / std::max(1.0f, std::strlen(text) * 1.0f));
}
}

void Renderer::drawModeMenu() {
    static const char *names[] = {"CLASSIC", "SPEED", "BOMB", "ICE", "COIN RUSH", "CHALLENGE",
                                  "SURVIVAL", "CHAOS", "WEATHER", "NIGHT", "PARTY", "BACK"};
    static const Color fills[] = {{1,.87f,.88f,1}, {1,.91f,.69f,1}, {1,.82f,.75f,1},
                                  {.78f,.94f,1,1}, {1,.94f,.66f,1}, {.91f,.84f,1,1},
                                  {.80f,.96f,.83f,1}, {1,.83f,.94f,1}, {.78f,.95f,.97f,1},
                                  {.87f,.85f,1,1}, {1,.88f,.76f,1}, {.80f,.94f,1,1}};
    static const Color accents[] = {{1,.34f,.48f,1}, {1,.62f,.16f,1}, {1,.42f,.29f,1},
                                    {.25f,.72f,.91f,1}, {1,.70f,.16f,1}, {.67f,.42f,.91f,1},
                                    {.30f,.75f,.49f,1}, {.94f,.38f,.76f,1}, {.25f,.74f,.79f,1},
                                    {.60f,.48f,.89f,1}, {1,.53f,.34f,1}, {.30f,.67f,.90f,1}};
    const Color white{1,1,1,1}, cream{1,.98f,.85f,1}, yellow{1,.80f,.22f,1};
    const Color pink{1,.36f,.56f,1}, blue{.23f,.65f,.85f,1}, purple{.55f,.39f,.79f,1};
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;

    drawMenuBackground();
    const float headerRadius = std::min(w * .06f, h * .025f);
    addRoundedRect(w * .055f, h * .035f, w * .945f, h * .175f, headerRadius, white);
    addRoundedRect(w * .064f, h * .040f, w * .936f, h * .170f, headerRadius * .8f,
                   {1,.79f,.38f,1});
    addRoundedRect(w * .075f, h * .047f, w * .925f, h * .163f, headerRadius * .7f,
                   {1,.92f,.65f,1});
    auto centered = [&](const char *text, float y, float width, float maxSize, Color color) {
        const float size = fitText(text, width, maxSize);
        addText(text, (w - std::strlen(text) * size * .82f) * .5f, y, size, color);
    };
    centered("BALLOON FESTIVAL", h * .064f, w * .72f, std::min(w * .052f, h * .026f), pink);
    centered("MODE MANIA", h * .105f, w * .66f, std::min(w * .066f, h * .033f), purple);
    for (int i = 0; i < 4; ++i) {
        const float x = w * (i < 2 ? .11f : .89f);
        const float y = h * (.073f + (i % 2) * .055f);
        addStar(x, y, std::min(w * .018f, h * .01f) * (1.0f + .12f * std::sin(mapTime_ * 1.4f + i)),
                i % 2 ? pink : blue);
    }

    auto drawIcon = [&](int i, float px, float py, float s) {
        auto balloon = [&](float bx, float by, float size, Color color) {
            addRect(bx - size * .035f, by + size * .64f, bx + size * .035f, by + size * 1.02f, white);
            addTriangle(bx, by + size * .52f, bx - size * .15f, by + size * .75f,
                        bx + size * .15f, by + size * .75f, color);
            addCircle(bx, by, size * .58f, color, 20);
            addCircle(bx - size * .19f, by - size * .21f, size * .12f, {1,1,1,.8f}, 10);
        };
        auto bolt = [&](float bx, float by, float size, Color color) {
            addTriangle(bx + size * .10f, by - size * .70f, bx - size * .42f, by + size * .08f,
                        bx + size * .02f, by + size * .02f, color);
            addTriangle(bx + size * .02f, by + size * .02f, bx + size * .40f, by - size * .08f,
                        bx - size * .17f, by + size * .72f, color);
        };
        switch (i) {
            case 0: // A classic festival balloon.
                balloon(px, py - s * .10f, s * .95f, pink);
                break;
            case 1: // Speed streaks and a lightning bolt.
                addRect(px - s * .70f, py - s * .38f, px - s * .22f, py - s * .28f, white);
                addRect(px - s * .76f, py + s * .20f, px - s * .30f, py + s * .30f, white);
                bolt(px + s * .12f, py, s * .84f, yellow);
                break;
            case 2: // A colorful bomb with a sparkling fuse.
                addCircle(px, py + s * .13f, s * .48f, pink, 20);
                addRect(px - s * .10f, py - s * .48f, px + s * .10f, py - s * .28f, purple);
                addStar(px + s * .14f, py - s * .57f, s * .18f, yellow);
                addCircle(px - s * .17f, py - s * .04f, s * .10f, white, 10);
                break;
            case 3: // Ice crystal.
                for (int ray = 0; ray < 3; ++ray) {
                    const float a = ray * kPi / 3.0f;
                    const float dx = std::cos(a) * s * .64f, dy = std::sin(a) * s * .64f;
                    const float nx = -std::sin(a) * s * .07f, ny = std::cos(a) * s * .07f;
                    addTriangle(px - dx + nx, py - dy + ny, px + dx + nx, py + dy + ny,
                                px + dx - nx, py + dy - ny, blue);
                    addTriangle(px - dx + nx, py - dy + ny, px + dx - nx, py + dy - ny,
                                px - dx - nx, py - dy - ny, blue);
                }
                addCircle(px, py, s * .17f, white, 12);
                break;
            case 4: // Star-stamped coin.
                addCircle(px, py, s * .62f, {1,.66f,.12f,1}, 24);
                addCircle(px, py, s * .49f, yellow, 24);
                addStar(px, py, s * .36f, cream);
                break;
            case 5: // Challenge trophy.
                addRoundedRect(px - s * .43f, py - s * .52f, px + s * .43f, py + s * .23f,
                               s * .18f, yellow);
                addRect(px - s * .08f, py + s * .20f, px + s * .08f, py + s * .51f, yellow);
                addRoundedRect(px - s * .32f, py + s * .48f, px + s * .32f, py + s * .61f,
                               s * .05f, yellow);
                addStar(px, py - s * .16f, s * .24f, white);
                break;
            case 6: // Heart for survival lives.
                addCircle(px - s * .25f, py - s * .16f, s * .31f, pink, 16);
                addCircle(px + s * .25f, py - s * .16f, s * .31f, pink, 16);
                addTriangle(px - s * .55f, py - s * .08f, px + s * .55f, py - s * .08f,
                            px, py + s * .62f, pink);
                addCircle(px - s * .29f, py - s * .25f, s * .08f, white, 8);
                break;
            case 7: // A swirl of mischievous balloons.
                balloon(px - s * .27f, py - s * .23f, s * .50f, blue);
                balloon(px + s * .28f, py - s * .10f, s * .53f, yellow);
                addStar(px, py + s * .50f, s * .17f, pink);
                break;
            case 8: // Sunshine, cloud, and raindrops.
                addCircle(px + s * .34f, py - s * .35f, s * .26f, yellow, 16);
                addCircle(px - s * .31f, py, s * .24f, white, 16);
                addCircle(px, py - s * .13f, s * .34f, white, 16);
                addCircle(px + s * .30f, py, s * .24f, white, 16);
                addRect(px - s * .31f, py, px + s * .30f, py + s * .16f, white);
                for (int drop = -1; drop <= 1; ++drop)
                    addCircle(px + drop * s * .28f, py + s * .41f, s * .09f, blue, 8);
                break;
            case 9: // A moon and twinkling star, on a lavender sky.
                addCircle(px - s * .12f, py, s * .55f, yellow, 20);
                addCircle(px + s * .12f, py - s * .18f, s * .46f, fills[i], 20);
                addStar(px + s * .45f, py - s * .38f, s * .18f, white);
                break;
            case 10: // Party hat with confetti.
                addTriangle(px - s * .48f, py + s * .48f, px + s * .45f, py + s * .48f,
                            px + s * .05f, py - s * .55f, pink);
                addRect(px - s * .29f, py + s * .15f, px + s * .30f, py + s * .23f, yellow);
                addCircle(px + s * .05f, py - s * .57f, s * .13f, yellow, 10);
                addStar(px - s * .52f, py - s * .38f, s * .14f, blue);
                addStar(px + s * .55f, py - s * .18f, s * .13f, yellow);
                break;
        }
    };
    for (int i = 0; i < kModeCount - 1; ++i) {
        const auto r = modeCardRect(i);
        const float cw = r[2] - r[0], ch = r[3] - r[1];
        const float radius = std::min(cw * .12f, ch * .22f);
        const float inset = std::min(cw, ch) * .04f;
        addRoundedRect(r[0], r[1], r[2], r[3], radius, accents[i]);
        addRoundedRect(r[0] + inset, r[1] + inset, r[2] - inset, r[3] - inset,
                       std::max(0.0f, radius - inset), white);
        addRoundedRect(r[0] + inset * 2, r[1] + inset * 2, r[2] - inset * 2, r[3] - inset * 2,
                       std::max(0.0f, radius - inset * 2), fills[i]);

        const float cx = (r[0] + r[2]) * .5f;
        const float s = std::min(cw * .20f, ch * .26f);
        const float py = r[1] + ch * .33f + std::sin(mapTime_ * 1.4f + i * .7f) * ch * .012f;
        addCircle(cx, py, s * 1.04f, white, 24);
        addCircle(cx, py, s * .94f, accents[i], 24);
        addCircle(cx, py, s * .81f, fills[i], 24);
        drawIcon(i, cx, py, s);

        const float textWidth = cw * .84f;
        const float nameSize = fitText(names[i], textWidth, std::min(cw * .115f, ch * .16f));
        addBoldText(names[i], cx - std::strlen(names[i]) * nameSize * .41f, r[1] + ch * .60f,
                nameSize, purple);
        char best[32];
        std::snprintf(best, sizeof(best), "BEST %d", save_.highScores[i]);
        const float bestSize = fitText(best, textWidth, std::min(cw * .09f, ch * .13f));
        addBoldText(best, cx - std::strlen(best) * bestSize * .41f, r[1] + ch * .82f,
                bestSize, purple);
    }
    centered("BACK", h * .91f, w * .30f, std::min(w * .045f, h * .022f), purple);
}

std::array<float, 4> Renderer::modeCardRect(int index) const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const int rows = (kModeCount - 1 + 1) / 2;
    const float top = h * .20f, bottom = h * .88f, gap = h * .012f;
    const float cardH = (bottom - top - gap * (rows - 1)) / rows;
    const float cardW = w * .43f, sideGap = w * .04f;
    const int row = index / 2;
    const bool lastAlone = index == kModeCount - 2 && (kModeCount - 1) % 2 == 1;
    const float x = lastAlone ? (w - cardW) * .5f : w * .5f + (index % 2 ? sideGap * .5f : -sideGap * .5f - cardW);
    const float y = top + row * (cardH + gap);
    return {x, y, x + cardW, y + cardH};
}