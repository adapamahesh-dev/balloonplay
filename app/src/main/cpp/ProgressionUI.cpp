#include "Renderer.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <limits>

namespace {
std::array<float, 4> progressCell(float w, float h, int index, int rows) {
    const float gap = w * .025f;
    const float left = w * .05f;
    const float cellWidth = (w * .9f - gap) * .5f;
    const float top = h * .19f;
    const float bottom = h * .72f;
    const float verticalGap = h * .012f;
    const float cellHeight = (bottom - top - (rows - 1) * verticalGap) / rows;
    const float x = left + (index % 2) * (cellWidth + gap);
    const float y = top + (index / 2) * (cellHeight + verticalGap);
    return {x, y, x + cellWidth, y + cellHeight};
}

bool inRect(float x, float y, const std::array<float, 4> &r) {
    return x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3];
}

float textScale(const char *text, float width, float maximum) {
    return std::min(maximum, width / std::max(1.0f, std::strlen(text) * .82f));
}

const char *rarityName(progression::Rarity rarity) {
    static const char *names[] = {"COMMON", "RARE", "EPIC", "LEGENDARY", "MYTHIC"};
    return names[static_cast<int>(rarity)];
}

const char *resultMessage(progression::Result result) {
    switch (result) {
        case progression::Result::InsufficientCoins: return "NOT ENOUGH COINS";
        case progression::Result::MaxLevel: return "MAX LEVEL";
        case progression::Result::AlreadyClaimed: return "ALREADY CLAIMED TODAY";
        case progression::Result::InvalidTime: return "CHECK DEVICE CLOCK";
        case progression::Result::CoinOverflow: return "COIN WALLET FULL";
        default: return "ACTION FAILED";
    }
}
}

void Renderer::drawProgressionMenu() {
    const char *names[] = {"BALLOON COLLECTION", "SKY ISLAND", "FUTURE SKIES", "BACK"};
    const char *details[] = {"COLLECT AND MASTER", "BUILD AND EARN", "COMING SOON", "MAIN MENU"};
    drawMenu("SKY KINGDOM", "CHOOSE AN ACTIVITY", names, details, 4, 1, false);
}

void Renderer::drawCollection() {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    drawMenuBackground();
    drawUiHeader("BALLOON COLLECTION", h * .025f, h * .10f);
    char text[96];
    std::snprintf(text, sizeof(text), "COINS %d   PAGE %d OF 20", save_.coins, collectionPage_ + 1);
    addText(text, w * .08f, h * .122f, textScale(text, w * .84f, w * .034f), {.10f, .25f, .43f, 1});
    addText("BONUS COINS PER 10000 GAME COINS", w * .08f, h * .155f,
            textScale("BONUS COINS PER 10000 GAME COINS", w * .84f, w * .027f), {.10f, .25f, .43f, 1});
    for (int i = 0; i < 8; ++i) {
        const int id = collectionPage_ * 8 + i;
        progression::Balloon item{};
        if (!progression::getBalloon(id, item)) continue;
        const auto r = progressCell(w, h, i, 4);
        const float cardH = r[3] - r[1];
        const float cardWidth = r[2] - r[0], padding = cardWidth * .06f;
        const bool unlocked = progression_.unlocked[id] != 0;
        const bool selected = progression_.selectedBalloon == id;
        static const Color rarityColors[] = {{.24f,.57f,.69f,1}, {.20f,.39f,.78f,1},
                                              {.55f,.29f,.74f,1}, {.75f,.45f,.08f,1}, {.76f,.24f,.48f,1}};
        const Color accent = rarityColors[static_cast<int>(item.rarity)];
        const Color ink{.08f, .22f, .36f, 1};
        const Color gold{.93f, .67f, .18f, 1};
        drawUiCard(r[0], r[1], r[2], r[3], selected ? Color{1, .95f, .75f, 1}
                                                     : Color{.90f, .96f, 1, 1});
        addRoundedRect(r[0] + padding * .5f, r[1] + cardH * .07f,
                       r[2] - padding * .5f, r[1] + cardH * .12f, cardH * .025f, accent);
        addText(item.name, r[0] + padding, r[1] + cardH * .15f,
                textScale(item.name, cardWidth - 2 * padding, std::min(w * .036f, cardH * .17f)), ink);

        const float cx = r[0] + cardWidth * .19f;
        const float cy = r[1] + cardH * .59f;
        const float radius = std::min(cardH * .19f, cardWidth * .13f);
        const float bob = std::sin(mapTime_ * 2.0f + i) * cardH * .025f;
        addCircle(cx, cy, radius * 1.42f, {accent.r, accent.g, accent.b, .15f}, 20);
        addRect(cx - radius * .035f, cy + bob + radius * .75f,
                cx + radius * .035f, cy + bob + radius * 1.55f, {.30f, .46f, .57f, 1});
        addCircle(cx, cy + bob, radius,
                  {item.primary.r / 255.0f, item.primary.g / 255.0f, item.primary.b / 255.0f, 1}, 20);
        addCircle(cx - radius * .3f, cy + bob - radius * .3f, radius * .22f, {1, 1, 1, .8f}, 10);
        addCircle(cx + radius * .28f, cy + bob + radius * .23f, radius * .18f,
                  {item.secondary.r / 255.0f, item.secondary.g / 255.0f, item.secondary.b / 255.0f, .9f}, 10);
        addRoundedRect(cx - radius * 1.2f, r[1] + cardH * .88f,
                       cx + radius * 1.2f, r[1] + cardH * .94f, cardH * .03f, gold);

        const float tx = r[0] + cardWidth * .37f;
        const float available = r[2] - padding - tx;
        const float lineSize = std::min(w * .029f, cardH * .14f);
        addText(rarityName(item.rarity), tx, r[1] + cardH * .36f,
                textScale(rarityName(item.rarity), available, lineSize), accent);
        if (id == 0) std::snprintf(text, sizeof(text), "NO BONUS");
        else std::snprintf(text, sizeof(text), "BONUS %u", item.coinBonusBasisPoints);
        addText(text, tx, r[1] + cardH * .53f, textScale(text, available, lineSize), ink);
        if (unlocked) {
            std::snprintf(text, sizeof(text), selected ? "LV %d EQUIPPED" : "LV %d OWNED",
                          progression::masteryLevel(progression_.masteryXp[id]));
        } else {
            std::snprintf(text, sizeof(text), "UNLOCK %u", item.unlockCost);
        }
        addText(text, tx, r[1] + cardH * .70f, textScale(text, available, lineSize), ink);
        if (unlocked) {
            const auto xp = progression_.masteryXp[id];
            const auto level = progression::masteryLevel(xp);
            const float fraction = level == progression::kMaxMasteryLevel ? 1.0f :
                    static_cast<float>(xp - progression::xpForLevel(level)) /
                    (progression::xpForLevel(level + 1) - progression::xpForLevel(level));
            const float barY = r[1] + cardH * .90f;
            addRoundedRect(tx, barY, r[2] - padding, barY + cardH * .045f,
                           cardH * .022f, {.69f, .80f, .86f, 1});
            if (fraction > 0) addRoundedRect(tx, barY, tx + available * fraction, barY + cardH * .045f,
                                             cardH * .022f, selected ? gold : accent);
        }
    }
    drawUiCard(w * .05f, h * .74f, w * .31f, h * .80f, {.18f, .52f, .75f, 1});
    drawUiCard(w * .69f, h * .74f, w * .95f, h * .80f, {.18f, .52f, .75f, 1});
    drawUiCard(w * .32f, h * .88f, w * .68f, h * .96f, {.47f, .34f, .68f, 1});
    addText("PREV", w * .10f, h * .755f, std::min(w * .040f, h * .025f), {1, 1, 1, 1});
    addText("NEXT", w * .73f, h * .755f, std::min(w * .040f, h * .025f), {1, 1, 1, 1});
    if (!saveWritable_) {
        addText("SAVE DATA ERROR", w * .08f, h * .82f, std::min(18.0f, w * .025f), {1, .2f, .2f, 1});
    } else if (!progressionMessage_.empty()) {
        addText(progressionMessage_.c_str(), w * .08f, h * .82f, textScale(progressionMessage_.c_str(), w * .84f, w * .028f), {.10f, .25f, .43f, 1});
    } else {
        const auto id = progression_.selectedBalloon;
        const auto level = progression::masteryLevel(progression_.masteryXp[id]);
        std::snprintf(text, sizeof(text), "EQUIPPED MASTERY %d  XP %u", level, progression_.masteryXp[id]);
        addText(text, w * .08f, h * .815f, textScale(text, w * .84f, w * .028f), {.10f, .25f, .43f, 1});
        if (level < progression::kMaxMasteryLevel)
            std::snprintf(text, sizeof(text), "NEXT LEVEL AT %u XP", progression::xpForLevel(level + 1));
        else std::snprintf(text, sizeof(text), "MAX MASTERY");
        addText(text, w * .08f, h * .845f, textScale(text, w * .84f, w * .025f), {.10f, .25f, .43f, 1});
    }
    addText("BACK", w * .40f, h * .91f, std::min(w * .04f, h * .025f), {1, 1, 1, 1});
}

void Renderer::drawSkyHub() {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    drawMenuBackground();
    drawUiHeader("SKY ISLAND", h * .025f, h * .10f);
    char text[96];
    std::snprintf(text, sizeof(text), "COINS %d   INCOME %u PER HOUR",
                  save_.coins, progression::incomePerHour(progression_));
    addText(text, w * .08f, h * .125f, textScale(text, w * .84f, w * .031f), {.10f, .25f, .43f, 1});
    for (int i = 0; i < 6; ++i) {
        progression::Building building{};
        if (!progression::getBuilding(i, building)) continue;
        const auto r = progressCell(w, h, i, 3);
        const float cardH = r[3] - r[1];
        const float cardWidth = r[2] - r[0], padding = cardWidth * .06f;
        const unsigned level = progression_.buildingLevel[i];
        static const Color buildingColors[] = {{.19f,.50f,.67f,1}, {.67f,.43f,.16f,1},
                                                {.48f,.33f,.68f,1}, {.68f,.32f,.46f,1},
                                                {.23f,.51f,.41f,1}, {.26f,.42f,.68f,1}};
        const Color accent = buildingColors[i];
        const Color ink{.08f, .22f, .36f, 1};
        drawUiCard(r[0], r[1], r[2], r[3], {.90f, .96f, 1, 1});
        addRoundedRect(r[0] + padding * .5f, r[1] + cardH * .07f,
                       r[2] - padding * .5f, r[1] + cardH * .11f, cardH * .02f, accent);
        const float nameSize = textScale(building.name, cardWidth - 2 * padding, std::min(w * .037f, cardH * .12f));
        addText(building.name, r[0] + padding, r[1] + cardH * .15f, nameSize, ink);

        const float cx = r[0] + cardWidth * .20f;
        const float base = r[1] + cardH * .82f;
        const float half = cardWidth * .13f;
        const float towerH = cardH * (.23f + .012f * level);
        const float bob = std::sin(mapTime_ * 1.5f + i) * cardH * .012f;
        addCircle(cx, base - towerH * .4f, half * 1.55f, {accent.r, accent.g, accent.b, .14f}, 20);
        addTriangle(cx - half * 1.3f, base + bob, cx + half * 1.3f, base + bob,
                    cx, base + cardH * .10f + bob, {.67f, .49f, .30f, 1});
        addRoundedRect(cx - half * 1.35f, base - cardH * .035f + bob,
                       cx + half * 1.35f, base + cardH * .025f + bob, cardH * .025f, {1, 1, 1, 1});
        addRect(cx - half, base - towerH + bob, cx + half, base + bob,
                {accent.r, accent.g, accent.b, level ? 1.0f : .45f});
        addTriangle(cx - half * 1.15f, base - towerH + bob, cx, base - towerH - cardH * .09f + bob,
                    cx + half * 1.15f, base - towerH + bob, {.91f, .67f, .23f, 1});
        for (unsigned window = 0; window < std::min(level, 4u); ++window) {
            const float wx = cx + (window % 2 == 0 ? -.48f : .18f) * half;
            const float wy = base - towerH * (.30f + .35f * (window / 2)) + bob;
            addRect(wx, wy, wx + half * .3f, wy + cardH * .045f, {1, .91f, .57f, 1});
        }

        const float tx = r[0] + cardWidth * .40f;
        const float available = r[2] - padding - tx;
        const float lineSize = std::min(w * .032f, cardH * .12f);
        std::snprintf(text, sizeof(text), "LEVEL %u", level);
        addText(text, tx, r[1] + cardH * .37f, textScale(text, available, lineSize), ink);
        std::snprintf(text, sizeof(text), "%u PER HOUR", building.coinsPerHourPerLevel * level);
        addText(text, tx, r[1] + cardH * .53f, textScale(text, available, lineSize), ink);
        if (level == progression::kMaxBuildingLevel) {
            std::snprintf(text, sizeof(text), "MAX LEVEL");
        } else {
            std::snprintf(text, sizeof(text), "%s %u", level ? "UPGRADE" : "BUILD",
                          building.baseCost * (level + 1u));
        }
        addText(text, tx, r[1] + cardH * .69f, textScale(text, available, lineSize), accent);
    }
    drawUiCard(w * .05f, h * .74f, w * .39f, h * .80f, {.72f, .42f, .13f, 1});
    drawUiCard(w * .57f, h * .74f, w * .95f, h * .80f, {.20f, .52f, .38f, 1});
    drawUiCard(w * .32f, h * .88f, w * .68f, h * .96f, {.47f, .34f, .68f, 1});
    addText("DAILY", w * .08f, h * .755f, std::min(w * .04f, h * .025f), {1, 1, 1, 1});
    addText("COLLECT", w * .62f, h * .755f, std::min(w * .04f, h * .025f), {1, 1, 1, 1});
    std::snprintf(text, sizeof(text), "DAILY %llu COINS REQUIRES COIN VAULT",
                  static_cast<unsigned long long>(progression::kDailyReward));
    addText(text, w * .08f, h * .815f, textScale(text, w * .84f, w * .028f), {.10f, .25f, .43f, 1});
    const char *message = saveWritable_ ? progressionMessage_.c_str() : "SAVE DATA ERROR";
    addText(message, w * .08f, h * .845f, textScale(message, w * .84f, w * .028f), {.10f, .25f, .43f, 1});
    addText("BACK", w * .40f, h * .91f, std::min(w * .04f, h * .025f), {1, 1, 1, 1});
}

void Renderer::handleProgressionTap(float x, float y) {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    if (screen_ == Screen::ProgressionMenu) {
        for (int i = 0; i < 4; ++i) {
            if (!inRect(x, y, menuRect(i, 4, 1))) continue;
            progressionMessage_.clear();
            if (i == 2) comingSoonReturn_ = Screen::ProgressionMenu;
            screen_ = i == 0 ? Screen::Collection : i == 1 ? Screen::SkyHub :
                      i == 2 ? Screen::ComingSoon : Screen::MainMenu;
            return;
        }
        return;
    }
    if (y >= h * .88f) {
        progressionMessage_.clear();
        screen_ = Screen::ProgressionMenu;
        return;
    }
    if (!saveWritable_) {
        audio_.play(Audio::Zap);
        return;
    }
    const bool collection = screen_ == Screen::Collection;
    if (y >= h * .74f && y < h * .81f) {
        if (collection) {
            collectionPage_ = std::max(0, std::min(19, collectionPage_ + (x < w * .5f ? -1 : 1)));
            progressionMessage_.clear();
            return;
        }
        if (x < w * .5f && progression_.buildingLevel[1] == 0) {
            progressionMessage_ = "BUILD COIN VAULT FOR DAILY";
            return;
        }
        progression::State oldState = progression_;
        std::uint64_t wallet = static_cast<std::uint64_t>(std::max(0, save_.coins)), earned = 0;
        const auto now = static_cast<std::int64_t>(std::time(nullptr));
        const auto result = x < w * .5f ? progression::claimDaily(progression_, now, wallet, earned)
                                      : progression::claimIncome(progression_, now, wallet, earned);
        if (result != progression::Result::Ok || wallet > static_cast<std::uint64_t>(std::numeric_limits<int32_t>::max())) {
            progression_ = oldState;
            progressionMessage_ = result == progression::Result::Ok ? "COIN WALLET FULL" : resultMessage(result);
            audio_.play(Audio::Zap);
            return;
        }
        save_.coins = static_cast<int32_t>(wallet);
        char text[48];
        std::snprintf(text, sizeof(text), "COLLECTED %llu COINS", static_cast<unsigned long long>(earned));
        progressionMessage_ = text;
        audio_.play(Audio::Coin);
        writeSave();
        return;
    }
    const int count = collection ? 8 : 6;
    for (int i = 0; i < count; ++i) {
        if (!inRect(x, y, progressCell(w, h, i, collection ? 4 : 3))) continue;
        progression::State oldState = progression_;
        std::uint64_t wallet = static_cast<std::uint64_t>(std::max(0, save_.coins));
        progression::Result result;
        if (collection) {
            const int id = collectionPage_ * 8 + i;
            result = progression_.unlocked[id] ? progression::Result::Ok
                                               : progression::unlockBalloon(progression_, id, wallet);
            if (result == progression::Result::Ok) result = progression::selectBalloon(progression_, id);
        } else {
            result = progression::upgradeBuilding(progression_, i, static_cast<std::int64_t>(std::time(nullptr)), wallet);
        }
        if (result != progression::Result::Ok || wallet > static_cast<std::uint64_t>(std::numeric_limits<int32_t>::max())) {
            progression_ = oldState;
            progressionMessage_ = result == progression::Result::Ok ? "COIN WALLET FULL" : resultMessage(result);
            audio_.play(Audio::Zap);
            return;
        }
        save_.coins = static_cast<int32_t>(wallet);
        if (collection) {
            progression::Balloon selected{};
            if (progression_.selectedBalloon != 0 &&
                progression::getBalloon(progression_.selectedBalloon, selected)) {
                char text[64];
                std::snprintf(text, sizeof(text), "BONUS %u PER 10000 COINS", selected.coinBonusBasisPoints);
                progressionMessage_ = text;
            } else {
                progressionMessage_ = "DEFAULT SKIN EQUIPPED";
            }
        } else {
            progressionMessage_ = "BUILDING UPGRADED";
        }
        audio_.play(Audio::PowerUp);
        writeSave();
        return;
    }
}
