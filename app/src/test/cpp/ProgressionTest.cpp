#include "../../main/cpp/Progression.h"

#include <cassert>
#include <cstring>
#include <limits>

int main() {
    using namespace progression;

    State state;
    assert(validate(state));
    for (std::size_t i = 0; i < kBalloonCount; ++i) {
        Balloon a{};
        assert(getBalloon(i, a));
        assert(a.id == i && static_cast<std::size_t>(a.category) == i / 20);
        assert(static_cast<unsigned>(a.rarity) < 5);
        for (std::size_t j = 0; j < i; ++j) {
            Balloon b{};
            assert(getBalloon(j, b));
            assert(std::strcmp(a.name, b.name) != 0);
        }
    }

    std::uint64_t coins = 0;
    assert(unlockBalloon(state, 1, coins) == Result::InsufficientCoins);
    assert(!state.unlocked[1] && coins == 0);
    coins = 10000;
    Balloon balloon{};
    assert(getBalloon(1, balloon));
    assert(unlockBalloon(state, 1, coins) == Result::Ok);
    assert(coins == 10000 - balloon.unlockCost);
    assert(selectBalloon(state, 1) == Result::Ok);
    assert(selectBalloon(state, 2) == Result::Locked);
    assert(state.selectedBalloon == 1);
    std::uint32_t applied = 0;
    assert(addMasteryXp(state, 1, xpForLevel(5), applied) == Result::Ok);
    assert(masteryLevel(state.masteryXp[1]) == 5 && applied == xpForLevel(5));
    assert(nextMasteryMilestone(5) == 10);
    assert(addMasteryXp(state, 1, std::numeric_limits<std::uint32_t>::max(), applied) == Result::Ok);
    assert(masteryLevel(state.masteryXp[1]) == 50);
    assert(state.masteryXp[1] == xpForLevel(50));
    assert(addMasteryXp(state, 2, 1, applied) == Result::Locked);

    std::FILE* file = std::tmpfile();
    assert(file != nullptr);
    State loaded;
    assert(readState(file, loaded) == LoadResult::Missing);
    std::rewind(file);
    state.coinBonusRemainder = 123;
    assert(writeState(file, state));
    std::rewind(file);
    assert(readState(file, loaded) == LoadResult::Ok);
    assert(loaded.selectedBalloon == 1 && loaded.masteryXp[1] == xpForLevel(50));
    assert(loaded.coinBonusRemainder == 123);
    std::fclose(file);

    file = std::tmpfile();
    assert(file != nullptr);
    assert(std::fputc(1, file) != EOF);
    std::rewind(file);
    assert(readState(file, loaded) == LoadResult::Invalid);
    assert(loaded.selectedBalloon == 1 && loaded.masteryXp[1] == xpForLevel(50));
    std::fclose(file);

    State hub;
    coins = 10000;
    assert(upgradeBuilding(hub, 0, 100, coins) == Result::Ok);
    assert(coins == 9500 && incomePerHour(hub) == 20);
    std::uint64_t earned = 0;
    assert(claimIncome(hub, 100 + 48 * 3600, coins, earned) == Result::Ok);
    assert(earned == 480 && coins == 9980);
    assert(claimIncome(hub, 99, coins, earned) == Result::InvalidTime);
    assert(claimDaily(hub, 100, coins, earned) == Result::Ok);
    assert(earned == kDailyReward);
    assert(claimDaily(hub, 101, coins, earned) == Result::AlreadyClaimed);
    assert(claimDaily(hub, 86400, coins, earned) == Result::Ok);
    assert(validate(hub));

    State invalid;
    invalid.selectedBalloon = static_cast<std::uint16_t>(kBalloonCount);
    assert(!validate(invalid));
    assert(selectBalloon(invalid, 0) == Result::InvalidState);
    return 0;
}
