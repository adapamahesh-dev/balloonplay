#ifndef BALLOONPLAY_RENDERER_H
#define BALLOONPLAY_RENDERER_H

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <array>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include "Audio.h"
#include "Progression.h"

struct android_app;

constexpr float kGroundHeight = 264.0f;
constexpr float kPi = 3.14159265f;
constexpr float kKidScale = 1.5f;
constexpr int kModeCount = 12;
constexpr int kBalloonTypes = 10;
constexpr int kObstacleTypes = 10;
constexpr int kPowerUpTypes = 9;
constexpr int kEnvironments = 10;
constexpr int kAchievementCount = 9;
constexpr int kBoardSize = 10;
constexpr int kMaxBalloons = 12;
constexpr int kItemCost = 60;
constexpr int kCampaignStageCount = 100;
constexpr int kCampaignWorldCount = 20;
constexpr int kWeatherCount = 8;

class Renderer {
public:
    explicit Renderer(android_app *app);
    ~Renderer();

    void handleInput();
    void render();
    void pauseGame();

private:
    struct Vertex {
        float x;
        float y;
        float r;
        float g;
        float b;
        float a;
        float u = 0.0f;
        float v = 0.0f;
        float textured = 0.0f;
    };

    struct Color {
        float r;
        float g;
        float b;
        float a = 1.0f;
    };

    enum class Screen {
        MainMenu,
        ModeMenu,
        MultiplayerMenu,
        OnlineUnavailable,
        Settings,
        Theme,
        Leaderboard,
        Achievements,
        Customize,
        ProgressionMenu,
        ComingSoon,
        Collection,
        SkyHub,
        CampaignMap,
        CampaignChapter,
        Playing,
        Paused,
        GameOver
    };

    enum class Mode {
        Classic,
        Speed,
        Bomb,
        Ice,
        CoinRush,
        Challenge,
        Survival,
        Chaos,
        Weather,
        Night,
        Party,
        TwoPlayer
    };

    struct FallingObject {
        float x = 0.0f;
        float y = 0.0f;
        float radius = 20.0f;
        float velocityX = 0.0f;
        float velocityY = 0.0f;
        bool active = false;
        int type = 0;
        bool shield = false;
        float age = 0.0f;
        float hitCooldown = 0.0f;
    };

    struct Obstacle {
        int kind = 0;
        float x = 0.0f;
        float y = 0.0f;
        float baseY = 0.0f;
        float radius = 30.0f;
        float velocityX = 0.0f;
        float velocityY = 0.0f;
        float age = 0.0f;
        float cooldown = 0.0f;
        bool active = false;
    };

    struct Particle {
        float x, y, vx, vy, life, maxLife, size;
        Color color;
    };

    struct Popup {
        char text[16];
        float x, y, life;
    };

    struct SaveData {
        uint32_t version = 2;
        int32_t highScores[kModeCount] = {};
        int32_t coins = 0;
        uint32_t skinsUnlocked = 1;
        uint32_t outfitsUnlocked = 1;
        int32_t skin = 0;
        int32_t outfit = 0;
        uint32_t achievements = 0;
        int32_t dailyDay = 0;
        int32_t dailyBest = 0;
        int32_t boardScores[kBoardSize] = {};
        int32_t boardModes[kBoardSize] = {};
        int32_t soundOn = 1;
        uint32_t campaignUnlocked = 1;
        uint32_t campaignStars[kCampaignStageCount] = {};
        int32_t campaignBestScores[kCampaignStageCount] = {};
        int32_t campaignXP = 0;
        uint32_t campaignWorldRewards = 0;
        int32_t campaignFinalTrophy = 0;
        int32_t campaignLivesLost = 0;
        uint32_t campaignWorldsCompleted = 0;
    };

    void initRenderer();
    void initGlyphAtlas();
    void updateRenderArea();
    void resetGame();
    void updateGame(float deltaSeconds);
    void updateLevel();
    void updateObstacles(float dt);
    void updateParticles(float dt);
    void updatePowerUps(float dt, float groundTop);
    void autoMoveKids(float dt);
    void loadSave();
    void writeSave() const;
    void checkAchievements();
    void drawScene();
    void drawEnvironment(int environment, float w, float h, float groundTop);
    void drawCampaignEnvironment(float w, float h, float groundTop, int chapter = -1);
    void drawBalloon(const FallingObject &balloon, int index);
    void drawObstacle(const Obstacle &obstacle);
    void drawKid(float kidX, Color shirt, float hitAnimationSeconds, int character);
    void drawCharacter(float cx, float feet, float scale, Color shirt, float armRaise, int character);
    void drawMenu(const char *title, const char *subtitle, const char *const *names,
                  const char *const *descriptions, int count, int columns, bool showBest);
    void drawListScreen(const char *title);
    void drawMenuBackground();
    void drawUiCard(float left, float top, float right, float bottom, Color fill);
    void drawUiHeader(const char *title, float top, float bottom);
    void drawModeMenu();
    std::array<float, 4> modeCardRect(int index) const;
    void drawThemeScreen();
    void handleThemeTouch(float x, float y, bool press);
    void loadTheme();
    void writeTheme() const;
    static Color hsvColor(float h, float s, float v);
    Color themeColor(float toWhite, float scale) const;
    std::array<float, 4> themeStripRect(int strip) const;
    std::array<float, 4> themePresetRect(int index) const;
    std::array<float, 4> themeButtonRect(int index) const;
    void drawHomeScreen();
    void handleHomeTap(float x, float y);
    float homeContentHeight() const;
    std::array<float, 4> homeRect(int index) const;
    void activateHomeAction(int index);
    void drawCustomize();
    void drawProgressionMenu();
    void drawCollection();
    void drawSkyHub();
    void handleProgressionTap(float x, float y);
    void drawCampaignMap();
    void drawCampaignChapter();
    void openCampaignChapter(int chapter);
    bool campaignChapterUnlocked(int chapter) const;
    void startCampaignStage(int stage);
    void finishCampaignStage();
    void openCampaignMap();
    void updateCampaignMap(float dt);
    void handleCampaignTap(float x, float y);
    void addStar(float cx, float cy, float radius, Color color);
    static int campaignGoal(int stage);
    static const char *campaignWorldName(int stage);
    void flush();
    void addRect(float left, float top, float right, float bottom, Color color);
    void addRoundedRect(float left, float top, float right, float bottom, float radius, Color color);
    void addTriangle(float x1, float y1, float x2, float y2, float x3, float y3, Color color);
    void addCircle(float centerX, float centerY, float radius, Color color, int segments = 24);
    void addText(const char *text, float x, float y, float scale, Color color);
    void addBoldText(const char *text, float x, float y, float scale, Color color);
    void addGlyph(char character, float x, float y, float scale, Color color);
    void handleTap(float x, float y);
    void startMode(Mode mode);
    void spawnHazard();
    void spawnBonus();
    void spawnObstacle();
    void spawnPowerUp();
    void spawnParticles(float x, float y, int count, Color color, float speed);
    void spawnConfetti(int count);
    void addPopup(const char *text, float x, float y);
    void awardScore(int base, float x, float y);
    void onBalloonHit(FallingObject &balloon);
    void activatePowerUp(int kind);
    void endGame();
    void gainCoins(int amount);
    int pickBalloonType();
    FallingObject makeBalloon(float x, float y, int type);
    bool contains(const FallingObject &object, float x, float y) const;
    bool containsBoss(float x, float y) const;
    float bossRadius() const;
    float bossY() const;
    float difficulty() const;
    float powerTime(int kind) const { return powerTimers_[kind]; }
    std::array<float, 4> menuRect(int index, int count, int columns) const;
    std::array<float, 4> customizeCell(int row, int index) const;
    std::array<float, 4> pauseRect() const;
    std::array<float, 4> resumeRect() const;
    std::array<float, 4> pauseMenuRect() const;
    std::array<float, 4> adRewardRect() const;
    bool reviveAvailable() const;
    void reviveFromAd();
    bool requestRewardedAd();
    float nextRandom(float minimum, float maximum);
    int playerFor(float x) const;

    android_app *app_;
    Audio audio_;
    EGLDisplay display_ = EGL_NO_DISPLAY;
    EGLSurface surface_ = EGL_NO_SURFACE;
    EGLContext context_ = EGL_NO_CONTEXT;
    EGLint width_ = 0;
    EGLint height_ = 0;
    GLuint program_ = 0;
    GLint positionAttribute_ = -1;
    GLint colorAttribute_ = -1;
    GLint resolutionUniform_ = -1;
    GLint texCoordAttribute_ = -1;
    GLint texturedAttribute_ = -1;
    GLint atlasUniform_ = -1;
    GLuint glyphAtlas_ = 0;
    std::array<float, 95> glyphWidths_ = {};
    std::vector<Vertex> vertices_;

    std::vector<FallingObject> balloons_;
    std::vector<Obstacle> obstacles_;
    std::vector<Particle> particles_;
    std::vector<Popup> popups_;
    FallingObject hazard_;
    FallingObject bonus_;
    FallingObject powerUp_;
    int powerUpKind_ = 0;
    float powerTimers_[kPowerUpTypes] = {};
    int lives_ = 0;
    float adTimer_ = 0.0f;
    int combo_ = 0;
    float frenzyTime_ = 0.0f;
    int pendingComboDrops_ = 0;
    bool pendingCloneDrop_ = false;
    float legendaryMessageTime_ = 0.0f;
    bool legendaryWon_ = false;
    int powerUpsCollected_ = 0;
    float kidX_ = 0.0f;
    float secondKidX_ = 0.0f;
    float kidHitAnimationSeconds_ = 0.0f;
    float secondKidHitAnimationSeconds_ = 0.0f;
    float cloneX_ = 0.0f;
    float cloneHitAnimationSeconds_ = 0.0f;
    float elapsedSeconds_ = 0.0f;
    std::chrono::steady_clock::time_point lastFrameTime_{};
    float nextHazardAt_ = 5.0f;
    float nextBonusAt_ = 8.0f;
    float nextObstacleAt_ = 6.0f;
    float nextPowerUpAt_ = 14.0f;
    float weatherTimer_ = 0.0f;
    int weather_ = 0;
    float windX_ = 0.0f;
    float lightning_ = 0.0f;
    int bossHealth_ = 0;
    int bossAttack_ = 0;
    int bossPhase_ = 0;
    float bossPhaseTime_ = 0.0f;
    float bossTargetX_ = 0.0f;
    float bossHitCooldown_ = 0.0f;
    unsigned int randomState_ = 73129;
    int campaignStage_ = 0;
    int campaignChapter_ = 0;
    int campaignHighestUnlocked_ = 1;
    int campaignMisses_ = 0;
    int campaignPopCount_ = 0;
    int campaignCoinCount_ = 0;
    int campaignMaxCombo_ = 0;
    float mapTime_ = 0.0f;
    float mapCam_ = 0.0f;
    float mapVelocity_ = 0.0f;
    float mapFrameDrag_ = 0.0f;
    float mapDownX_ = 0.0f;
    float mapDownY_ = 0.0f;
    float mapLastY_ = 0.0f;
    float mapDragTotal_ = 0.0f;
    bool mapDragging_ = false;
    int campaignResultStars_ = 0;
    int campaignResultBonus_ = 0;
    int score_ = 0;
    float reviveEase_ = 0.0f;
    int level_ = 1;
    int playerOneScore_ = 0;
    int playerTwoScore_ = 0;
    int sessionCoins_ = 0;
    SaveData save_;
    progression::State progression_;
    int collectionPage_ = 0;
    std::string progressionMessage_;
    bool saveWritable_ = true;
    std::string savePath_;
    std::string legacyPath_;
    std::string themePath_;
    bool themeOn_ = false;
    float themeHue_ = .55f, themeSat_ = .45f, themeVal_ = 1.0f;
    int themeStrip_ = -1;
    Screen screen_ = Screen::MainMenu;
    Screen comingSoonReturn_ = Screen::MainMenu;
    bool modeDragging_ = false;
    float modeDownX_ = 0.0f, modeDownY_ = 0.0f, modeLastX_ = 0.0f;
    Screen animationScreen_ = Screen::MainMenu;
    float screenAnimationTime_ = 0.0f;
    float homeTapTime_ = 0.0f;
    int homeTapIndex_ = -1;
    float homeScroll_ = 0.0f;
    float homeDownX_ = 0.0f, homeDownY_ = 0.0f, homeLastY_ = 0.0f,
          homeLastX_ = 0.0f, homeDragTotal_ = 0.0f;
    bool homeDragging_ = false;
    int homeGesture_ = 0;
    int homeModeIndex_ = 0, homeCollectionIndex_ = 0;
    Mode mode_ = Mode::Classic;
    bool draggingKid_ = false;
};

#endif
