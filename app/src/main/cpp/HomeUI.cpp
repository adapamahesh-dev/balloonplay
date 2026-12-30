#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {
constexpr float kContentTop = .105f;
constexpr float kContentBottom = .90f;
constexpr float kContentEnd = 1.55f;
constexpr float kModeTop = .80f;
constexpr float kModeBottom = .95f;
constexpr float kCollectionTop = 1.16f;
constexpr float kCollectionBottom = 1.31f;

float fitText(const char *text, float width, float maximum) {
    return std::min(maximum, width / std::max(1.0f, std::strlen(text) * .82f));
}
}

float Renderer::homeContentHeight() const {
    return height_ * kContentEnd;
}

std::array<float, 4> Renderer::homeRect(int index) const {
    if (index != 0) return {0, 0, 0, 0};
    return {width_ * .075f, height_ * .385f - homeScroll_,
            width_ * .925f, height_ * .455f - homeScroll_};
}

void Renderer::handleHomeTap(float x, float y) {
    if (homeTapTime_ > 0.0f || width_ <= 0 || height_ <= 0) return;
    comingSoonReturn_ = Screen::MainMenu;
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const float nx = x / w, ny = y / h;
    if (ny >= .91f) {
        const int tab = std::min(4, std::max(0, static_cast<int>(nx * 5)));
        if (tab == 0) homeScroll_ = 0;
        if (tab == 1) screen_ = Screen::ModeMenu;
        if (tab == 2) { collectionPage_ = 0; progressionMessage_.clear(); screen_ = Screen::Collection; }
        if (tab >= 3) screen_ = Screen::ComingSoon;
    } else if (ny < kContentTop) {
        if (nx >= .91f) screen_ = Screen::Settings;
        else if (nx >= .81f) activateHomeAction(4);
        else if (nx >= .55f) screen_ = Screen::ComingSoon;
        else if (nx < .17f) screen_ = Screen::Customize;
        else if (nx < .25f) { collectionPage_ = progression_.selectedBalloon / 8; screen_ = Screen::Collection; }
        else return;
    } else if (ny < kContentBottom) {
        const float cy = (y + homeScroll_) / h;
        if (cy >= .115f && cy <= .36f) {
            collectionPage_ = progression_.selectedBalloon / 8;
            progressionMessage_.clear();
            screen_ = Screen::Collection;
        } else if (cy >= .385f && cy <= .455f && nx >= .075f && nx <= .925f) {
            homeTapIndex_ = 0;
            homeTapTime_ = .8f;
        } else if (cy >= .475f && cy <= .575f) {
            const int item = std::min(4, std::max(0, static_cast<int>(nx * 5)));
            if (item == 0) openCampaignMap();
            if (item == 1) screen_ = Screen::ModeMenu;
            if (item == 2) { collectionPage_ = 0; progressionMessage_.clear(); screen_ = Screen::Collection; }
            if (item == 3) { progressionMessage_.clear(); screen_ = Screen::SkyHub; }
            if (item == 4) screen_ = Screen::ComingSoon;
        } else if (cy >= .60f && cy <= .745f) {
            openCampaignMap();
        } else if (cy >= kModeTop && cy <= kModeBottom) {
            if (nx < .055f) return;
            const int slot = static_cast<int>((nx - .055f) / .64f);
            if (nx - .055f - slot * .64f > .61f) return;
            static const Mode modes[] = {Mode::Classic, Mode::Speed, Mode::Chaos,
                                         Mode::Weather, Mode::Night, Mode::Party};
            const int choice = homeModeIndex_ + slot;
            if (choice >= 6) return;
            startMode(modes[choice]);
        } else if (cy >= 1.0f && cy <= 1.11f) {
            screen_ = Screen::ComingSoon;
        } else if (cy >= kCollectionTop && cy <= kCollectionBottom) {
            const int slot = nx >= .055f ? std::min(3, static_cast<int>((nx - .055f) / .25f)) : 0;
            collectionPage_ = std::min(19, (homeCollectionIndex_ + slot) / 8);
            progressionMessage_.clear();
            screen_ = Screen::Collection;
        } else if (cy >= 1.37f && cy <= 1.49f) {
            const int item = std::min(4, std::max(0, static_cast<int>(nx * 5)));
            if (item == 0) screen_ = Screen::Customize;
            if (item == 1) activateHomeAction(4);
            if (item == 2) screen_ = Screen::Achievements;
            if (item == 3) screen_ = Screen::MultiplayerMenu;
            if (item == 4) screen_ = Screen::Leaderboard;
        } else {
            return;
        }
    } else {
        return;
    }
    audio_.play(Audio::Bounce);
}

void Renderer::drawHomeScreen() {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    if (w <= 0 || h <= 0) return;
    homeScroll_ = std::max(0.0f, std::min(homeScroll_, homeContentHeight() - h * kContentBottom));
    const float t = mapTime_, scroll = homeScroll_;
    const Color ink{.13f, .29f, .43f, 1};
    const Color white{1, 1, 1, 1};
    const Color gold{1, .78f, .22f, 1};
    const Color pink{1, .43f, .62f, 1};
    const Color blue{.20f, .67f, .91f, 1};
    const auto Y = [&](float y) { return h * y - scroll; };
    const auto visible = [&](float top, float bottom) {
        return Y(bottom) > h * kContentTop && Y(top) < h * kContentBottom;
    };
    auto label = [&](const char *text, float x, float y, float width, float size, Color color) {
        addBoldText(text, x, y, fitText(text, width, size), color);
    };
    auto centered = [&](const char *text, float x, float y, float width, float size, Color color) {
        const float s = fitText(text, width, size);
        addBoldText(text, x - std::strlen(text) * s * .41f, y, s, color);
    };
    auto panel = [&](float l, float top, float r, float bottom, Color edge, Color fill) {
        const float radius = std::min((r - l) * .11f, (bottom - top) * .23f);
        addRoundedRect(l, top + h * .006f, r, bottom + h * .006f, radius, {.30f, .52f, .68f, .24f});
        addRoundedRect(l, top, r, bottom, radius, edge);
        const float pad = std::min(w * .008f, h * .0035f);
        addRoundedRect(l + pad, top + pad, r - pad, bottom - pad * 1.6f, radius - pad, fill);
        addRoundedRect(l + (r - l) * .08f, top + h * .006f, r - (r - l) * .08f,
                       top + h * .011f, h * .003f, {1, 1, 1, .22f});
    };
    auto balloon = [&](float x, float y, float r, const progression::Balloon &item, int mastery) {
        const Color base{item.primary.r / 255.0f, item.primary.g / 255.0f, item.primary.b / 255.0f, 1};
        const Color accent{item.secondary.r / 255.0f, item.secondary.g / 255.0f,
                           item.secondary.b / 255.0f, 1};
        if (item.rarity >= progression::Rarity::Epic || mastery >= 20)
            addCircle(x, y, r * 1.48f, {1, .72f, .43f, .18f}, 32);
        addRect(x - r * .025f, y + r * .90f, x + r * .025f, y + r * 1.62f, {.65f, .74f, .78f, .9f});
        addCircle(x, y + r * .08f, r, {base.r * .72f, base.g * .72f, base.b * .75f, 1}, 48);
        addCircle(x, y, r, base, 48);
        addCircle(x - r * .20f, y - r * .25f, r * .72f, {1, 1, 1, .10f}, 32);
        addCircle(x - r * .37f, y - r * .40f, r * .22f, {1, 1, 1, .58f}, 20);
        addCircle(x - r * .16f, y - r * .56f, r * .08f, {1, 1, 1, .60f}, 12);
        if (item.pattern == progression::Pattern::Stars)
            addStar(x + r * .22f, y + r * .12f, r * .32f, accent);
        else if (item.pattern == progression::Pattern::Dots)
            for (int i = -1; i <= 1; ++i) addCircle(x + i * r * .34f, y + r * .20f, r * .10f, accent, 12);
        else if (item.pattern == progression::Pattern::Stripes)
            addRoundedRect(x - r * .65f, y + r * .10f, x + r * .65f, y + r * .24f, r * .07f, accent);
        if (item.rarity >= progression::Rarity::Rare || mastery >= 10)
            for (int i = 0; i < 3; ++i)
                addStar(x + std::cos(t * 1.6f + i * 2.1f) * r * 1.18f,
                        y + std::sin(t * 1.6f + i * 2.1f) * r * 1.12f,
                        r * .10f, {1, .92f, .56f, .88f});
    };
    auto icon = [&](int type, float x, float y, float r, Color color) {
        if (type == 0) {
            addStar(x, y, r * .65f, gold);
        } else if (type == 1) {
            addTriangle(x - r * .28f, y - r * .5f, x - r * .28f, y + r * .5f, x + r * .50f, y, white);
        } else if (type == 2) {
            addCircle(x, y - r * .13f, r * .46f, white, 20);
            addRect(x - r * .035f, y + r * .30f, x + r * .035f, y + r * .72f, white);
        } else if (type == 3) {
            addRoundedRect(x - r * .47f, y - r * .04f, x + r * .47f, y + r * .48f, r * .09f, white);
            addTriangle(x - r * .55f, y, x, y - r * .56f, x + r * .55f, y, gold);
        } else if (type == 4) {
            addRoundedRect(x - r * .46f, y - r * .20f, x + r * .46f, y + r * .48f, r * .08f, white);
            addRect(x - r * .07f, y - r * .28f, x + r * .07f, y + r * .48f, color);
            addRect(x - r * .50f, y - r * .25f, x + r * .50f, y - r * .10f, gold);
        } else {
            addStar(x, y, r * .58f, white);
        }
    };

    drawMenuBackground();
    flush();
    vertices_.clear();
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, static_cast<GLint>(h * (1.0f - kContentBottom)), width_,
              static_cast<GLsizei>(h * (kContentBottom - kContentTop)));

    progression::Balloon selected{};
    progression::getBalloon(progression_.selectedBalloon, selected);
    const int mastery = progression::masteryLevel(progression_.masteryXp[progression_.selectedBalloon]);
    int collected = 0;
    for (int i = 0; i < static_cast<int>(progression::kBalloonCount); ++i)
        collected += progression_.unlocked[i] != 0;
    const Color rarity[] = {{.47f,.81f,.94f,1}, {.32f,.71f,1,1}, {.77f,.58f,.96f,1},
                            {1,.75f,.30f,1}, {1,.52f,.70f,1}};
    if (visible(.115f, .36f)) {
        const Color edge = rarity[static_cast<int>(selected.rarity)];
        panel(w * .055f, Y(.115f), w * .945f, Y(.36f), edge, {.70f, .84f, .96f, 1});
        addCircle(w * .50f, Y(.213f), w * .31f, {1, 1, 1, .25f}, 48);
        addCircle(w * .50f, Y(.213f), w * .24f, {1, .93f, .62f, .30f}, 48);
        for (int i = 0; i < 7; ++i) {
            const float a = i * 2.0f * kPi / 7.0f + t * .2f;
            addStar(w * .50f + std::cos(a) * w * .23f, Y(.212f) + std::sin(a) * h * .075f,
                    w * .009f, i % 2 ? pink : gold);
        }
        balloon(w * .50f + std::sin(t * 1.2f) * w * .015f,
                Y(.205f) + std::sin(t * 1.8f) * h * .006f,
                std::min(w * .155f, h * .071f), selected, mastery);
        addCircle(w * .14f, Y(.142f), w * .034f, edge, 24);
        addStar(w * .14f, Y(.142f), w * .021f, white);
        char text[32];
        std::snprintf(text, sizeof(text), "%d / 160", collected);
        addRoundedRect(w * .67f, Y(.126f), w * .89f, Y(.155f), h * .014f, {1,1,1,.85f});
        centered(text, w * .78f, Y(.134f), w * .19f, std::min(w * .026f, h * .014f), ink);
        const auto xp = progression_.masteryXp[progression_.selectedBalloon];
        const float fraction = mastery >= progression::kMaxMasteryLevel ? 1.0f :
                static_cast<float>(xp - progression::xpForLevel(mastery)) /
                (progression::xpForLevel(mastery + 1) - progression::xpForLevel(mastery));
        addRoundedRect(w * .25f, Y(.318f), w * .75f, Y(.331f), h * .006f, {.78f, .88f, .92f, 1});
        if (fraction > 0) addRoundedRect(w * .25f, Y(.318f), w * (.25f + .50f * fraction), Y(.331f),
                                         h * .006f, gold);
        addCircle(w * .21f, Y(.324f), w * .027f, gold, 20);
        std::snprintf(text, sizeof(text), "%d", mastery);
        centered(text, w * .21f, Y(.318f), w * .046f, std::min(w * .021f, h * .011f), ink);
    }
    if (visible(.385f, .455f)) {
        const auto r = homeRect(0);
        const float pulse = .5f + .5f * std::sin(t * 3.0f);
        addRoundedRect(r[0] - w * .012f, r[1] - h * .004f, r[2] + w * .012f, r[3] + h * .007f,
                       h * .032f, {1, .83f, .32f, .25f + pulse * .18f});
        panel(r[0], r[1], r[2], r[3], {1, .91f, .57f, 1}, {1, .68f, .16f, 1});
        centered("START", w * .48f, r[1] + h * .022f + std::sin(t * 3) * h * .001f,
                 w * .54f, std::min(w * .065f, h * .034f), {.46f, .28f, .10f, 1});
        addCircle(w * .84f, (r[1] + r[3]) * .5f, w * .038f, {1, .91f, .66f, .9f}, 24);
        icon(1, w * .84f, (r[1] + r[3]) * .5f, w * .032f, gold);
    }
    if (visible(.475f, .575f)) {
        const char *names[] = {"Campaign", "Modes", "Collection", "Kingdom", "Events"};
        const Color colors[] = {{1,.63f,.28f,1}, {.53f,.73f,1,1}, {1,.49f,.65f,1},
                                {.41f,.80f,.73f,1}, {.76f,.61f,.96f,1}};
        for (int i = 0; i < 5; ++i) {
            const float x = w * (.1f + .2f * i), cy = Y(.510f);
            addCircle(x, cy + h * .004f, w * .065f, {.37f,.58f,.69f,.22f}, 28);
            addCircle(x, cy, w * .067f, {1,1,1,.95f}, 28);
            addCircle(x, cy, w * .057f, colors[i], 28);
            addCircle(x - w * .018f, cy - w * .020f, w * .014f, {1,1,1,.25f}, 12);
            icon(i, x, cy, w * .055f, colors[i]);
            const float labelSize = fitText(names[i], w * .19f, std::min(w * .026f, h * .014f));
            const float labelHalf = std::strlen(names[i]) * labelSize * .41f + w * .012f;
            addRoundedRect(x - labelHalf, Y(.552f) - h * .004f, x + labelHalf, Y(.552f) + labelSize + h * .004f,
                           h * .010f, {.80f, .90f, .98f, .95f});
            centered(names[i], x, Y(.552f), w * .19f, std::min(w * .026f, h * .014f), ink);
        }
    }
    if (visible(.60f, .745f)) {
        panel(w * .055f, Y(.60f), w * .945f, Y(.745f), {1,.87f,.62f,1}, {1,.96f,.86f,1});
        addCircle(w * .18f, Y(.67f), w * .09f, {1,.79f,.43f,.28f}, 32);
        addTriangle(w * .09f, Y(.69f), w * .27f, Y(.69f), w * .18f, Y(.73f), {.65f,.79f,.74f,1});
        addRoundedRect(w * .09f, Y(.684f), w * .27f, Y(.694f), h * .005f, {.63f,.88f,.72f,1});
        addCircle(w * .18f, Y(.66f), w * .035f, pink, 24);
        addRect(w * .18f, Y(.676f), w * .183f, Y(.686f), white);
        label(campaignWorldName(campaignHighestUnlocked_), w * .31f, Y(.625f), w * .58f,
              std::min(w * .033f, h * .018f), ink);
        char text[32];
        std::snprintf(text, sizeof(text), "%d / 100", campaignHighestUnlocked_);
        label(text, w * .31f, Y(.665f), w * .31f, std::min(w * .045f, h * .025f), ink);
        int stars = 0;
        for (int i = 0; i < kCampaignStageCount; ++i) stars += save_.campaignStars[i];
        addStar(w * .68f, Y(.685f), w * .025f, gold);
        std::snprintf(text, sizeof(text), "%d", stars);
        label(text, w * .72f, Y(.676f), w * .10f, std::min(w * .026f, h * .014f), ink);
        addRect(w * .86f, Y(.65f), w * .865f, Y(.70f), {.65f,.68f,.70f,1});
        addTriangle(w * .865f, Y(.65f), w * .90f, Y(.66f), w * .865f, Y(.67f),
                    campaignHighestUnlocked_ >= 100 ? pink : Color{.78f,.84f,.87f,1});
    }
    if (visible(kModeTop, kModeBottom)) {
        const char *names[] = {"Classic", "Speed", "Chaos", "Weather", "Night", "Party"};
        const int modes[] = {0, 1, 7, 8, 9, 10};
        const Color colors[] = {{1,.80f,.30f,1}, {1,.58f,.40f,1}, {.72f,.55f,1,1},
                                {.35f,.78f,1,1}, {.50f,.58f,1,1}, {1,.55f,.78f,1}};
        for (int slot = 0; slot < 2; ++slot) {
            const int i = homeModeIndex_ + slot;
            if (i >= 6) break;
            const float l = w * (.055f + slot * .64f), r = l + w * .61f;
            panel(l, Y(kModeTop), r, Y(kModeBottom), white, colors[i]);
            const float cx = r - w * .105f, cy = Y(.86f);
            addCircle(cx, cy, w * .065f, {1,1,1,.6f}, 24);
            if (i == 1 || i == 2) {
                addTriangle(cx + w * .004f, cy - w * .04f, cx - w * .03f, cy + w * .01f,
                            cx + w * .005f, cy + w * .005f, gold);
                addTriangle(cx + w * .005f, cy, cx + w * .027f, cy, cx - w * .015f, cy + w * .045f, gold);
            } else if (i == 3) {
                addCircle(cx, cy, w * .026f, white, 20);
                addCircle(cx - w * .024f, cy + w * .008f, w * .019f, white, 20);
                addCircle(cx + w * .024f, cy + w * .008f, w * .019f, white, 20);
            } else if (i == 4) {
                addCircle(cx - w * .006f, cy, w * .034f, gold, 24);
                addCircle(cx + w * .013f, cy - w * .012f, w * .027f, {1,1,1,.75f}, 24);
            } else addStar(cx, cy, w * .04f, i == 5 ? pink : gold);
            label(names[i], l + w * .035f, Y(.82f), w * .38f, std::min(w * .042f, h * .023f), ink);
            char text[24];
            std::snprintf(text, sizeof(text), "%d", save_.highScores[modes[i]]);
            addStar(l + w * .05f, Y(.883f), w * .021f, white);
            label(text, l + w * .085f, Y(.874f), w * .19f, std::min(w * .028f, h * .015f), ink);
            addCircle(l + w * .34f, Y(.895f), w * .034f, blue, 20);
            icon(1, l + w * .34f, Y(.895f), w * .027f, blue);
        }
    }
    if (visible(1.0f, 1.11f)) {
        const float glow = .5f + .5f * std::sin(t * 1.7f);
        panel(w * .055f, Y(1.0f), w * .945f, Y(1.11f), {1,.91f,.65f,1}, {1,.82f,.91f,1});
        for (int i = 0; i < 5; ++i)
            addCircle(w * (.25f + i * .12f), Y(1.055f), w * (.035f + i * .006f),
                      i % 2 ? Color{.63f,.83f,1,.55f} : Color{1,.75f,.37f,.45f}, 24);
        addStar(w * .75f, Y(1.055f), w * (.045f + .005f * glow), {1,.83f,.30f,1});
        centered("SOON", w * .29f, Y(1.045f), w * .26f, std::min(w * .04f, h * .022f), ink);
    }
    if (visible(kCollectionTop, kCollectionBottom)) {
        for (int slot = 0; slot < 4; ++slot) {
            const int id = homeCollectionIndex_ + slot;
            if (id >= static_cast<int>(progression::kBalloonCount)) break;
            progression::Balloon item{};
            if (!progression::getBalloon(id, item)) continue;
            const float l = w * (.055f + slot * .25f), r = l + w * .225f;
            panel(l, Y(kCollectionTop), r, Y(kCollectionBottom),
                  rarity[static_cast<int>(item.rarity)], {.86f,.93f,.99f,1});
            balloon((l + r) * .5f, Y(1.22f) + std::sin(t * 1.7f + slot) * h * .004f,
                    std::min(w * .060f, h * .028f), item,
                    progression::masteryLevel(progression_.masteryXp[id]));
            if (!progression_.unlocked[id]) {
                addCircle((l + r) * .5f, Y(1.275f), w * .021f, {.72f,.81f,.87f,.95f}, 16);
                addRoundedRect((l + r) * .5f - w * .014f, Y(1.275f), (l + r) * .5f + w * .014f,
                               Y(1.288f), w * .004f, white);
            }
        }
    }
    if (visible(1.37f, 1.49f)) {
        const char *names[] = {"Style", "Daily", "Awards", "Friends", "Scores"};
        const Color colors[] = {{1,.55f,.70f,1}, {1,.76f,.35f,1}, {.78f,.65f,.98f,1},
                                {.51f,.76f,.98f,1}, {.52f,.84f,.70f,1}};
        for (int i = 0; i < 5; ++i) {
            const float x = w * (.1f + i * .2f);
            addCircle(x, Y(1.41f), w * .055f, {1,1,1,.9f}, 24);
            addCircle(x, Y(1.41f), w * .047f, colors[i], 24);
            icon(i == 1 ? 4 : 5, x, Y(1.41f), w * .045f, colors[i]);
            centered(names[i], x, Y(1.455f), w * .18f, std::min(w * .025f, h * .0135f), ink);
        }
    }
    flush();
    vertices_.clear();
    glDisable(GL_SCISSOR_TEST);

    panel(w * .025f, h * .013f, w * .975f, h * .097f, {.55f,.75f,.92f,1}, {.72f,.86f,.97f,1});
    addCircle(w * .085f, h * .053f, w * .042f, {.53f,.82f,.96f,1}, 24);
    addCircle(w * .085f, h * .047f, w * .016f, {1,.87f,.71f,1}, 16);
    addRoundedRect(w * .064f, h * .061f, w * .106f, h * .073f, w * .012f, white);
    addCircle(w * .126f, h * .071f, w * .020f, gold, 20);
    addStar(w * .126f, h * .071f, w * .012f, white);
    char text[24];
    addRoundedRect(w * .185f, h * .030f, w * .53f, h * .077f, h * .022f, {1,1,1,1});
    addCircle(w * .225f, h * .053f, w * .026f, gold, 24);
    addStar(w * .225f, h * .053f, w * .015f, {1,.93f,.57f,1});
    std::snprintf(text, sizeof(text), "%d", save_.coins);
    label(text, w * .27f, h * .043f, w * .23f, std::min(w * .034f, h * .019f), ink);
    addRoundedRect(w * .55f, h * .030f, w * .78f, h * .077f, h * .022f, {1,1,1,1});
    addStar(w * .59f, h * .053f, w * .024f, {.75f,.65f,1,1});
    centered("SOON", w * .68f, h * .044f, w * .14f, std::min(w * .026f, h * .014f), ink);
    addCircle(w * .845f, h * .053f, w * .032f, {.75f,.88f,1,1}, 24);
    addCircle(w * .845f, h * .050f, w * .015f, white, 16);
    addRoundedRect(w * .829f, h * .051f, w * .861f, h * .062f, w * .008f, white);
    const std::int64_t now = static_cast<std::int64_t>(std::time(nullptr));
    if (saveWritable_ && progression_.buildingLevel[1] > 0 && now >= 0 &&
        progression_.lastDailyDay < now / 86400)
        addCircle(w * .87f, h * .035f, w * .012f, pink, 12);
    addCircle(w * .93f, h * .053f, w * .034f, {.98f,.86f,.52f,1}, 24);
    const float gx = w * .93f, gy = h * .053f, gr = w * .024f;
    for (int i = 0; i < 8; ++i) {
        const float a = i * kPi / 4.0f;
        addCircle(gx + std::cos(a) * gr, gy + std::sin(a) * gr, w * .008f, ink, 10);
    }
    addCircle(gx, gy, gr, ink, 24);
    addCircle(gx, gy, w * .011f, {.98f,.86f,.52f,1}, 16);

    panel(w * .025f, h * .905f, w * .975f, h * .99f, {.55f,.75f,.92f,1}, {.72f,.86f,.97f,1});
    const char *nav[] = {"Home", "Play", "Collection", "Events", "Shop"};
    const Color navColors[] = {{.34f,.70f,.97f,1}, {1,.70f,.27f,1}, {1,.49f,.64f,1},
                               {.74f,.62f,.96f,1}, {.52f,.83f,.72f,1}};
    for (int i = 0; i < 5; ++i) {
        const float x = w * (.1f + i * .2f);
        addCircle(x, h * .936f, w * .041f, navColors[i], 24);
        if (i == 0) {
            addTriangle(x - w * .019f, h * .933f, x, h * .922f, x + w * .019f, h * .933f, white);
            addRoundedRect(x - w * .014f, h * .933f, x + w * .014f, h * .947f, w * .004f, white);
        } else {
            icon(i == 3 ? 4 : i == 4 ? 3 : i, x, h * .936f, w * .039f, navColors[i]);
        }
        if (i >= 3) {
            addRoundedRect(x + w * .015f, h * .913f, x + w * .070f, h * .924f,
                           h * .005f, {1,.88f,.54f,1});
            centered("SOON", x + w * .042f, h * .915f, w * .05f,
                     std::min(w * .014f, h * .008f), ink);
        }
        centered(nav[i], x, h * .960f, w * .19f, std::min(w * .026f, h * .014f), ink);
    }
    if (!saveWritable_)
        centered("SAVE DATA ERROR", w * .5f, h * .100f, w * .80f, std::min(w * .026f, h * .014f), pink);
    if (homeTapIndex_ == 0 && homeTapTime_ > 0) {
        const float p = 1.0f - homeTapTime_ / .8f;
        const Color bits[] = {{1,.50f,.63f,.9f}, {1,.81f,.25f,.9f}, {.40f,.80f,1,.9f}, {.71f,.64f,1,.9f}};
        for (int i = 0; i < 28; ++i) {
            const float a = i * 2.0f * kPi / 28.0f;
            const float distance = p * w * (.2f + .5f * (i % 3) / 2.0f);
            addStar(w * .5f + std::cos(a) * distance, h * .42f - scroll + std::sin(a) * distance,
                    w * .009f, bits[i % 4]);
        }
        for (int i = 0; i < 5; ++i) {
            const float radius = h * .50f * p * p;
            addCircle(w * (i * .27f - .04f), -radius * .15f, radius, {1,1,1,.90f}, 24);
            addCircle(w * (i * .27f + .08f), h + radius * .15f, radius, {1,1,1,.90f}, 24);
        }
    }
}
