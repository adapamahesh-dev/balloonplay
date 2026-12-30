#ifndef BALLOONPLAY_PROGRESSION_H
#define BALLOONPLAY_PROGRESSION_H

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>

// Standalone progression data; no renderer, persistence, wallet, or game effects.
namespace progression {

constexpr std::size_t kBalloonCount = 160;
constexpr std::size_t kBuildingCount = 6;
constexpr std::uint8_t kMaxMasteryLevel = 50;
constexpr std::uint8_t kMaxBuildingLevel = 10;
constexpr std::int64_t kOfflineCapSeconds = 24 * 60 * 60;
constexpr std::uint64_t kDailyReward = 250;
constexpr std::uint32_t kStateVersion = 1;

enum class Category : std::uint8_t {
    Basic, Animal, Fantasy, Space, Elemental, Festival, Mechanical, Mythic
};
enum class Rarity : std::uint8_t { Common, Rare, Epic, Legendary, Mythic };
enum class Pattern : std::uint8_t { Solid, Stripes, Dots, Stars, Swirl };

struct Color {
    std::uint8_t r, g, b;
};

struct Balloon {
    std::uint16_t id;
    const char* name; // Static storage; not owned by the caller.
    Category category;
    Rarity rarity;
    Color primary;
    Color secondary;
    Pattern pattern;
    std::uint32_t unlockCost;
    // Suggested coin-earning bonus in basis points (100 = 1%).
    // Informational only: the integrating game decides whether to apply it.
    std::uint16_t coinBonusBasisPoints;
};

struct Building {
    std::uint8_t id;
    const char* name; // Static storage.
    std::uint32_t baseCost;
    std::uint32_t coinsPerHourPerLevel;
};

// A default-constructed state is a new game. Store fields with an explicit
// format/version: raw struct bytes are not a portable serialization format.
// Validate untrusted loaded fields before using the state.
struct State {
    std::uint32_t version = kStateVersion;
    std::uint16_t selectedBalloon = 0;
    std::uint8_t unlocked[kBalloonCount] = {1};
    std::uint32_t masteryXp[kBalloonCount] = {};
    std::uint8_t buildingLevel[kBuildingCount] = {};
    // -1 means the income clock has not been started / daily never claimed.
    std::int64_t incomeTimestamp = -1;
    std::int64_t lastDailyDay = -1;
    // Fractional income in coin-seconds, always less than 3600.
    std::uint32_t incomeRemainder = 0;
    std::uint32_t coinBonusRemainder = 0;
};
static_assert(std::is_trivially_copyable<State>::value, "State must be trivially copyable");

enum class Result {
    Ok, InvalidState, InvalidId, Locked, AlreadyUnlocked, InsufficientCoins,
    MaxLevel, InvalidTime, AlreadyClaimed, CoinOverflow
};
enum class LoadResult { Missing, Ok, Invalid };

// Reads or writes the optional versioned extension after the existing game save.
LoadResult readState(std::FILE* file, State& state);
bool writeState(std::FILE* file, const State& state);

// Catalog IDs are stable [0, count): 20 balloons per category in enum order,
// with rarities cycling in enum order. False leaves the output untouched.
bool getBalloon(std::size_t id, Balloon& out);
bool getBuilding(std::size_t id, Building& out);
bool validate(const State& state);

// Wallet is caller-owned. Output references must not alias each other or any
// part of state. Failed operations leave state, wallet and outputs unchanged.
// Selection requires an unlocked balloon.
Result unlockBalloon(State& state, std::size_t id, std::uint64_t& coins);
Result selectBalloon(State& state, std::size_t id);

// XP is cumulative; threshold for level L is 50*L*(L-1), capped at
// level 50. Milestones are levels 5, 10, 20, 30, 40 and 50; they carry
// no built-in rewards. Invalid levels return 0 / false.
std::uint32_t xpForLevel(std::uint8_t level);
std::uint8_t masteryLevel(std::uint32_t totalXp);
bool isMasteryMilestone(std::uint8_t level);
std::uint8_t nextMasteryMilestone(std::uint8_t level); // 0 if none.
Result addMasteryXp(State& state, std::size_t id, std::uint32_t amount,
                    std::uint32_t& applied);

// Building level 0 is unowned. The next level costs baseCost*(level+1).
// Purchase/upgrade first settles income at the old rate at `now`, then
// spends from the resulting wallet atomically. It also starts the clock.
Result upgradeBuilding(State& state, std::size_t id, std::int64_t now,
                       std::uint64_t& coins);
// Sum of hourly rates for the current building levels, or 0 for invalid state.
std::uint32_t incomePerHour(const State& state);

// Unix seconds must be nonnegative and monotonic relative to the income
// clock. The first claim starts the clock and earns zero. At most 24 hours
// accrue per claim; excess elapsed time is discarded. Fractional coins
// carry forward. Building upgrades settle this clock before changing rates.
Result claimIncome(State& state, std::int64_t now, std::uint64_t& coins,
                   std::uint64_t& earned);
// Once per UTC epoch day, including the first day; no streak/catch-up.
// Refuses earlier days after a claim. This is separate from passive income.
Result claimDaily(State& state, std::int64_t now, std::uint64_t& coins,
                  std::uint64_t& earned);

} // namespace progression

#endif
