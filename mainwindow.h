#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QResizeEvent>
#include <QTimer>
#include <QVector>
#include <QPoint>
#include <QRect>
#include <QColor>
#include <QRandomGenerator>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QStringList>
#include <QString>
#include <algorithm>
#include <cmath>

namespace Ui {
class MainWindow;
}

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    struct LevelTheme
    {
        QString name;
        QString subtitle;
        QColor skyTop;
        QColor skyBottom;
        QColor cloudShadow;
        QColor cloudBody;
        QColor cloudHighlight;
        QColor rainColor;
        QColor rainCore;
        QColor terrainSurface;
        QColor terrainEarth;
        QColor terrainHighlight;
        QColor fluidColor;
        QColor fluidSurface;
        QColor sceneryColor;
        QString bgmFile;
    };

    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    void toggleFullScreen();
    void completeLevel();
    LevelTheme getLevelTheme(int level) const;

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void gameLoop();
    void on_startButton_clicked();
    void on_restartButton_clicked();
    void on_exitButton_clicked();
    void on_fullscreenButton_clicked();

private:
    enum GameState
    {
        START_SCREEN,
        PLAYING,
        LEVEL_CLEARED,
        VICTORY_SCREEN,
        GAME_OVER
    };

    enum DifficultySetting
    {
        DIFF_TRINITY = 0,
        DIFF_SMILING_BUDDHA,
        DIFF_LITTLE_BOY,
        DIFF_FAT_MAN,
        DIFF_SHAKTI,
        DIFF_CASTLE_BRAVO,
        DIFF_TSAR_BOMBA
    };

    enum GameMode
    {
        MODE_SURVIVAL = 0,
        MODE_IRONMAN,
        MODE_PEACEFUL,
        MODE_ENDLESS
    };

    enum AllyKind
    {
        ALLY_CYBER_DRONE = 0,
        ALLY_MEDIC_BOT,
        ALLY_AEGIS_DRONE
    };

    struct CharacterProfile
    {
        QString name;
        QString role;
        int unlockScore = 0;
        int initialHealth = 4;
        double speed = 5.0;
        double jumpPower = 12.0;
        int initialShieldSec = 0;
        double toxicPoolSec = 2.5;
        QColor suitColor;
        QColor trimColor;
        QColor visorColor;
    };

    enum PowerType
    {
        STAR,            // Uranium Fuel Rod
        APPLE,           // Survival Rations
        UMBRELLA,        // Short Lead Parasol
        BIG_UMBRELLA,    // Medium Hazmat Canopy
        LARGE_UMBRELLA,  // Heavy Radiation Dome
        HEALTH_POWER,    // Rad-Medkit
        SPEED_BOOST,     // Adrenaline Shot
        SHIELD_POWER,    // Radiation Energy Shield
        JUMP_BOOST,      // Exo-Pneumatic Legs
        MAGNET_POWER,    // Scavenger Magnet
        SLOW_RAIN,       // Neutralizing Decontaminant
        DOUBLE_SCORE,    // 2X Scavenge Multiplier
        ROBOT_PET,       // Cyber-Drone Friendly Robot Companion!
        MEDIC_PET,       // Medic-Bot Companion (heals periodically)
        AEGIS_PET,       // Aegis-Drone Companion (absorbs hazard hit)
        LANTERN_POWER    // Repulsion Lantern (repels enemies away)
    };

    enum TerrainType { PLATFORM, CRACKED_PLATFORM, SPRING, SPIKES, WATER, PIT, LADDER, SNAKE, TEMP_SHELTER, ILLUSION_SHELTER };

    struct TerrainFeature
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
        TerrainType type = PLATFORM;
    };

    struct Raindrop
    {
        double x = 0;
        double y = 0;
        double speed = 3;
        int length = 14;
        int radius = 2;
        bool active = true;
    };

    struct AcidSplash
    {
        int x = 0;
        int y = 0;
        int framesLeft = 6;
        QColor color = QColor(180, 255, 80);
    };

    enum EnemyKind { ROAMING_ENEMY, BOUNCING_ENEMY, FLYING_ENEMY, SPITTER_ENEMY, BRUTE_ENEMY, WISP_ENEMY };

    struct Enemy
    {
        double x = 0, y = 0, vx = 1.0, vy = 0;
        int width = 36, height = 44;
        int phase = 0;
        int hp = 1;
        int shootCooldown = 0;
        EnemyKind kind = ROAMING_ENEMY;
        bool active = true;
    };

    struct Collectible
    {
        double x = 0;
        double y = 0;
        double speed = 2;
        PowerType type = STAR;
        bool active = true;
        int phase = 0;
    };

    struct RobotLaser
    {
        double x = 0, y = 0;
        double vx = 0, vy = 0;
        int framesLeft = 35;
        bool active = true;
    };

    struct RobotPet
    {
        double x = 0;
        double y = 0;
        int activeFrames = 0; // 1800 frames = 30 seconds!
        int shootCooldown = 0;
        int phase = 0;
        AllyKind kind = ALLY_CYBER_DRONE;
        bool active = false;
    };

    struct Player
    {
        double x = 0;
        double y = 0;
        int width = 38;
        int height = 48;
        double normalSpeed = 5.0;
        double currentSpeed = 5.0;
        double jumpPower = 12.0;
        int health = 4;
        int maxHealth = 4;
        int toxicPoolFrames = 150;
        int maxToxicPoolFrames = 150;
        int invulnerableFrames = 0;
        int umbrellaTier = 0; // 0=none, 1=Short, 2=Medium, 3=Large
        int umbrellaFrames = 0;
        int bigUmbrellaFrames = 0;
        int speedBoostFrames = 0;
        int shieldFrames = 0;
        int jumpBoostFrames = 0;
        int magnetFrames = 0;
        int slowRainFrames = 0;
        int doubleScoreFrames = 0;
        int lanternFrames = 0;
        double velocityX = 0.0;
        double velocityY = 0.0;
        bool facingRight = true;
        bool grounded = false;
        bool swimming = false;
        bool fallingIntoPit = false;
        int hazardCooldownFrames = 0;
        int stompGraceFrames = 0;
    };

    Ui::MainWindow *ui;

    // ---------------- Raster framebuffer & Camera ----------------
    QImage frameBuffer;
    int canvasWidth = 900;
    int canvasHeight = 600;
    int cameraOffsetX = 0;
    int cameraOffsetY = 0;
    int cameraOffset = 0;
    double cameraSmoothX = 0.0;
    double cameraSmoothY = 0.0;
    double previousPlayerY = 0.0;
    int worldWidth = 6200;
    int worldHeight = 1800;

    // ---------------- Game state ----------------
    GameState gameState = START_SCREEN;
    DifficultySetting currentDifficulty = DIFF_LITTLE_BOY;
    GameMode currentMode = MODE_SURVIVAL;
    int selectedCharacterIndex = 0;
    int highScore = 0;
    struct SaveSlot
    {
        bool occupied = false;
        int checkpointLevel = 1;
        int score = 0;
        int totalRunFrames = 0;
        int characterIndex = 0;
        int difficulty = 0;
        int mode = 0;
    };

    SaveSlot saveSlots[4];
    int activeSaveSlot = 0;
    QVector<int> revealedSnakeIndices;
    QVector<int> consumedShelterIndices;
    QVector<int> brokenPlatformIndices;
    QRect menuSlotRects[4];
    QRect menuHelpRect;
    QRect menuForgetRect;
    bool showHelpOverlay = false;
    QRect levelCharPrevRect, levelCharNextRect;

    bool endlessActive = false;
    int openDropdown = 0; // 0=none, 1=character, 2=difficulty, 3=mode
    QRect menuCharPrevRect, menuCharNextRect, menuCharDropRect;
    QRect menuDiffPrevRect, menuDiffNextRect, menuDiffDropRect;
    QRect menuModeRect, menuDeployRect;
    QVector<QRect> dropdownItemRects;
    QRect victoryEndlessRect, victoryMenuRect;
    QVector<TerrainFeature> cachedTerrain;
    QVector<RobotLaser> enemyProjectiles;
    Player player;
    RobotPet robot;
    QVector<RobotLaser> robotLasers;
    QVector<Raindrop> raindrops;
    QVector<AcidSplash> acidSplashes;
    QVector<Collectible> collectibles;
    QVector<Enemy> enemies;
    int enemySpawnCounter = 0;

    bool moveLeft = false;
    bool moveRight = false;
    bool moveUp = false;
    bool moveDown = false;
    bool jumpQueued = false;
    int jumpBufferFrames = 0;
    int coyoteFrames = 0;
    bool pauseGame = false;
    int lightningCountdown = 99999;
    int lightningWarningFrames = 0;
    int lightningStrikeFrames = 0;
    int lightningX = 0;

    int score = 0;
    int survivalFrames = 0;
    int levelFrames = 0;
    int totalRunFrames = 0;
    bool newHighScoreNotified = false;
    int newHighScoreBannerFrames = 0;
    int currentLevel = 1;
    int difficultyLevel = 1;
    int levelBannerFrames = 0;
    int rainSpawnCounter = 0;
    int collectibleSpawnCounter = 0;
    int cloudOffset = 0;
    int flashFrames = 0;

    QTimer *gameTimer = nullptr;

    // ---------------- Audio ----------------
    QString audioDirectory;
    QMediaPlayer *musicPlayer = nullptr;
    QAudioOutput *musicOutput = nullptr;
    QMediaPlayer *thunderPlayer = nullptr;
    QAudioOutput *thunderOutput = nullptr;
    QMediaPlayer *hurtPlayer = nullptr;
    QAudioOutput *hurtOutput = nullptr;
    QMediaPlayer *lifeUpPlayer = nullptr;
    QAudioOutput *lifeUpOutput = nullptr;
    QMediaPlayer *stompPlayer = nullptr;
    QAudioOutput *stompOutput = nullptr;
    QMediaPlayer *splashPlayer = nullptr;
    QAudioOutput *splashOutput = nullptr;
    QMediaPlayer *checkpointPlayer = nullptr;
    QAudioOutput *checkpointOutput = nullptr;
    QMediaPlayer *acidPlayer = nullptr;
    QAudioOutput *acidOutput = nullptr;
    QMediaPlayer *zombiePlayer = nullptr;
    QAudioOutput *zombieOutput = nullptr;
    QMediaPlayer *airlockPlayer = nullptr;
    QAudioOutput *airlockOutput = nullptr;
    QMediaPlayer *laserPlayer = nullptr;
    QAudioOutput *laserOutput = nullptr;
    QMediaPlayer *springPlayer = nullptr;
    QAudioOutput *springOutput = nullptr;
    QMediaPlayer *crackPlayer = nullptr;
    QAudioOutput *crackOutput = nullptr;
    QMediaPlayer *snakePlayer = nullptr;
    QAudioOutput *snakeOutput = nullptr;
    QMediaPlayer *powerupPlayer = nullptr;
    QAudioOutput *powerupOutput = nullptr;

    void initializeAudio();
    void playEffect(QMediaPlayer *player);
    QMediaPlayer *createAudioPlayer(const QString &fileName, QAudioOutput *&output, float volume);
    void setGameplayMusicActive(bool active);
    void playBGMForLevel(int level);

    // ---------------- Game constants ----------------
    static constexpr int MAX_HEALTH = 6;
    static constexpr int FPS = 60;

    // ---------------- Game control & Levels ----------------
    void startGame();
    void restartGame();
    void endGame();
    void loadLevel(int level);
    void checkLevelExit();
    QRect shelterExitRect() const;
    void updateLayoutForWindowSize();
    void generateLevelTerrain(int level);
    QVector<CharacterProfile> characterProfiles() const;
    QString difficultyName(DifficultySetting diff) const;
    double difficultyMultiplier() const;
    QString modeName(GameMode mode) const;
    void loadSaveData();
    void saveHighScore();
    void saveCheckpoint(int level);
    void loadFromSlot(int slot);
    void clearSlot(int slot);
    void drawVictoryScreen();
    void drawLevelClearedScreen();

    void updateGame();
    void updatePlayer();
    void updateRobot();
    void updateTerrainHazards();
    void updateLightning();
    void updateRaindrops();
    void updateAcidSplashes();
    void updateCollectibles();
    void updateEnemies();
    void spawnEnemy();
    void spawnRaindrop();
    void spawnCollectible();
    void checkCollisions();
    void updateDifficulty();
    void updatePowerTimers();
    void applyCollectible(Collectible &item);

    // ---------------- Raster rendering ----------------
    void renderScene();
    void clearFrame(const QColor &color);
    void presentFrame();
    void drawBackground();
    void drawTerrain();
    void drawExitShelter();
    void drawLightningStrike();
    void drawRain();
    void drawRaindropTeardrop(int cx, int cy, int radius, int length, const QColor &color, const QColor &coreColor);
    void drawAcidSplashes();
    void drawCollectibles();
    void drawEnemies();
    void drawPlayer();
    void drawRobotPet();
    void drawRobotLasers();
    void drawPlayerUmbrella(int cx, int topY, int tier);
    void drawZombieShambler(int x, int y, int w, int h, bool facingRight, int phase);
    void drawZombieGhoul(int x, int y, int w, int h, bool facingRight, double vy);
    void drawZombieFlying(int x, int y, int w, int h, bool facingRight, int phase);
    void drawFuelRod(int cx, int cy, int size);
    void drawRations(int cx, int cy, int size);
    void drawMedkit(int cx, int cy, int size);
    void drawRobotPickup(int cx, int cy, int size);
    void drawHUD();
    void drawStartScreen();
    void drawGameOverScreen();
    void drawLevelBanner();
    void drawInstructions();

    // Raster primitives / algorithms
    void turnOnPixel(int x, int y, const QColor &color);
    void drawLine(int x1, int y1, int x2, int y2, const QColor &color);
    void drawCircle(int xc, int yc, int radius, const QColor &color);
    void fillCircle(int xc, int yc, int radius, const QColor &color);
    void drawEllipse(int xc, int yc, int rx, int ry, const QColor &color);
    void fillEllipse(int xc, int yc, int rx, int ry, const QColor &color);
    void drawPolygon(const QVector<QPoint> &points, const QColor &color);
    void fillPolygon(const QVector<QPoint> &points, const QColor &color);
    void drawThickLine(int x1, int y1, int x2, int y2, int thickness, const QColor &color);
    void drawStar(int cx, int cy, int outerRadius, int innerRadius, const QColor &color);
    void drawApple(int cx, int cy, int radius);
    void drawUmbrella(int cx, int cy, int radius, const QColor &color, int tier = 1);
    void drawHeart(int cx, int cy, int size, const QColor &color, bool filled = true);
    void drawLightning(int cx, int cy, int size, const QColor &color);
    void drawShield(int cx, int cy, int size, const QColor &color);

    // Simple 5x7 bitmap font. Text is rasterized into the framebuffer.
    void drawChar(int x, int y, char c, int scale, const QColor &color);
    void drawText(int x, int y, const QString &text, int scale, const QColor &color, int spacing = 1);
    int textWidth(const QString &text, int scale, int spacing = 1) const;
    const QVector<QString> &glyph(char c) const;

    // ---------------- Collision / boundaries ----------------
    QRect playerRect() const;
    QRect raindropRect(const Raindrop &drop) const;
    QRect collectibleRect(const Collectible &item) const;
    void clampPlayerToScreen();
    bool protectedFromRain() const;
    int groundY() const;
    int groundSurfaceY(double worldX) const;
    bool isSolidGroundAt(double worldX) const;
    int waterSurfaceY() const;
    bool shelteredByTree() const;
    bool shelteredByPlatform() const;
    bool nearTree(double worldX) const;
    QVector<TerrainFeature> terrainLayout() const;
    bool isWaterAt(double x) const;
    bool isPitAt(double x) const;
    bool isLadderAt(double x, double y) const;

    // ---------------- Utility ----------------
    int randomInt(int minValue, int maxValue) const;
    double randomDouble(double minValue, double maxValue) const;
    QColor powerColor(PowerType type) const;
    QString powerName(PowerType type) const;
    void updateStatusLabels();
};

#endif // MAINWINDOW_H
