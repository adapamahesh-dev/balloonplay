#include "Progression.h"

#include <limits>

namespace progression {
namespace {
constexpr std::uint32_t kSaveMagic = 0x50424c42u;

// IDs are category * 20 + position. Keep the order stable across releases.
const char* const kNames[8][20] = {
    {"RED BALLOON", "SUNNY YELLOW", "BLUE BOUNCE", "EMERALD FLOAT",
     "VIOLET VOYAGER", "CORAL CRUISER", "SILVER SKIPPER", "GOLDEN BALLOON",
     "MINT MIRTH", "PEACH PUFF", "ROSE RIPPLE", "COBALT CLOUD",
     "AMBER ARC", "IVORY DRIFT", "SCARLET SHINE", "INDIGO ORBIT",
     "LEMON LIFT", "TURQUOISE TWIRL", "COPPER COMET", "PEARL PARADE"},
    {"PANDA PAL", "TIGER STRIPE", "DOLPHIN DRIFT", "BUNNY BOUNCE",
     "FOX FLUTTER", "PENGUIN POP", "KOALA CLOUD", "LION LIFT",
     "OWL ORBIT", "CUDDLY BEAR", "BUTTERFLY BREEZE", "FROG HOP",
     "KITTEN KITE", "PUPPY PARADE", "WHALE SONG", "ELEPHANT FLOAT",
     "GIRAFFE GLOW", "LADYBUG LUCK", "SEAHORSE SAIL", "PEACOCK PLUME"},
    {"UNICORN GLEAM", "PIXIE POWDER", "WIZARD WONDER", "CRYSTAL CASTLE",
     "FAIRY LANTERN", "ENCHANTED APPLE", "GNOME GARDEN", "MAGIC MIRROR",
     "POTION PLUM", "WISHING WILLOW", "MOONSTONE DREAM", "SPELLBOUND STAR",
     "MUSHROOM MEADOW", "SORCERER SPARK", "STARDUST WAND", "ELVEN LIGHT",
     "DREAMLAND KEY", "RAINBOW RUNE", "MYSTIC CLOAK", "CHAMPION CROWN"},
    {"LUNAR LANTERN", "MARS MAROON", "SATURN RING", "NEBULA NECTAR",
     "COMET TAIL", "STARLIGHT SPHERE", "COSMIC CONFETTI", "METEOR MARBLE",
     "GALAXY GLIMMER", "ORBIT ORANGE", "SOLAR FLARE", "VENUS VELVET",
     "ASTEROID AMBER", "ECLIPSE ECHO", "ROCKET ROSE", "NOVA NIGHT",
     "PLANET PEARL", "ASTRAL AZURE", "MILKY WAY MIST", "SUPERNOVA SPARK"},
    {"EMBER SPARK", "OCEAN WAVE", "EARTHEN STONE", "BREEZE DANCER",
     "LIGHTNING FLASH", "FROST FLAKE", "MOLTEN MAGMA", "RIVER RIPPLE",
     "FOREST MOSS", "CLOUD WHISPER", "THUNDER STORM", "GLACIER GLOW",
     "SUNFLAME", "TIDAL CURRENT", "MOUNTAIN CRAG", "WHIRLWIND",
     "RAIN DROP", "SANDSTORM", "AURORA ICE", "VOLCANIC CORE"},
    {"CARNIVAL CONFETTI", "LANTERN GLOW", "FIREWORK FLASH", "PARADE POLKA",
     "JUBILEE JEWEL", "RIBBON RHAPSODY", "FIESTA FLAME", "MASQUERADE MOON",
     "PARTY POP", "FESTIVAL FAN", "SAMBA SPARK", "CELEBRATION STAR",
     "SPARKLER SPIRAL", "HARVEST HOLIDAY", "BUNTING BREEZE", "MERRY MELODY",
     "GOLDEN GALA", "MIDNIGHT MASQUERADE", "PRISMATIC PARADE", "GRAND FINALE"},
    {"ROBOT BUDDY", "BRASS GEAR", "STEAM ENGINE", "CLOCKWORK CLOUD",
     "TIN TINKER", "COPPER COG", "PISTON POP", "RIVET ROCKET",
     "WINDUP WHEEL", "CHROME CRUISER", "TURBINE TWIRL", "NEON CIRCUIT",
     "JETPACK JOLT", "SPRING SPINNER", "IRON ORBIT", "GEARBOX GLOW",
     "MECHANICAL MOTH", "AUTOMATON ACE", "STEEL SPARK", "SKY MACHINE"},
    {"DRAGON EMBER", "PHOENIX FEATHER", "ATLANTIS TREASURE", "GRIFFIN GOLD",
     "PEGASUS PEARL", "KRAKEN CROWN", "MERMAID MIST", "HYDRA HAZE",
     "SPHINX SAND", "FROST DRAGON", "THUNDERBIRD WING", "KIRIN CLOUD",
     "CYCLOPS COMET", "BASILISK GAZE", "LEVIATHAN TIDE", "FAIRY QUEEN",
     "MINOTAUR MAZE", "FIREBIRD FLAME", "MOON RABBIT", "WORLD SERPENT"}
};

const Color kColors[20] = {
    {230, 64, 77}, {255, 202, 62}, {62, 138, 225}, {51, 176, 112},
    {153, 94, 210}, {246, 128, 105}, {174, 193, 205}, {235, 176, 45},
    {103, 210, 170}, {255, 174, 140}, {232, 118, 154}, {45, 99, 188},
    {224, 142, 49}, {239, 230, 204}, {192, 49, 66}, {87, 79, 162},
    {238, 224, 89}, {48, 188, 189}, {182, 111, 73}, {218, 210, 228}
};

const Building kBuildings[kBuildingCount] = {
    {0, "BALLOON FACTORY", 500, 20},
    {1, "COIN VAULT", 900, 35},
    {2, "TROPHY HALL", 1500, 55},
    {3, "COMPANION HOUSE", 2400, 85},
    {4, "MAGIC TOWER", 3800, 130},
    {5, "AIRSHIP DOCK", 6000, 200}
};

const std::uint32_t kCosts[5] = {100, 250, 600, 1500, 4000};
const std::uint16_t kBonuses[5] = {50, 100, 200, 350, 600};

bool canAdd(std::uint64_t coins, std::uint64_t amount) {
    return amount <= std::numeric_limits<std::uint64_t>::max() - coins;
}

// Caller validates state and time. Calculate without mutating so operations
// remain atomic on a full wallet or an unaffordable upgrade.
std::uint64_t pendingIncome(const State& state, std::int64_t now,
                            std::uint32_t& remainder) {
    remainder = state.incomeRemainder;
    if (state.incomeTimestamp == -1) return 0;
    std::int64_t elapsed = now - state.incomeTimestamp;
    if (elapsed > kOfflineCapSeconds) elapsed = kOfflineCapSeconds;
    const std::uint64_t coinSeconds =
            static_cast<std::uint64_t>(incomePerHour(state)) *
            static_cast<std::uint64_t>(elapsed) + remainder;
    remainder = static_cast<std::uint32_t>(coinSeconds % 3600);
    return coinSeconds / 3600;
}

} // namespace

LoadResult readState(std::FILE* file, State& state) {
    std::uint32_t magic = 0;
    const std::size_t count = std::fread(&magic, 1, sizeof(magic), file);
    if (count == 0 && std::feof(file)) return LoadResult::Missing;
    State loaded;
    const bool ok = count == sizeof(magic) && magic == kSaveMagic &&
                    std::fread(&loaded.version, sizeof(loaded.version), 1, file) == 1 &&
                    std::fread(&loaded.selectedBalloon, sizeof(loaded.selectedBalloon), 1, file) == 1 &&
                    std::fread(loaded.unlocked, sizeof(loaded.unlocked), 1, file) == 1 &&
                    std::fread(loaded.masteryXp, sizeof(loaded.masteryXp), 1, file) == 1 &&
                    std::fread(loaded.buildingLevel, sizeof(loaded.buildingLevel), 1, file) == 1 &&
                    std::fread(&loaded.incomeTimestamp, sizeof(loaded.incomeTimestamp), 1, file) == 1 &&
                    std::fread(&loaded.lastDailyDay, sizeof(loaded.lastDailyDay), 1, file) == 1 &&
                    std::fread(&loaded.incomeRemainder, sizeof(loaded.incomeRemainder), 1, file) == 1 &&
                    std::fread(&loaded.coinBonusRemainder, sizeof(loaded.coinBonusRemainder), 1, file) == 1 &&
                    validate(loaded);
    if (!ok) return LoadResult::Invalid;
    state = loaded;
    return LoadResult::Ok;
}

bool writeState(std::FILE* file, const State& state) {
    return validate(state) &&
           std::fwrite(&kSaveMagic, sizeof(kSaveMagic), 1, file) == 1 &&
           std::fwrite(&state.version, sizeof(state.version), 1, file) == 1 &&
           std::fwrite(&state.selectedBalloon, sizeof(state.selectedBalloon), 1, file) == 1 &&
           std::fwrite(state.unlocked, sizeof(state.unlocked), 1, file) == 1 &&
           std::fwrite(state.masteryXp, sizeof(state.masteryXp), 1, file) == 1 &&
           std::fwrite(state.buildingLevel, sizeof(state.buildingLevel), 1, file) == 1 &&
           std::fwrite(&state.incomeTimestamp, sizeof(state.incomeTimestamp), 1, file) == 1 &&
           std::fwrite(&state.lastDailyDay, sizeof(state.lastDailyDay), 1, file) == 1 &&
           std::fwrite(&state.incomeRemainder, sizeof(state.incomeRemainder), 1, file) == 1 &&
           std::fwrite(&state.coinBonusRemainder, sizeof(state.coinBonusRemainder), 1, file) == 1;
}

bool getBalloon(std::size_t id, Balloon& out) {
    if (id >= kBalloonCount) return false;
    const std::size_t category = id / 20;
    const std::size_t position = id % 20;
    const std::size_t rarity = position % 5;
    out = Balloon{static_cast<std::uint16_t>(id), kNames[category][position],
                  static_cast<Category>(category), static_cast<Rarity>(rarity),
                  kColors[(position + category * 3) % 20],
                  kColors[(position + category * 3 + 7) % 20],
                  static_cast<Pattern>((position / 5 + category) % 5),
                  id == 0 ? 0u : kCosts[rarity] + static_cast<std::uint32_t>(category * 50),
                  kBonuses[rarity]};
    return true;
}

bool getBuilding(std::size_t id, Building& out) {
    if (id >= kBuildingCount) return false;
    out = kBuildings[id];
    return true;
}

bool validate(const State& state) {
    if (state.version != kStateVersion || state.selectedBalloon >= kBalloonCount ||
        state.unlocked[0] != 1 || state.incomeTimestamp < -1 ||
        state.lastDailyDay < -1 ||
        state.lastDailyDay > std::numeric_limits<std::int64_t>::max() / 86400 ||
        state.incomeRemainder >= 3600 || state.coinBonusRemainder >= 10000 ||
        (state.incomeTimestamp == -1 && state.incomeRemainder != 0)) return false;
    for (std::size_t i = 0; i < kBalloonCount; ++i) {
        if (state.unlocked[i] > 1 || state.masteryXp[i] > xpForLevel(kMaxMasteryLevel) ||
            (!state.unlocked[i] && state.masteryXp[i] != 0)) return false;
    }
    if (!state.unlocked[state.selectedBalloon]) return false;
    for (std::size_t i = 0; i < kBuildingCount; ++i) {
        if (state.buildingLevel[i] > kMaxBuildingLevel) return false;
    }
    return true;
}

Result unlockBalloon(State& state, std::size_t id, std::uint64_t& coins) {
    if (!validate(state)) return Result::InvalidState;
    Balloon balloon;
    if (!getBalloon(id, balloon)) return Result::InvalidId;
    if (state.unlocked[id]) return Result::AlreadyUnlocked;
    if (coins < balloon.unlockCost) return Result::InsufficientCoins;
    coins -= balloon.unlockCost;
    state.unlocked[id] = 1;
    return Result::Ok;
}

Result selectBalloon(State& state, std::size_t id) {
    if (!validate(state)) return Result::InvalidState;
    if (id >= kBalloonCount) return Result::InvalidId;
    if (!state.unlocked[id]) return Result::Locked;
    state.selectedBalloon = static_cast<std::uint16_t>(id);
    return Result::Ok;
}

std::uint32_t xpForLevel(std::uint8_t level) {
    if (level < 1 || level > kMaxMasteryLevel) return 0;
    return 50u * level * (level - 1u);
}

std::uint8_t masteryLevel(std::uint32_t totalXp) {
    std::uint8_t level = 1;
    while (level < kMaxMasteryLevel && totalXp >= xpForLevel(level + 1)) ++level;
    return level;
}

bool isMasteryMilestone(std::uint8_t level) {
    return level == 5 || level == 10 || level == 20 || level == 30 ||
           level == 40 || level == 50;
}

std::uint8_t nextMasteryMilestone(std::uint8_t level) {
    if (level < 1 || level >= kMaxMasteryLevel) return 0;
    for (std::uint8_t next = level + 1; next <= kMaxMasteryLevel; ++next) {
        if (isMasteryMilestone(next)) return next;
    }
    return 0;
}

Result addMasteryXp(State& state, std::size_t id, std::uint32_t amount,
                    std::uint32_t& applied) {
    if (!validate(state)) return Result::InvalidState;
    if (id >= kBalloonCount) return Result::InvalidId;
    if (!state.unlocked[id]) return Result::Locked;
    const std::uint32_t remaining = xpForLevel(kMaxMasteryLevel) - state.masteryXp[id];
    applied = amount < remaining ? amount : remaining;
    state.masteryXp[id] += applied;
    return Result::Ok;
}

std::uint32_t incomePerHour(const State& state) {
    if (!validate(state)) return 0;
    std::uint32_t total = 0;
    for (std::size_t i = 0; i < kBuildingCount; ++i) {
        total += kBuildings[i].coinsPerHourPerLevel * state.buildingLevel[i];
    }
    return total;
}

Result upgradeBuilding(State& state, std::size_t id, std::int64_t now,
                       std::uint64_t& coins) {
    if (!validate(state)) return Result::InvalidState;
    if (id >= kBuildingCount) return Result::InvalidId;
    if (state.buildingLevel[id] == kMaxBuildingLevel) return Result::MaxLevel;
    if (now < 0 || (state.incomeTimestamp != -1 && now < state.incomeTimestamp))
        return Result::InvalidTime;
    std::uint32_t remainder;
    const std::uint64_t earned = pendingIncome(state, now, remainder);
    if (!canAdd(coins, earned)) return Result::CoinOverflow;
    const std::uint64_t cost = static_cast<std::uint64_t>(kBuildings[id].baseCost) *
                               (state.buildingLevel[id] + 1u);
    if (coins + earned < cost) return Result::InsufficientCoins;
    coins = coins + earned - cost;
    state.incomeTimestamp = now;
    state.incomeRemainder = remainder;
    ++state.buildingLevel[id];
    return Result::Ok;
}

Result claimIncome(State& state, std::int64_t now, std::uint64_t& coins,
                   std::uint64_t& earned) {
    if (!validate(state)) return Result::InvalidState;
    if (now < 0 || (state.incomeTimestamp != -1 && now < state.incomeTimestamp))
        return Result::InvalidTime;
    std::uint32_t remainder;
    const std::uint64_t amount = pendingIncome(state, now, remainder);
    if (!canAdd(coins, amount)) return Result::CoinOverflow;
    coins += amount;
    earned = amount;
    state.incomeTimestamp = now;
    state.incomeRemainder = remainder;
    return Result::Ok;
}

Result claimDaily(State& state, std::int64_t now, std::uint64_t& coins,
                  std::uint64_t& earned) {
    if (!validate(state)) return Result::InvalidState;
    if (now < 0) return Result::InvalidTime;
    const std::int64_t day = now / 86400;
    if (day < state.lastDailyDay) return Result::InvalidTime;
    if (day == state.lastDailyDay) return Result::AlreadyClaimed;
    if (!canAdd(coins, kDailyReward)) return Result::CoinOverflow;
    coins += kDailyReward;
    earned = kDailyReward;
    state.lastDailyDay = day;
    return Result::Ok;
}

} // namespace progression
