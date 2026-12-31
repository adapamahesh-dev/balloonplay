#include "Renderer.h"

#include <algorithm>
#include <android/log.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include <game-activity/native_app_glue/android_native_app_glue.h>

namespace {
enum Power { Life, Freeze, Magnet, DoubleScore, Wind, AutoBounce, Turbo, Lucky, Clone };
constexpr float kPowerDuration[] = {0, 5, 8, 10, 8, 7, 6, 8, 30};
constexpr int kBalloonPoints[] = {1, 2, 1, 3, 2, 1, 3, 5, 1, 1};
constexpr float kBounceTop = 130.0f;

struct ObstacleSpec { float radius, speed, minY, maxY, amplitude, frequency; };
constexpr ObstacleSpec kObstacleSpecs[] = {
        {26, 170, .12f, .45f, 20, 5.0f},   // Bird
        {34, 250, .12f, .40f, 90, 2.5f},   // Eagle
        {44, 330, .10f, .25f, 0, 0},       // Airplane
        {38, 190, .15f, .40f, 12, 4.0f},   // Helicopter
        {24, 210, .15f, .45f, 45, 3.0f},   // Drone
        {30, 80, .15f, .35f, 35, 1.8f},    // Kite
        {56, 60, .12f, .30f, 15, 1.0f},    // Storm cloud
        {52, 110, 0, 0, 0, 0},             // Tornado
        {18, 0, 0, 0, 0, 0},               // Firework
        {50, 75, .10f, .28f, 10, 1.5f}     // Rain cloud
};
}

void Renderer::loadSave() {
    if (!savePath_.empty()) {
        if (FILE *file = std::fopen(savePath_.c_str(), "rb")) {
            SaveData loaded;
            const size_t read = std::fread(&loaded, sizeof(loaded), 1, file);
            if (read == 1 && loaded.version == 2 &&
                progression::readState(file, progression_) == progression::LoadResult::Invalid) {
                saveWritable_ = false;
                __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Progression data unreadable; save protected");
            }
            std::fclose(file);
            if (read == 1 && loaded.version == 2) {
                save_ = loaded;
                campaignHighestUnlocked_ = 1;
                for (int i = 0; i < kCampaignStageCount; ++i) {
                    if (save_.campaignStars[i] > 0 && i + 2 <= kCampaignStageCount)
                        campaignHighestUnlocked_ = i + 2;
                }
                campaignHighestUnlocked_ = std::min(kCampaignStageCount, campaignHighestUnlocked_);
                return;
            }
            __android_log_print(ANDROID_LOG_WARN, "BalloonPlay", "Ignoring unreadable save data");
        }
    }
    if (!legacyPath_.empty()) {
        if (FILE *file = std::fopen(legacyPath_.c_str(), "rb")) {
            std::fread(save_.highScores, sizeof(int32_t), 7, file);
            std::fclose(file);
        }
    }
}

void Renderer::writeSave() const {
    if (!saveWritable_) {
        __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Cannot overwrite unreadable progression data");
        return;
    }
    if (savePath_.empty()) {
        __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Cannot save: no internal data path");
        return;
    }
    const std::string tempPath = savePath_ + ".tmp";
    FILE *file = std::fopen(tempPath.c_str(), "wb");
    if (file == nullptr) {
        __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Cannot open save file for writing");
        return;
    }
    const bool written = std::fwrite(&save_, sizeof(save_), 1, file) == 1 &&
                         progression::writeState(file, progression_);
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed || std::rename(tempPath.c_str(), savePath_.c_str()) != 0) {
        __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Could not write save data");
        std::remove(tempPath.c_str());
    }
}

float Renderer::nextRandom(float minimum, float maximum) {
    randomState_ = randomState_ * 1664525u + 1013904223u;
    float unit = static_cast<float>((randomState_ >> 8) & 0x00FFFFFF) / 16777215.0f;
    return minimum + (maximum - minimum) * unit;
}

int Renderer::playerFor(float x) const {
    if (mode_ != Mode::TwoPlayer) return -1;
    return x < width_ * .5f ? 0 : 1;
}

Renderer::FallingObject Renderer::makeBalloon(float x, float y, int type) {
    FallingObject balloon;
    balloon.x = x;
    balloon.y = y;
    balloon.radius = type == 5 ? 56.0f : (type == 9 ? 44.0f : 40.0f);
    balloon.velocityX = nextRandom(-60.0f, 60.0f);
    balloon.velocityY = nextRandom(60.0f, 120.0f);
    balloon.active = true;
    balloon.type = type;
    balloon.shield = type == 8;
    return balloon;
}

int Renderer::pickBalloonType() {
    if (mode_ == Mode::Chaos) return std::min(kBalloonTypes - 1, static_cast<int>(nextRandom(0, kBalloonTypes)));
    if (nextRandom(0, 1) < .35f) return 0;
    const int maxType = std::min(kBalloonTypes, level_ + 1);
    return std::min(maxType - 1, static_cast<int>(nextRandom(1, static_cast<float>(maxType))));
}

void Renderer::resetGame() {
    score_ = 0;
    reviveEase_ = 0.0f;
    playerOneScore_ = 0;
    playerTwoScore_ = 0;
    level_ = 1;
    combo_ = 0;
    frenzyTime_ = 0.0f;
    pendingComboDrops_ = 0;
    pendingCloneDrop_ = false;
    legendaryMessageTime_ = 0.0f;
    legendaryWon_ = false;
    powerUpsCollected_ = 0;
    sessionCoins_ = 0;
    lives_ = mode_ == Mode::Survival ? 3 : 0;
    adTimer_ = 0.0f;
    std::fill(powerTimers_, powerTimers_ + kPowerUpTypes, 0.0f);
    balloons_.clear();
    obstacles_.clear();
    particles_.clear();
    popups_.clear();
    if (mode_ == Mode::Party) {
        for (int i = 0; i < 3; ++i) balloons_.push_back(makeBalloon(width_ * (i + 1) * .25f, height_ * .3f, 0));
    } else {
        balloons_.push_back(makeBalloon(width_ * .5f, height_ * .42f, 0));
    }
    kidX_ = mode_ == Mode::TwoPlayer ? width_ * .25f : width_ * .5f;
    secondKidX_ = width_ * .75f;
    hazard_.active = false;
    bonus_.active = false;
    powerUp_.active = false;
    elapsedSeconds_ = 0.0f;
    nextHazardAt_ = mode_ == Mode::Challenge ? 3.0f : 7.0f;
    nextBonusAt_ = 6.0f;
    const bool early = mode_ == Mode::Bomb || mode_ == Mode::Chaos || mode_ == Mode::Survival;
    nextObstacleAt_ = early ? 4.0f : 6.0f;
    nextPowerUpAt_ = mode_ == Mode::Chaos || mode_ == Mode::Party ? 8.0f : 14.0f;
    weather_ = 0;
    weatherTimer_ = 6.0f;
    windX_ = 0.0f;
    lightning_ = 0.0f;
    bossHealth_ = campaignStage_ == kCampaignStageCount ? 12 : 0;
    bossAttack_ = 0;
    bossPhase_ = 0;
    bossPhaseTime_ = 3.0f;
    bossTargetX_ = width_ * .5f;
    bossHitCooldown_ = 0.0f;
    draggingKid_ = false;
    kidHitAnimationSeconds_ = 0.0f;
    secondKidHitAnimationSeconds_ = 0.0f;
    lastFrameTime_ = {};
    screen_ = Screen::Playing;
}

void Renderer::gainCoins(int amount) {
    progression::Balloon selected{};
    if (progression_.selectedBalloon != 0 &&
        progression::getBalloon(progression_.selectedBalloon, selected)) {
        progression_.coinBonusRemainder += static_cast<uint32_t>(amount) * selected.coinBonusBasisPoints;
        amount += static_cast<int>(progression_.coinBonusRemainder / 10000);
        progression_.coinBonusRemainder %= 10000;
    }
    save_.coins += amount;
    sessionCoins_ += amount;
    audio_.play(Audio::Coin);
}

void Renderer::addPopup(const char *text, float x, float y) {
    if (popups_.size() > 14) popups_.erase(popups_.begin());
    Popup popup{};
    std::snprintf(popup.text, sizeof(popup.text), "%s", text);
    popup.x = x;
    popup.y = y;
    popup.life = 1.0f;
    popups_.push_back(popup);
}

void Renderer::spawnParticles(float x, float y, int count, Color color, float speed) {
    for (int i = 0; i < count && particles_.size() < 500; ++i) {
        const float angle = nextRandom(0, 2 * kPi);
        const float s = nextRandom(speed * .3f, speed);
        particles_.push_back({x, y, std::cos(angle) * s, std::sin(angle) * s - 40.0f,
                              .6f, .6f, nextRandom(3.0f, 7.0f), color});
    }
}

void Renderer::spawnConfetti(int count) {
    static const Color colors[] = {{1, .3f, .4f, 1}, {1, .85f, .2f, 1}, {.3f, .8f, 1, 1},
                                   {.5f, 1, .4f, 1}, {.8f, .4f, 1, 1}};
    for (int i = 0; i < count && particles_.size() < 500; ++i) {
        particles_.push_back({nextRandom(0, static_cast<float>(width_)), -10.0f, nextRandom(-40, 40),
                              nextRandom(80, 220), 3.0f, 3.0f, nextRandom(5, 10), colors[i % 5]});
    }
}

void Renderer::updateParticles(float dt) {
    for (auto &p : particles_) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.vy += 260.0f * dt;
        p.life -= dt;
    }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(),
                                    [](const Particle &p) { return p.life <= 0; }), particles_.end());
    for (auto &popup : popups_) {
        popup.y -= 60.0f * dt;
        popup.life -= dt;
    }
    popups_.erase(std::remove_if(popups_.begin(), popups_.end(),
                                 [](const Popup &p) { return p.life <= 0; }), popups_.end());
}

void Renderer::awardScore(int base, float x, float y) {
    int points = base;
    if (powerTimers_[Turbo] > 0) points += 1;
    if (powerTimers_[Lucky] > 0) points += static_cast<int>(nextRandom(0, 4.99f));
    if (powerTimers_[DoubleScore] > 0) points *= 2;
    if (frenzyTime_ > 0) points *= 2;
    score_ += points;
    const int player = playerFor(x);
    if (player == 0) playerOneScore_ += points;
    if (player == 1) playerTwoScore_ += points;
    char label[16];
    std::snprintf(label, sizeof(label), "+%d", points);
    addPopup(label, x, y - 50.0f);
}

void Renderer::onBalloonHit(FallingObject &balloon) {
    if (balloon.hitCooldown > 0.0f) return;
    balloon.hitCooldown = .15f;
    const int oldLevel = progression::masteryLevel(progression_.masteryXp[progression_.selectedBalloon]);
    uint32_t applied = 0;
    if (progression::addMasteryXp(progression_, progression_.selectedBalloon, 100, applied) != progression::Result::Ok) {
        __android_log_print(ANDROID_LOG_ERROR, "BalloonPlay", "Could not update balloon mastery");
    } else {
        const int newLevel = progression::masteryLevel(progression_.masteryXp[progression_.selectedBalloon]);
        if (newLevel > oldLevel && progression::isMasteryMilestone(static_cast<uint8_t>(newLevel))) {
            addPopup("MASTERY!", balloon.x, balloon.y - 120.0f);
            audio_.play(Audio::LevelUp);
        }
        if (newLevel >= 30 && combo_ > 0 && (combo_ + 1) % 30 == 0)
            powerTimers_[Freeze] = std::max(powerTimers_[Freeze], 2.0f);
    }
    static const Color burstColors[] = {
            {1, 1, 1, 1}, {1, .5f, .9f, 1}, {1, .8f, .3f, 1}, {.8f, .9f, 1, 1}, {1, .95f, .3f, 1},
            {1, .4f, .4f, 1}, {1, .55f, .1f, 1}, {.5f, 1, 1, 1}, {.4f, .7f, 1, 1}, {1, 1, .7f, 1}};
    ++combo_;
    if (combo_ == 50) {
        frenzyTime_ = 12.0f;
        addPopup("SKY FRENZY", balloon.x, balloon.y - 100.0f);
        audio_.play(Audio::PowerUp);
    }
    awardScore(kBalloonPoints[balloon.type], balloon.x, balloon.y);
    if (combo_ == 5) {
        gainCoins(5);
        addPopup("COMBO 5 COINS", balloon.x, balloon.y - 90.0f);
    } else if (combo_ == 10) {
        score_ += 10;
        const int player = playerFor(balloon.x);
        if (player == 0) playerOneScore_ += 10;
        if (player == 1) playerTwoScore_ += 10;
        addPopup("COMBO +10", balloon.x, balloon.y - 90.0f);
    } else if (combo_ == 25) {
        ++pendingComboDrops_;
        addPopup("POWER DROP", balloon.x, balloon.y - 90.0f);
    } else if (combo_ == 100) {
        legendaryWon_ = nextRandom(0, 1) < .25f;
        legendaryMessageTime_ = 4.0f;
        if (legendaryWon_) {
            gainCoins(100);
            spawnConfetti(60);
        }
    }
    if (combo_ % 10 == 0) audio_.play(Audio::Cheer);
    if (campaignStage_ > 0) ++campaignPopCount_;
    spawnParticles(balloon.x, balloon.y, 8, burstColors[balloon.type], 220.0f);
    if (frenzyTime_ > 0) {
        static const Color rainbow[] = {{1,.2f,.3f,1}, {1,.8f,.1f,1}, {.2f,1,.4f,1},
                                        {.2f,.7f,1,1}, {.8f,.3f,1,1}};
        for (const auto &color : rainbow) spawnParticles(balloon.x, balloon.y, 3, color, 250.0f);
    }
    audio_.play(Audio::Bounce);
    if (balloon.type == 2) {
        gainCoins(5);
        addPopup("GIFT 5", balloon.x, balloon.y - 90.0f);
    } else if (balloon.type == 7) {
        gainCoins(2);
    } else if (balloon.type == 4) {
        audio_.play(Audio::Zap);
    }
}

void Renderer::activatePowerUp(int kind) {
    static const char *names[] = {"EXTRA LIFE", "FREEZE", "MAGNET", "DOUBLE", "WIND", "AUTO", "TURBO", "LUCKY", "CLONE 30S"};
    if (kind == Life) lives_ = std::min(5, lives_ + 1);
    else powerTimers_[kind] = kPowerDuration[kind];
    if (kind == Clone) cloneX_ = kidX_ < width_ * .5f ? width_ * .75f : width_ * .25f;
    ++powerUpsCollected_;
    addPopup(names[kind], width_ * .5f, height_ * .25f);
    audio_.play(Audio::PowerUp);
}

void Renderer::spawnPowerUp() {
    int kind = static_cast<int>(nextRandom(0, kPowerUpTypes - 1));
    kind = std::min(kind, kPowerUpTypes - 2);
    if (pendingCloneDrop_) {
        kind = Clone;
        pendingCloneDrop_ = false;
    }
    if (kind == Life && lives_ >= 5) kind = Freeze;
    powerUpKind_ = kind;
    powerUp_ = {nextRandom(52.0f, width_ - 52.0f), -52.0f, 44.0f, nextRandom(-30.0f, 30.0f), 110.0f, true};
}

void Renderer::spawnObstacle() {
    const bool all = mode_ == Mode::Chaos;
    const int available = all ? kObstacleTypes : std::min(kObstacleTypes, level_ + 1);
    int kind = std::min(kObstacleTypes - 1, static_cast<int>(nextRandom(0, static_cast<float>(available))));
    if (mode_ == Mode::Weather && nextRandom(0, 1) < .6f) {
        static const int byWeather[kWeatherCount] = {0, 9, 9, 7, 8, 6, 5, 4};
        kind = byWeather[std::max(0, std::min(kWeatherCount - 1, weather_))];
    }
    const ObstacleSpec &spec = kObstacleSpecs[kind];
    const float groundTop = height_ - kGroundHeight;
    const float direction = nextRandom(0, 1) < .5f ? -1.0f : 1.0f;
    Obstacle obstacle;
    obstacle.kind = kind;
    obstacle.radius = spec.radius;
    obstacle.active = true;
    obstacle.x = direction > 0 ? -spec.radius * 2.0f : width_ + spec.radius * 2.0f;
    obstacle.velocityX = direction * spec.speed * (1.0f + std::min(.6f, level_ * .05f));
    obstacle.baseY = groundTop * nextRandom(spec.minY, std::max(spec.minY, spec.maxY));
    if (kind == 7) obstacle.baseY = groundTop - 85.0f;
    if (kind == 8) {
        obstacle.x = nextRandom(80.0f, width_ - 80.0f);
        obstacle.baseY = groundTop;
        obstacle.velocityX = 0;
        obstacle.velocityY = -520.0f;
    }
    obstacle.y = obstacle.baseY;
    obstacles_.push_back(obstacle);
}

void Renderer::updateObstacles(float dt) {
    const float groundTop = height_ - kGroundHeight;
    for (auto &o : obstacles_) {
        if (!o.active) continue;
        const ObstacleSpec &spec = kObstacleSpecs[o.kind];
        o.age += dt;
        o.cooldown = std::max(0.0f, o.cooldown - dt);
        if (o.kind == 8) {
            if (o.velocityY < 0) {
                o.y += o.velocityY * dt;
                if (o.y < groundTop * .42f) {
                    o.velocityY = 0;
                    o.age = 0;
                    audio_.play(Audio::Pop);
                    spawnParticles(o.x, o.y, 24, {1, .7f, .2f, 1}, 300.0f);
                }
            } else {
                o.radius = std::min(85.0f, 18.0f + o.age * 160.0f);
                if (o.age > 1.0f) o.active = false;
            }
            continue;
        }
        o.x += o.velocityX * dt;
        o.y = o.baseY + (spec.frequency > 0 ? std::sin(o.age * spec.frequency) * spec.amplitude : 0.0f);
        if (o.kind == 9 && nextRandom(0, 1) < dt * 18.0f) {
            particles_.push_back({o.x + nextRandom(-o.radius, o.radius) * .7f, o.y + o.radius * .6f, 0, 380,
                                  .5f, .5f, 4, {.4f, .6f, 1, .9f}});
        }
        if (o.kind == 7 && nextRandom(0, 1) < dt * 10.0f) {
            particles_.push_back({o.x + nextRandom(-40.0f, 40.0f), o.y + 50.0f, 0, -120, .5f, .5f, 5,
                                  {.7f, .7f, .7f, .8f}});
        }
        if (o.x < -200.0f || o.x > width_ + 200.0f) o.active = false;
    }
    for (auto &o : obstacles_) {
        if (!o.active || o.cooldown > 0) continue;
        if (o.kind == 8 && o.velocityY < 0) continue;
        for (auto &balloon : balloons_) {
            if (!balloon.active) continue;
            if (balloon.type == 3 && std::sin(balloon.age * 2.5f) < -.3f) continue;
            const float dx = balloon.x - o.x;
            const float dy = balloon.y - o.y;
            const float reach = o.radius * .9f + balloon.radius;
            const float distance = std::sqrt(dx * dx + dy * dy);
            if (distance > reach) continue;
            o.cooldown = .8f;
            if (frenzyTime_ > 0) continue;
            combo_ = 0;
            if (balloon.shield) {
                balloon.shield = false;
                addPopup("SHIELD", balloon.x, balloon.y - 60.0f);
                spawnParticles(balloon.x, balloon.y, 14, {.4f, .7f, 1, 1}, 260.0f);
                audio_.play(Audio::PowerUp);
                continue;
            }
            const float nx = distance > 1.0f ? dx / distance : 0.0f;
            const float ny = distance > 1.0f ? dy / distance : 1.0f;
            balloon.velocityX = nx * 340.0f + (o.kind == 7 ? o.velocityX * 2.5f : 0.0f);
            balloon.velocityY = std::max(balloon.velocityY * .4f, ny * 380.0f + 120.0f);
            if (o.kind == 6 || o.kind == 9) balloon.velocityY += 160.0f;
            spawnParticles(balloon.x, balloon.y, 10, {1, .9f, .3f, 1}, 260.0f);
            audio_.play(o.kind == 6 ? Audio::Zap : Audio::Pop);
            if (o.kind == 6) lightning_ = .25f;
        }
    }
    obstacles_.erase(std::remove_if(obstacles_.begin(), obstacles_.end(),
                                    [](const Obstacle &o) { return !o.active; }), obstacles_.end());
}

void Renderer::autoMoveKids(float dt) {
    auto follow = [&](float &kidX, float minX, float maxX) {
        const FallingObject *target = nullptr;
        for (const auto &balloon : balloons_) {
            if (!balloon.active || balloon.x < minX || balloon.x > maxX) continue;
            if (target == nullptr || balloon.y > target->y) target = &balloon;
        }
        if (target == nullptr) return;
        const float step = 950.0f * dt;
        kidX += std::max(-step, std::min(step, target->x - kidX));
        kidX = std::max(minX + 52.0f, std::min(maxX - 52.0f, kidX));
    };
    if (mode_ == Mode::TwoPlayer) {
        follow(kidX_, 0.0f, width_ * .5f);
        follow(secondKidX_, width_ * .5f, static_cast<float>(width_));
    } else {
        follow(kidX_, 0.0f, static_cast<float>(width_));
    }
}

void Renderer::updatePowerUps(float dt, float groundTop) {
    auto move = [&](FallingObject &item) {
        if (!item.active) return;
        item.velocityY += 200.0f * dt;
        item.y += item.velocityY * dt;
        item.x += item.velocityX * dt;
        if (item.x < item.radius || item.x > width_ - item.radius) {
            item.x = std::max(item.radius, std::min(width_ - item.radius, item.x));
            item.velocityX = -item.velocityX;
        }
        if (item.y - item.radius >= groundTop) item.active = false;
    };
    move(hazard_);
    move(bonus_);
    move(powerUp_);
}

float Renderer::difficulty() const {
    const float stageBoost = campaignStage_ > 0 ? campaignStage_ * .3f : 0.0f;
    const float base = stageBoost + (mode_ == Mode::Speed ? elapsedSeconds_ * .75f + score_ * .25f : score_ * .35f);
    const float adaptive = std::max(.8f, std::min(1.3f, 1.0f + (combo_ - 10) * .01f));
    return base * adaptive;
}

void Renderer::updateGame(float rawDelta) {
    if (screen_ != Screen::Playing || width_ <= 0 || height_ <= 0) return;
    elapsedSeconds_ += rawDelta;
    kidHitAnimationSeconds_ = std::max(0.0f, kidHitAnimationSeconds_ - rawDelta);
    secondKidHitAnimationSeconds_ = std::max(0.0f, secondKidHitAnimationSeconds_ - rawDelta);
    cloneHitAnimationSeconds_ = std::max(0.0f, cloneHitAnimationSeconds_ - rawDelta);
    for (auto &timer : powerTimers_) timer = std::max(0.0f, timer - rawDelta);
    frenzyTime_ = std::max(0.0f, frenzyTime_ - rawDelta);
    legendaryMessageTime_ = std::max(0.0f, legendaryMessageTime_ - rawDelta);
    const float dt = rawDelta * (powerTimers_[Freeze] > 0 ? .25f : 1.0f) *
                     (frenzyTime_ > 0 ? .5f : 1.0f);
    const float groundTop = height_ - kGroundHeight;

    if (mode_ == Mode::Weather) {
        weatherTimer_ -= rawDelta;
        if (weatherTimer_ <= 0) {
            int next = std::min(kWeatherCount - 2, static_cast<int>(nextRandom(0, kWeatherCount - 1)));
            if (next >= weather_) ++next;
            weather_ = next;
            weatherTimer_ = nextRandom(8.0f, 12.0f);
            const float direction = nextRandom(0, 1) < .5f ? -1.0f : 1.0f;
            static const float winds[kWeatherCount] = {0, 35, 20, 260, 100, 160, 45, 80};
            windX_ = direction * winds[weather_];
        }
        if (weather_ == 5 && nextRandom(0, 1) < rawDelta * .5f) {
            lightning_ = .25f;
            audio_.play(Audio::Zap);
        }
    } else if (mode_ == Mode::Chaos) {
        windX_ = std::sin(elapsedSeconds_ * .7f) * 160.0f;
    }
    lightning_ = std::max(0.0f, lightning_ - rawDelta);
    if (mode_ == Mode::Party && nextRandom(0, 1) < rawDelta * 8.0f) spawnConfetti(1);
    if (frenzyTime_ > 0 && nextRandom(0, 1) < rawDelta * 12.0f) spawnConfetti(1);
    if (powerTimers_[AutoBounce] > 0) autoMoveKids(rawDelta);
    if (powerTimers_[Clone] > 0) {
        const FallingObject *target = nullptr;
        for (const auto &balloon : balloons_) {
            if (!balloon.active || balloon.age < 0.0f) continue;
            if (target == nullptr || balloon.y > target->y) target = &balloon;
        }
        if (target != nullptr) {
            const float step = 700.0f * rawDelta;
            cloneX_ += std::max(-step, std::min(step, target->x - cloneX_));
            cloneX_ = std::max(52.0f, std::min(width_ - 52.0f, cloneX_));
        }
    }

    if (campaignStage_ == kCampaignStageCount && bossHealth_ > 0) {
        bossHitCooldown_ = std::max(0.0f, bossHitCooldown_ - rawDelta);
        bossPhaseTime_ -= rawDelta;
        if (bossPhaseTime_ <= 0.0f) {
            if (bossPhase_ == 0) {
                for (auto &balloon : balloons_) {
                    if (!balloon.active || std::fabs(balloon.x - bossTargetX_) > width_ * .16f + balloon.radius) continue;
                    if (frenzyTime_ > 0) continue;
                    combo_ = 0;
                    if (balloon.shield) {
                        balloon.shield = false;
                        addPopup("SHIELD", balloon.x, balloon.y - 60.0f);
                    } else {
                        if (bossAttack_ == 0) {
                            balloon.velocityY = std::max(balloon.velocityY, 350.0f);
                        } else {
                            balloon.velocityY = std::max(balloon.velocityY, 160.0f);
                            balloon.velocityX = bossAttack_ == 1 ? 420.0f : -420.0f;
                        }
                        spawnParticles(balloon.x, balloon.y, 10, {1, .4f, .2f, 1}, 200.0f);
                    }
                }
                audio_.play(Audio::Zap);
                bossPhase_ = 1;
                bossPhaseTime_ = 3.5f;
            } else {
                bossPhase_ = 0;
                bossAttack_ = (bossAttack_ + 1) % 3;
                bossTargetX_ = bossAttack_ == 0 ? kidX_ :
                               width_ * (bossAttack_ == 1 ? .25f : .75f);
                bossPhaseTime_ = 3.0f;
            }
        }
    }

    reviveEase_ = std::max(0.0f, reviveEase_ - dt);
    const float baseGravity = (230.0f + std::min(difficulty() * 6.0f, 90.0f)) * (1.0f - .6f * reviveEase_ / 15.0f);
    auto gravityFor = [&](const FallingObject &balloon) {
        float g = baseGravity;
        if (balloon.type == 9) g *= .55f;
        if (balloon.type == 5) g *= .8f;
        if (powerTimers_[Wind] > 0) g *= .7f;
        if (mode_ == Mode::Weather) {
            static const float gravityScale[kWeatherCount] = {1.0f, 1.2f, .65f, .9f, 1.35f, 1.1f, .8f, .72f};
            g *= gravityScale[std::max(0, std::min(kWeatherCount - 1, weather_))];
        }
        return g;
    };
    for (auto &balloon : balloons_) {
        if (!balloon.active) continue;
        balloon.hitCooldown = std::max(0.0f, balloon.hitCooldown - rawDelta);
        if (balloon.age < 0.0f) {
            balloon.age = std::min(0.0f, balloon.age + dt);
            continue;
        }
        balloon.age += dt;
        balloon.velocityY = std::min(balloon.velocityY + gravityFor(balloon) * dt, 620.0f);
        balloon.velocityX += windX_ * dt;
        if (mode_ == Mode::Weather && weather_ == 7)
            balloon.velocityX += std::sin(elapsedSeconds_ * 2.0f + balloon.age) * 100.0f * dt;
        const bool magnet = powerTimers_[Magnet] > 0;
        if (magnet || powerTimers_[Wind] > 0) {
            const float pull = magnet ? 520.0f : 150.0f;
            const float kx = mode_ == Mode::TwoPlayer && balloon.x >= width_ * .5f ? secondKidX_ : kidX_;
            balloon.velocityX += (kx > balloon.x ? pull : -pull) * dt;
        }
        balloon.velocityX = std::max(-420.0f, std::min(420.0f, balloon.velocityX));
        balloon.y += balloon.velocityY * dt;
        balloon.x += balloon.velocityX * dt;
        if (balloon.x < balloon.radius || balloon.x > width_ - balloon.radius) {
            balloon.x = std::max(balloon.radius, std::min(width_ - balloon.radius, balloon.x));
            balloon.velocityX = -balloon.velocityX;
        }
    }
    updatePowerUps(dt, groundTop);

    const float kidHeadY = groundTop + 8.0f - 94.0f * kKidScale;
    auto bounceFromKid = [&](FallingObject &balloon, float kidX, float *hitAnimationSeconds) {
        if (!balloon.active || balloon.velocityY <= 0.0f) return;
        const float dx = balloon.x - kidX;
        const float dy = balloon.y - kidHeadY;
        const float hitDistance = balloon.radius + 26.0f * kKidScale;
        if (dx * dx + dy * dy > hitDistance * hitDistance) return;
        balloon.y = kidHeadY - hitDistance;
        onBalloonHit(balloon);
        const float heightToTop = std::max(0.0f, balloon.y - balloon.radius - kBounceTop);
        float rebound = std::sqrt(2.0f * gravityFor(balloon) * heightToTop);
        if (balloon.type == 4 || balloon.type == 6) rebound *= 1.12f;
        balloon.velocityY = -rebound;
        balloon.velocityX = std::max(-280.0f, std::min(280.0f, dx * 2.8f));
        *hitAnimationSeconds = 0.26f;
    };
    for (auto &balloon : balloons_) {
        if (mode_ == Mode::TwoPlayer && balloon.x >= width_ * .5f)
            bounceFromKid(balloon, secondKidX_, &secondKidHitAnimationSeconds_);
        else
            bounceFromKid(balloon, kidX_, &kidHitAnimationSeconds_);
        if (powerTimers_[Clone] > 0) bounceFromKid(balloon, cloneX_, &cloneHitAnimationSeconds_);
    }

    auto touchesKid = [&](const FallingObject &item) {
        if (!item.active) return false;
        auto nearKid = [&](float kidX) {
            const float dx = item.x - kidX;
            const float dy = item.y - kidHeadY;
            const float distance = item.radius + 26.0f * kKidScale;
            return dx * dx + dy * dy <= distance * distance;
        };
        return nearKid(kidX_) || (mode_ == Mode::TwoPlayer && nearKid(secondKidX_));
    };
    if (touchesKid(hazard_)) {
        awardScore(2, hazard_.x, hazard_.y);
        audio_.play(Audio::Coin);
        hazard_.active = false;
    }
    if (touchesKid(bonus_)) {
        awardScore(3, bonus_.x, bonus_.y);
        gainCoins(mode_ == Mode::CoinRush ? 6 : 3);
        bonus_.active = false;
    }
    if (touchesKid(powerUp_)) {
        activatePowerUp(powerUpKind_);
        powerUp_.active = false;
    }
    updateLevel();
    if (campaignStage_ > 0 && campaignPopCount_ >= campaignGoal(campaignStage_) &&
        (campaignStage_ != kCampaignStageCount || bossHealth_ <= 0)) {
        finishCampaignStage();
        return;
    }

    const bool needsHazards = score_ >= 5 || mode_ == Mode::Bomb || mode_ == Mode::Challenge || campaignStage_ > 0;
    if (needsHazards && !hazard_.active && elapsedSeconds_ >= nextHazardAt_) {
        spawnHazard();
        nextHazardAt_ = elapsedSeconds_ + std::max(1.4f, 4.5f - difficulty() * .12f);
    }
    if ((mode_ == Mode::CoinRush || score_ >= 8) && !bonus_.active && elapsedSeconds_ >= nextBonusAt_) {
        spawnBonus();
        nextBonusAt_ = elapsedSeconds_ + (mode_ == Mode::CoinRush ? 3.0f : 5.0f);
    }
    if (level_ % 2 != 0) pendingComboDrops_ = 0;
    if (level_ % 2 == 0) pendingCloneDrop_ = false;
    if (!powerUp_.active && (pendingCloneDrop_ || pendingComboDrops_ > 0)) {
        if (!pendingCloneDrop_) --pendingComboDrops_;
        spawnPowerUp();
    }
    const bool earlyObstacles = mode_ == Mode::Bomb || mode_ == Mode::Chaos || mode_ == Mode::Survival;
    if ((level_ >= 2 || earlyObstacles) && elapsedSeconds_ >= nextObstacleAt_) {
        const int limit = std::min(6, 1 + level_ / 3 + (mode_ == Mode::Chaos ? 2 : 0));
        if (static_cast<int>(obstacles_.size()) < limit) spawnObstacle();
        float interval = std::max(1.2f, 6.0f - level_ * .4f);
        if (mode_ == Mode::Chaos) interval *= .5f;
        if (mode_ == Mode::Survival) interval *= .7f;
        nextObstacleAt_ = elapsedSeconds_ + interval;
    }
    updateObstacles(dt);
    updateParticles(rawDelta);
    checkAchievements();

    for (auto &balloon : balloons_) {
        if (!balloon.active) continue;
        if (balloon.y + balloon.radius < groundTop) continue;
        if (frenzyTime_ > 0) {
            balloon.y = groundTop - balloon.radius - 2.0f;
            balloon.velocityY = -std::sqrt(2.0f * gravityFor(balloon) * std::max(0.0f, groundTop - kBounceTop));
        } else if (balloon.shield || lives_ > 0) {
            combo_ = 0;
            if (balloon.shield) {
                balloon.shield = false;
                addPopup("SHIELD", balloon.x, groundTop - 80.0f);
            } else {
                --lives_;
                if (campaignStage_ > 0) ++save_.campaignLivesLost;
                addPopup("SAVED", balloon.x, groundTop - 80.0f);
            }
            balloon.y = groundTop - balloon.radius - 2.0f;
            balloon.velocityY = -std::sqrt(2.0f * gravityFor(balloon) * std::max(0.0f, groundTop - kBounceTop));
            audio_.play(Audio::PowerUp);
        } else if (mode_ == Mode::Party) {
            combo_ = 0;
            balloon.y = -40.0f;
            balloon.x = nextRandom(60.0f, width_ - 60.0f);
            balloon.velocityY = 80.0f;
        } else {
            combo_ = 0;
            endGame();
            break;
        }
    }
    if (screen_ == Screen::Playing && mode_ == Mode::Party && elapsedSeconds_ >= 180.0f) endGame();
}

void Renderer::checkAchievements() {
    auto unlock = [&](int index, bool condition) {
        if (!condition || (save_.achievements & (1u << index))) return;
        save_.achievements |= 1u << index;
        gainCoins(20);
        addPopup("ACHIEVEMENT!", width_ * .5f, height_ * .32f);
        audio_.play(Audio::Cheer);
        writeSave();
    };
    unlock(0, score_ >= 1);
    unlock(1, level_ >= 5);
    unlock(2, level_ >= 10);
    unlock(3, score_ >= 100);
    unlock(4, combo_ >= 25);
    unlock(5, save_.coins >= 100);
    unlock(6, powerUpsCollected_ >= 3);
    unlock(7, elapsedSeconds_ >= 120.0f);
    unlock(8, mode_ == Mode::Challenge && score_ >= 30);
}

void Renderer::updateLevel() {
    const int targetLevel = score_ / 25 + 1;
    while (level_ < targetLevel) {
        ++level_;
        if (level_ % 2 == 0) pendingComboDrops_ = 1;
        else if (level_ >= 3) pendingCloneDrop_ = true;
        if (static_cast<int>(balloons_.size()) < kMaxBalloons) {
            const float spacing = static_cast<float>(width_) / static_cast<float>(balloons_.size() + 2);
            balloons_.push_back(makeBalloon(spacing * static_cast<float>(balloons_.size() + 1), -60.0f,
                                            pickBalloonType()));
        }
        gainCoins(5);
        char label[16];
        std::snprintf(label, sizeof(label), "LEVEL %d", level_);
        addPopup(label, width_ * .5f, height_ * .4f);
        spawnConfetti(40);
        audio_.play(Audio::LevelUp);
        audio_.play(Audio::Cheer);
    }
}

void Renderer::spawnHazard() {
    hazard_ = {nextRandom(28.0f, width_ - 28.0f), -32.0f, 27.0f, nextRandom(-35.0f, 35.0f),
               120.0f + difficulty() * 12.0f, true};
}

void Renderer::spawnBonus() {
    bonus_ = {nextRandom(24.0f, width_ - 24.0f), -24.0f, 22.0f, nextRandom(-25.0f, 25.0f), 100.0f, true};
}

void Renderer::startMode(Mode mode) {
    mode_ = mode;
    campaignStage_ = 0;
    if (mode_ == Mode::Challenge) {
        const int day = static_cast<int>(std::time(nullptr) / 86400);
        randomState_ = static_cast<unsigned int>(day) * 2654435761u + 20260101u;
    }
    resetGame();
}

void Renderer::endGame() {
    if (campaignStage_ > 0) {
        campaignResultStars_ = 0;
        campaignResultBonus_ = 0;
        writeSave();
        audio_.play(Audio::GameOver);
        screen_ = Screen::GameOver;
        return;
    }
    int32_t &best = save_.highScores[static_cast<int>(mode_)];
    if (score_ > best) best = score_;
    if (mode_ == Mode::Challenge) {
        const int day = static_cast<int>(std::time(nullptr) / 86400);
        if (save_.dailyDay != day) {
            save_.dailyDay = day;
            save_.dailyBest = 0;
        }
        save_.dailyBest = std::max(save_.dailyBest, score_);
    }
    if (score_ > 0) {
        int slot = 0;
        while (slot < kBoardSize && save_.boardScores[slot] >= score_) ++slot;
        if (slot < kBoardSize) {
            for (int i = kBoardSize - 1; i > slot; --i) {
                save_.boardScores[i] = save_.boardScores[i - 1];
                save_.boardModes[i] = save_.boardModes[i - 1];
            }
            save_.boardScores[slot] = score_;
            save_.boardModes[slot] = static_cast<int>(mode_);
        }
    }
    writeSave();
    audio_.play(Audio::GameOver);
    screen_ = Screen::GameOver;
}

bool Renderer::contains(const FallingObject &object, float x, float y) const {
    if (!object.active) return false;
    const float dx = x - object.x, dy = y - object.y;
    const float reach = object.radius + 10.0f;
    return dx * dx + dy * dy <= reach * reach;
}

float Renderer::bossRadius() const {
    return std::max(8.0f, std::min(70.0f, std::min(width_ * .13f, std::max(8.0f, (height_ - kGroundHeight) * .10f))));
}

float Renderer::bossY() const {
    const float sky = std::max(0.0f, height_ - kGroundHeight);
    return std::max(bossRadius(), std::max(sky * .25f, std::min(160.0f + bossRadius(), sky * .55f)));
}

bool Renderer::containsBoss(float x, float y) const {
    if (campaignStage_ != kCampaignStageCount || bossHealth_ <= 0) return false;
    const float dx = x - width_ * .5f, dy = y - bossY();
    const float r = bossRadius() + 10.0f;
    return dx * dx + dy * dy <= r * r;
}

std::array<float, 4> Renderer::menuRect(int index, int count, int columns) const {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    const int rows = (count + columns - 1) / columns;
    const float left = w * .055f, right = w * .945f;
    const float gap = std::min(w * .028f, h * .014f);
    const float cardWidth = (right - left - gap * (columns - 1)) / columns;
    const float top = h * .21f, bottom = h * .91f;
    const float available = (bottom - top - gap * (rows - 1)) / rows;
    const float maxHeight = h * .19f;
    const float cardHeight = std::min(available, maxHeight);
    const int row = index / columns, column = index % columns;
    const float cardLeft = left + column * (cardWidth + gap);
    const float usedHeight = rows * cardHeight + (rows - 1) * gap;
    const float cardTop = top + std::max(0.0f, (bottom - top - usedHeight) * .5f) + row * (cardHeight + gap);
    return {cardLeft, cardTop, cardLeft + cardWidth, cardTop + cardHeight};
}

std::array<float, 4> Renderer::customizeCell(int row, int index) const {
    const float w = static_cast<float>(width_);
    const float cell = w * .15f;
    const float left = w * .075f + index * (cell + w * .025f);
    const float top = height_ * (row == 0 ? .29f : .52f);
    return {left, top, left + cell, top + cell};
}

std::array<float, 4> Renderer::pauseRect() const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    const float top = h * .012f;
    const float bottom = top + std::min(h * .07f, w * .19f);
    return {w * .835f, top, w * .97f, bottom};
}

std::array<float, 4> Renderer::resumeRect() const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    return {w * .22f, h * .52f, w * .78f, h * .60f};
}

std::array<float, 4> Renderer::adRewardRect() const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    return {w * .22f, h * .71f, w * .78f, h * .79f};
}

bool Renderer::reviveAvailable() const {
    if (screen_ != Screen::GameOver || mode_ == Mode::Party || mode_ == Mode::TwoPlayer) return false;
    return campaignStage_ <= 0 || campaignResultStars_ <= 0;
}

void Renderer::reviveFromAd() {
    lives_ = 1;
    reviveEase_ = 15.0f;
    const float count = static_cast<float>(    balloons_.size());
    int index = 0;
    for (auto &balloon : balloons_) {
        balloon.active = true;
        balloon.x = width_ * (index + 1) / (count + 1.0f);
        balloon.y = -balloon.radius - 10.0f;
        balloon.age = -2.5f * index;
        balloon.velocityY = 0.0f;
        balloon.velocityX = 0.0f;
        ++index;
    }
    addPopup("EXTRA LIFE!", width_ * .5f, height_ * .32f);
    audio_.play(Audio::PowerUp);
    lastFrameTime_ = {};
    screen_ = Screen::Playing;
}

std::array<float, 4> Renderer::pauseMenuRect() const {
    const float w = static_cast<float>(width_), h = static_cast<float>(height_);
    return {w * .22f, h * .625f, w * .78f, h * .705f};
}

void Renderer::pauseGame() {
    if (screen_ != Screen::Playing) return;
    draggingKid_ = false;
    screen_ = Screen::Paused;
}

void Renderer::activateHomeAction(int index) {
    switch (index) {
        case 0: startMode(Mode::Classic); break;
        case 1: openCampaignMap(); break;
        case 2: screen_ = Screen::ModeMenu; break;
        case 3: screen_ = Screen::Customize; break;
        case 4:
            progressionMessage_ = progression_.buildingLevel[1] == 0
                                  ? "BUILD COIN VAULT FOR DAILY" : "CLAIM YOUR DAILY REWARD";
            screen_ = Screen::SkyHub;
            break;
        case 5: screen_ = Screen::Achievements; break;
        case 6: screen_ = Screen::ProgressionMenu; break;
        case 7: screen_ = Screen::MultiplayerMenu; break;
        case 8: screen_ = Screen::Settings; break;
        case 9: screen_ = Screen::Leaderboard; break;
        default: break;
    }
}

void Renderer::handleTap(float x, float y) {
    const float w = static_cast<float>(width_);
    const float h = static_cast<float>(height_);
    auto inside = [&](const std::array<float, 4> &r) { return x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]; };
    auto choose = [&](int count, int columns) {
        for (int i = 0; i < count; ++i) if (inside(menuRect(i, count, columns))) return i;
        return -1;
    };
    if (adTimer_ > 0.0f) return;
    if (reviveAvailable() && inside(adRewardRect())) {
        audio_.play(Audio::Bounce);
        if (requestRewardedAd()) adTimer_ = 60.0f;
        else addPopup("AD NOT AVAILABLE", width_ * .5f, height_ * .3f);
        return;
    }
    if (screen_ == Screen::Paused) {
        if (inside(resumeRect())) {
            screen_ = Screen::Playing;
            lastFrameTime_ = {};
            audio_.play(Audio::Bounce);
        } else if (inside(pauseMenuRect())) {
            writeSave();
            screen_ = Screen::MainMenu;
        }
        return;
    }
    if (screen_ == Screen::GameOver) {
        const bool secondButton = x >= w * .22f && x <= w * .78f && y >= h * .59f && y <= h * .67f;
        if (campaignStage_ > 0) {
            if (secondButton) {
                openCampaignChapter((campaignStage_ - 1) / 5);
            } else {
                const bool next = campaignResultStars_ > 0 && campaignStage_ < kCampaignStageCount;
                startCampaignStage(next ? campaignStage_ + 1 : campaignStage_);
            }
            return;
        }
        if (secondButton) {
            screen_ = Screen::MainMenu;
            return;
        }
        resetGame();
        return;
    }
    if (screen_ == Screen::MainMenu) {
        handleHomeTap(x, y);
        return;
    }
    if (screen_ == Screen::ProgressionMenu || screen_ == Screen::Collection || screen_ == Screen::SkyHub) {
        handleProgressionTap(x, y);
        return;
    }
    if (screen_ == Screen::ComingSoon) {
        screen_ = comingSoonReturn_;
        return;
    }
    if (screen_ == Screen::CampaignMap || screen_ == Screen::CampaignChapter) {
        handleCampaignTap(x, y);
        return;
    }
    if (screen_ == Screen::ModeMenu) {
        if (y >= h * .88f) screen_ = Screen::MainMenu;
        else {
            for (int i = 0; i < kModeCount - 1; ++i) {
                const auto r = modeCardRect(i);
                if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) {
                    startMode(static_cast<Mode>(i));
                    break;
                }
            }
        }
        return;
    }
    if (screen_ == Screen::MultiplayerMenu) {
        const int choice = choose(2, 1);
        if (choice == 0) startMode(Mode::TwoPlayer);
        if (choice == 1) screen_ = Screen::MainMenu;
        return;
    }
    if (screen_ == Screen::Settings) {
        const int choice = choose(3, 1);
        if (choice == 0) {
            save_.soundOn = save_.soundOn ? 0 : 1;
            audio_.setEnabled(save_.soundOn != 0);
            writeSave();
        } else if (choice == 1) {
            screen_ = Screen::Theme;
        } else if (choice == 2) {
            screen_ = Screen::MainMenu;
        }
        return;
    }
    if (screen_ == Screen::OnlineUnavailable) {
        screen_ = Screen::MultiplayerMenu;
        return;
    }
    if (screen_ == Screen::Leaderboard || screen_ == Screen::Achievements) {
        screen_ = Screen::MainMenu;
        return;
    }
    if (screen_ == Screen::Customize) {
        if (x >= w * .25f && x <= w * .75f && y >= h * .82f && y <= h * .91f) {
            writeSave();
            screen_ = Screen::MainMenu;
            return;
        }
        for (int row = 0; row < 2; ++row) {
            for (int i = 0; i < 5; ++i) {
                if (!inside(customizeCell(row, i))) continue;
                uint32_t &unlocked = row == 0 ? save_.skinsUnlocked : save_.outfitsUnlocked;
                int32_t &selected = row == 0 ? save_.skin : save_.outfit;
                if (!(unlocked & (1u << i)) && save_.coins >= kItemCost) {
                    save_.coins -= kItemCost;
                    unlocked |= 1u << i;
                    audio_.play(Audio::PowerUp);
                }
                if (unlocked & (1u << i)) selected = i;
                writeSave();
            }
        }
        return;
    }
    if (screen_ != Screen::Playing) return;
    if (inside(pauseRect())) {
        pauseGame();
        audio_.play(Audio::Bounce);
        return;
    }
    if (containsBoss(x, y)) {
        if (bossPhase_ == 1 && bossHitCooldown_ <= 0.0f) {
            --bossHealth_;
            bossHitCooldown_ = .22f;
            spawnParticles(width_ * .5f, bossY(), 12, {1, .7f, .2f, 1}, 220.0f);
            addPopup(bossHealth_ == 0 ? "BOSS DOWN" : "HIT", width_ * .5f, bossY());
            audio_.play(bossHealth_ == 0 ? Audio::Cheer : Audio::Pop);
        }
        return;
    }
    for (auto &balloon : balloons_) {
        if (!contains(balloon, x, y)) continue;
        if (balloon.hitCooldown > 0.0f) break;
        onBalloonHit(balloon);
        const float lift = mode_ == Mode::Ice ? 290.0f : 360.0f + std::min(130.0f, difficulty() * 8.0f);
        balloon.velocityY = -lift;
        balloon.velocityX = std::max(-240.0f, std::min(240.0f, balloon.velocityX + nextRandom(-100.0f, 100.0f)));
        break;
    }
    updateLevel();
}

void Renderer::handleInput() {
    auto *buffer = android_app_swap_input_buffers(app_);
    if (!buffer) return;
    auto moveKid = [&](float x) {
        const float w = static_cast<float>(width_);
        if (mode_ == Mode::TwoPlayer) {
            if (x < w * .5f) kidX_ = std::max(52.0f, std::min(w * .5f - 52.0f, x));
            else secondKidX_ = std::max(w * .5f + 52.0f, std::min(w - 52.0f, x));
        } else {
            kidX_ = std::max(52.0f, std::min(w - 52.0f, x));
        }
    };
    for (int i = 0; i < buffer->motionEventsCount; ++i) {
        auto &event = buffer->motionEvents[i];
        int action = event.action & AMOTION_EVENT_ACTION_MASK;
        if (action == AMOTION_EVENT_ACTION_DOWN || action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
            int pointerIndex = (event.action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
                               AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
            auto &pointer = event.pointers[pointerIndex];
            float x = GameActivityPointerAxes_getX(&pointer);
            float y = GameActivityPointerAxes_getY(&pointer);
            const auto pause = pauseRect();
            const bool onPause = x >= pause[0] && x <= pause[2] && y >= pause[1] && y <= pause[3];
            if (screen_ == Screen::MainMenu) {
                if (action == AMOTION_EVENT_ACTION_DOWN) {
                    homeDragging_ = true;
                    homeDownX_ = homeLastX_ = x;
                    homeDownY_ = homeLastY_ = y;
                    homeDragTotal_ = 0.0f;
                    homeGesture_ = 0;
                }
            } else if (screen_ == Screen::ModeMenu && action == AMOTION_EVENT_ACTION_DOWN) {
                modeDragging_ = true;
                modeDownX_ = modeLastX_ = x;
                modeDownY_ = y;
            } else if (screen_ == Screen::Playing && onPause) {
                handleTap(x, y);
            } else if (screen_ == Screen::Playing && containsBoss(x, y)) {
                handleTap(x, y);
            } else if (screen_ == Screen::Playing && y >= height_ - kGroundHeight - 180.0f) {
                draggingKid_ = true;
                moveKid(x);
            } else if (screen_ == Screen::CampaignMap) {
                mapDragging_ = true;
                mapVelocity_ = 0.0f;
                mapDownX_ = x;
                mapDownY_ = y;
                mapLastY_ = y;
                mapDragTotal_ = 0.0f;
                mapFrameDrag_ = 0.0f;
            } else if (screen_ == Screen::Theme) {
                handleThemeTouch(x, y, true);
            } else {
                handleTap(x, y);
            }
        } else if (action == AMOTION_EVENT_ACTION_MOVE && screen_ == Screen::Theme && themeStrip_ >= 0) {
            handleThemeTouch(GameActivityPointerAxes_getX(&event.pointers[0]),
                             GameActivityPointerAxes_getY(&event.pointers[0]), false);
        } else if (action == AMOTION_EVENT_ACTION_MOVE && homeDragging_ && screen_ == Screen::MainMenu) {
            const float x = GameActivityPointerAxes_getX(&event.pointers[0]);
            const float y = GameActivityPointerAxes_getY(&event.pointers[0]);
            const float dx = x - homeDownX_, dy = y - homeDownY_;
            const float contentY = (homeDownY_ + homeScroll_) / height_;
            homeDragTotal_ = std::max(homeDragTotal_, std::sqrt(dx * dx + dy * dy));
            if (homeGesture_ == 0 && homeDragTotal_ > width_ * .02f) {
                if (std::fabs(dx) > std::fabs(dy) && homeDownY_ > height_ * .105f &&
                    homeDownY_ < height_ * .90f) {
                    if (contentY >= .80f && contentY <= .95f) homeGesture_ = 3;
                    else if (contentY >= 1.16f && contentY <= 1.31f) homeGesture_ = 4;
                    else homeGesture_ = 1;
                } else {
                    homeGesture_ = 1;
                }
            }
            if (homeGesture_ == 1 && homeDownY_ > height_ * .105f && homeDownY_ < height_ * .90f)
                homeScroll_ = std::max(0.0f, std::min(homeContentHeight() - height_ * .90f,
                                                     homeScroll_ + homeLastY_ - y));
            homeLastX_ = x;
            homeLastY_ = y;
        } else if (action == AMOTION_EVENT_ACTION_MOVE && modeDragging_ && screen_ == Screen::ModeMenu) {
            modeLastX_ = GameActivityPointerAxes_getX(&event.pointers[0]);
        } else if (action == AMOTION_EVENT_ACTION_MOVE && draggingKid_ && screen_ == Screen::Playing) {
            moveKid(GameActivityPointerAxes_getX(&event.pointers[0]));
        } else if (action == AMOTION_EVENT_ACTION_MOVE && mapDragging_ && screen_ == Screen::CampaignMap) {
            const float y = GameActivityPointerAxes_getY(&event.pointers[0]);
            mapFrameDrag_ += y - mapLastY_;
            mapDragTotal_ += std::fabs(y - mapLastY_);
            mapLastY_ = y;
        } else if (action == AMOTION_EVENT_ACTION_UP ||
                   action == AMOTION_EVENT_ACTION_POINTER_UP ||
                   action == AMOTION_EVENT_ACTION_CANCEL) {
            draggingKid_ = false;
            if (themeStrip_ >= 0) {
                themeStrip_ = -1;
                writeTheme();
            }
            if (modeDragging_ && (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL)) {
                modeDragging_ = false;
                if (action != AMOTION_EVENT_ACTION_CANCEL && screen_ == Screen::ModeMenu) {
                    const float dx = modeLastX_ - modeDownX_;
                    if (std::fabs(dx) < width_ * .02f) {
                        handleTap(modeDownX_, modeDownY_);
                    }
                }
            }
            if (homeDragging_ && (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL)) {
                homeDragging_ = false;
                if (action != AMOTION_EVENT_ACTION_CANCEL && screen_ == Screen::MainMenu) {
                    if (homeDragTotal_ < width_ * .02f) {
                        handleHomeTap(homeDownX_, homeDownY_);
                    } else if (std::fabs(homeLastX_ - homeDownX_) > width_ * .08f) {
                        const int delta = homeLastX_ < homeDownX_ ? 1 : -1;
                        if (homeGesture_ == 3) homeModeIndex_ = std::max(0, std::min(5, homeModeIndex_ + delta));
                        if (homeGesture_ == 4) homeCollectionIndex_ = std::max(0, std::min(159, homeCollectionIndex_ + delta));
                    }
                }
            }
            if (mapDragging_) {
                mapDragging_ = false;
                if (mapDragTotal_ < 24.0f && screen_ == Screen::CampaignMap) {
                    mapVelocity_ = 0.0f;
                    handleTap(mapDownX_, mapDownY_);
                }
            }
        }
    }
    android_app_clear_motion_events(buffer);
    android_app_clear_key_events(buffer);
}
