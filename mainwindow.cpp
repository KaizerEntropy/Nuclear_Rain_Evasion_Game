#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "my_label.h"

#include <QPainter>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QSettings>

MainWindow::MainWindow(QWidget *parent) :
    QMainWindow(parent),
    ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    loadSaveData();
    initializeAudio();

    setWindowTitle("Nuclear Raindrop Evasion - Raster Graphics");
    setFocusPolicy(Qt::StrongFocus);
    ui->frame->setAttribute(Qt::WA_TransparentForMouseEvents, true);

    canvasWidth = ui->frame->width();
    canvasHeight = ui->frame->height();

    frameBuffer = QImage(canvasWidth, canvasHeight, QImage::Format_RGB32);
    clearFrame(QColor(10, 20, 12));

    gameTimer = new QTimer(this);
    gameTimer->setInterval(1000 / FPS);
    connect(gameTimer, &QTimer::timeout, this, &MainWindow::gameLoop);

    ui->restartButton->show();
    ui->exitButton->show();
    ui->startButton->show();

    updateLayoutForWindowSize();
    updateStatusLabels();
    renderScene();
    setFocus();
}

MainWindow::~MainWindow()
{
    if (gameTimer)
        gameTimer->stop();
    if (musicPlayer) musicPlayer->stop();
    delete ui;
}

// ============================================================
// FULLSCREEN & DYNAMIC RESIZING
// ============================================================

void MainWindow::toggleFullScreen()
{
    if (isFullScreen())
    {
        showNormal();
        ui->fullscreenButton->setText("FULLSCREEN (F11)");
    }
    else
    {
        showFullScreen();
        ui->fullscreenButton->setText("WINDOWED (F11)");
    }
    updateLayoutForWindowSize();
}

void MainWindow::on_fullscreenButton_clicked()
{
    toggleFullScreen();
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateLayoutForWindowSize();
}

void MainWindow::updateLayoutForWindowSize()
{
    if (!centralWidget() || !ui || !ui->frame || !ui->sidePanel) return;

    const int windowW = centralWidget()->width();
    const int windowH = centralWidget()->height();

    if (isFullScreen())
    {
        // TRUE FULLSCREEN: Entire screen is strictly the game canvas!
        // Hide Qt sidebar, menu bar, status bar, and toolbar
        if (menuBar()) menuBar()->hide();
        if (statusBar()) statusBar()->hide();
        for (QToolBar *tb : findChildren<QToolBar*>())
            tb->hide();
        ui->sidePanel->hide();
        if (ui->statusLabel)
            ui->statusLabel->hide();

        ui->frame->setGeometry(0, 0, windowW, windowH);
        canvasWidth = windowW;
        canvasHeight = windowH;
    }
    else
    {
        // Windowed Mode: Show sidePanel and restore Qt bars
        if (menuBar()) menuBar()->show();
        if (statusBar()) statusBar()->show();
        for (QToolBar *tb : findChildren<QToolBar*>())
            tb->show();
        ui->sidePanel->show();
        if (ui->statusLabel)
            ui->statusLabel->show();

        const int sidePanelWidth = 275;
        const int margin = 8;
        int newCanvasW = windowW - sidePanelWidth - margin * 3;
        int newCanvasH = windowH - margin * 2;
        if (newCanvasW < 400) newCanvasW = 400;
        if (newCanvasH < 300) newCanvasH = 300;

        ui->frame->setGeometry(margin, margin, newCanvasW, newCanvasH);
        ui->sidePanel->setGeometry(windowW - sidePanelWidth - margin, margin, sidePanelWidth, newCanvasH);

        canvasWidth = newCanvasW;
        canvasHeight = newCanvasH;
    }

    frameBuffer = QImage(canvasWidth, canvasHeight, QImage::Format_RGB32);
    renderScene();
}

// ============================================================
// SAVE DATA, DIFFICULTIES, MODES & 7 CHARACTERS
// ============================================================

void MainWindow::loadSaveData()
{
    QSettings settings("CG_Lab", "NuclearRaindropEvasion");
    highScore = settings.value("highScore", 0).toInt();
    selectedCharacterIndex = settings.value("selectedCharacter", 0).toInt();
    for (int i = 0; i < 4; ++i)
    {
        const QString p = QString("slot%1/").arg(i);
        saveSlots[i].occupied = settings.value(p + "occupied", false).toBool();
        saveSlots[i].checkpointLevel = settings.value(p + "level", 1).toInt();
        saveSlots[i].score = settings.value(p + "score", 0).toInt();
        saveSlots[i].totalRunFrames = settings.value(p + "frames", 0).toInt();
        saveSlots[i].characterIndex = settings.value(p + "char", 0).toInt();
        saveSlots[i].difficulty = settings.value(p + "diff", 0).toInt();
        saveSlots[i].mode = settings.value(p + "mode", 0).toInt();
    }
    const QVector<CharacterProfile> chars = characterProfiles();
    if (selectedCharacterIndex < 0 || selectedCharacterIndex >= chars.size() ||
        (currentMode != MODE_PEACEFUL && highScore < chars[selectedCharacterIndex].unlockScore))
    {
        selectedCharacterIndex = 0;
    }
}

void MainWindow::saveCheckpoint(int level)
{
    if (currentMode == MODE_IRONMAN) return; // Ironman has no savepoints!
    SaveSlot &s = saveSlots[activeSaveSlot];
    s.occupied = true;
    s.checkpointLevel = level;
    s.score = score;
    s.totalRunFrames = totalRunFrames;
    s.characterIndex = selectedCharacterIndex;
    s.difficulty = static_cast<int>(currentDifficulty);
    s.mode = static_cast<int>(currentMode);

    QSettings settings("CG_Lab", "NuclearRaindropEvasion");
    const QString p = QString("slot%1/").arg(activeSaveSlot);
    settings.setValue(p + "occupied", true);
    settings.setValue(p + "level", s.checkpointLevel);
    settings.setValue(p + "score", s.score);
    settings.setValue(p + "frames", s.totalRunFrames);
    settings.setValue(p + "char", s.characterIndex);
    settings.setValue(p + "diff", s.difficulty);
    settings.setValue(p + "mode", s.mode);
}

void MainWindow::clearSlot(int slot)
{
    if (slot < 0 || slot >= 4) return;
    saveSlots[slot].occupied = false;
    QSettings settings("CG_Lab", "NuclearRaindropEvasion");
    settings.setValue(QString("slot%1/occupied").arg(slot), false);
}

void MainWindow::loadFromSlot(int slot)
{
    if (slot < 0 || slot >= 4) return;
    activeSaveSlot = slot;
    const SaveSlot saved = saveSlots[slot]; // Copy by value before startGame()!
    if (!saved.occupied)
    {
        startGame();
        return;
    }
    selectedCharacterIndex = saved.characterIndex;
    currentDifficulty = static_cast<DifficultySetting>(std::clamp(saved.difficulty, 0, 6));
    currentMode = static_cast<GameMode>(std::clamp(saved.mode, 0, 3));
    startGame();
    score = saved.score;
    totalRunFrames = saved.totalRunFrames;
    loadLevel(saved.checkpointLevel);
}

void MainWindow::saveHighScore()
{
    if (score > highScore)
    {
        highScore = score;
        QSettings settings("CG_Lab", "NuclearRaindropEvasion");
        settings.setValue("highScore", highScore);
    }
    QSettings settings("CG_Lab", "NuclearRaindropEvasion");
    settings.setValue("selectedCharacter", selectedCharacterIndex);
}

QString MainWindow::difficultyName(DifficultySetting diff) const
{
    switch (diff)
    {
    case DIFF_TRINITY:        return "TRINITY";
    case DIFF_SMILING_BUDDHA: return "SMILING BUDDHA";
    case DIFF_LITTLE_BOY:     return "LITTLE BOY";
    case DIFF_FAT_MAN:        return "FAT MAN";
    case DIFF_SHAKTI:         return "SHAKTI";
    case DIFF_CASTLE_BRAVO:   return "CASTLE BRAVO";
    case DIFF_TSAR_BOMBA:     return "TSAR BOMBA";
    }
    return "TRINITY";
}

double MainWindow::difficultyMultiplier() const
{
    switch (currentDifficulty)
    {
    case DIFF_TRINITY:        return 0.50;
    case DIFF_SMILING_BUDDHA: return 0.65;
    case DIFF_LITTLE_BOY:     return 0.80;
    case DIFF_FAT_MAN:        return 1.00;
    case DIFF_SHAKTI:         return 1.20;
    case DIFF_CASTLE_BRAVO:   return 1.45;
    case DIFF_TSAR_BOMBA:     return 1.75;
    }
    return 0.80;
}

QString MainWindow::modeName(GameMode mode) const
{
    switch (mode)
    {
    case MODE_SURVIVAL: return "SURVIVAL (13 SECTORS)";
    case MODE_IRONMAN:  return "IRONMAN (HARDCORE)";
    case MODE_PEACEFUL: return "PEACEFUL (NO ENEMIES)";
    case MODE_ENDLESS:  return "ENDLESS";
    }
    return "SURVIVAL";
}

QVector<MainWindow::CharacterProfile> MainWindow::characterProfiles() const
{
    return {
        {"SCAVENGER",      "RECON UNIT",        0,     5, 5.0, 12.0, 0,  2.5, QColor(52, 85, 65),   QColor(135, 215, 85),  QColor(255, 200, 60)},
        {"HAZMAT TROOPER", "CHEM SPECIALIST",   6500,  5, 5.5, 12.4, 4,  3.5, QColor(185, 145, 35), QColor(255, 225, 75),  QColor(0, 225, 255)},
        {"BIO-RUNNER",     "SCOUT SPRINTER",    13000, 6, 6.1, 13.0, 6,  4.5, QColor(45, 130, 95),  QColor(110, 255, 160), QColor(255, 255, 120)},
        {"RAD-JUGGERNAUT", "HEAVY TANK",        22000, 6, 5.7, 12.8, 8,  6.0, QColor(95, 105, 115), QColor(255, 140, 40),  QColor(255, 70, 70)},
        {"CYBER-COMMANDO", "TACTICAL OPERATIVE",35000, 7, 6.5, 13.5, 10, 7.0, QColor(40, 80, 145),  QColor(80, 200, 255),  QColor(0, 255, 200)},
        {"ION-VANGUARD",   "STORM BREAKER",     52000, 7, 7.0, 14.0, 12, 8.5, QColor(105, 45, 155), QColor(210, 110, 255), QColor(255, 230, 90)},
        {"APEX STALKER",   "ELITE SURVIVOR",    75000, 8, 7.5, 14.6, 15, 10.0,QColor(145, 30, 45),  QColor(255, 70, 90),   QColor(255, 255, 255)}
    };
}

// ============================================================
// LEVEL THEMES (13 Distinct Themes + Endless Cycling)
// ============================================================

MainWindow::LevelTheme MainWindow::getLevelTheme(int level) const
{
    LevelTheme th;
    const int themeIndex = (level >= 1) ? ((level - 1) % 13) : 0;
    const int tier = (level >= 1) ? (((level - 1) / 13) + 1) : 1;
    const QString tierSuffix = (tier > 1) ? QString(" [TIER %1]").arg(tier) : QString();

    struct ThemeDef {
        const char *name; const char *sub;
        QColor skyT, skyB, clS, clB, clH, rainC, rainCore, terS, terE, terH, flC, flS, scC;
        const char *bgm;
    };

    static const ThemeDef defs[13] = {
        {"WASTELAND OUTSKIRTS", "TOXIC BIOHAZARD", QColor(10,20,12), QColor(26,44,28), QColor(20,36,24), QColor(36,62,42), QColor(58,96,64), QColor(57,255,20), QColor(215,255,120), QColor(75,145,65), QColor(42,48,38), QColor(135,215,85), QColor(45,175,40), QColor(160,255,80), QColor(20,32,24), "bgm_ncs1.wav"},
        {"SULFUR REFINERY", "CORROSIVE ACID WASTES", QColor(28,24,10), QColor(58,46,16), QColor(52,42,18), QColor(88,70,28), QColor(155,125,45), QColor(255,215,35), QColor(255,250,160), QColor(195,145,45), QColor(55,42,25), QColor(255,225,75), QColor(220,135,30), QColor(255,195,60), QColor(42,34,16), "bgm_ncs2.wav"},
        {"CHERENKOV SUB-LEVEL", "IONIZED COOLANT CORE", QColor(8,16,32), QColor(18,38,65), QColor(16,36,62), QColor(28,65,105), QColor(50,120,180), QColor(0,210,255), QColor(215,245,255), QColor(45,85,140), QColor(22,32,48), QColor(85,175,255), QColor(25,110,195), QColor(80,215,255), QColor(14,24,42), "bgm_ncs3.wav"},
        {"REACTOR MELTDOWN", "CRITICAL CRIMSON DELUGE", QColor(32,10,10), QColor(65,18,18), QColor(55,18,18), QColor(95,28,28), QColor(170,35,45), QColor(255,50,50), QColor(255,180,180), QColor(145,40,55), QColor(48,20,25), QColor(255,85,95), QColor(195,45,35), QColor(255,115,75), QColor(42,14,16), "bgm_level4.wav"},
        {"GROUND ZERO CITADEL", "PLASMA FALLOUT VORTEX", QColor(22,10,32), QColor(48,18,65), QColor(45,22,68), QColor(85,35,125), QColor(150,65,210), QColor(185,90,255), QColor(245,195,255), QColor(115,55,160), QColor(36,18,48), QColor(215,115,255), QColor(120,45,185), QColor(205,110,255), QColor(30,14,42), "bgm_level5.wav"},
        {"RADIOLYTIC PYRE", "INCANDESCENT DESOLATION", QColor(36,18,8), QColor(72,34,15), QColor(64,30,14), QColor(110,48,20), QColor(190,85,30), QColor(255,133,27), QColor(255,228,160), QColor(184,93,25), QColor(56,28,15), QColor(255,163,82), QColor(211,84,0), QColor(255,159,67), QColor(48,22,12), "bgm_level6.wav"},
        {"OBSIDIAN TRENCH", "DEEP ASH CANYON", QColor(14,14,18), QColor(32,32,40), QColor(28,28,34), QColor(52,52,62), QColor(85,85,100), QColor(190,200,220), QColor(255,255,255), QColor(80,82,95), QColor(30,30,36), QColor(145,150,170), QColor(70,75,90), QColor(160,170,195), QColor(20,20,26), "bgm_level2.wav"},
        {"COBALT FALLOUT", "HIGH-ALTITUDE RAD STORM", QColor(8,22,28), QColor(16,48,58), QColor(18,42,50), QColor(32,76,88), QColor(60,135,150), QColor(0,255,200), QColor(200,255,245), QColor(40,125,130), QColor(20,42,46), QColor(90,225,215), QColor(20,145,140), QColor(95,255,230), QColor(14,32,38), "bgm_level3.wav"},
        {"ASH WASTES", "SCORCHED CINDER PLAINS", QColor(28,22,20), QColor(56,42,38), QColor(46,36,34), QColor(80,62,58), QColor(130,98,90), QColor(255,165,120), QColor(255,235,210), QColor(135,95,85), QColor(48,34,32), QColor(215,155,135), QColor(165,75,55), QColor(245,145,110), QColor(36,26,24), "bgm_level4.wav"},
        {"PLASMA STORMFRONT", "MAGNETIC ION SURGE", QColor(16,8,34), QColor(36,16,74), QColor(34,18,68), QColor(68,32,125), QColor(135,65,220), QColor(255,75,215), QColor(255,200,245), QColor(135,45,145), QColor(40,16,48), QColor(245,105,235), QColor(165,35,155), QColor(255,120,235), QColor(28,12,42), "bgm_level5.wav"},
        {"BIO-DOME RUINS", "MUTATED SPORE CANOPY", QColor(10,26,18), QColor(22,58,38), QColor(20,48,34), QColor(38,86,58), QColor(72,145,95), QColor(130,255,70), QColor(235,255,180), QColor(65,155,85), QColor(28,48,34), QColor(145,240,120), QColor(50,170,85), QColor(150,255,145), QColor(18,38,26), "ghostforest_map.ogg"},
        {"URANIUM CORE", "SUPERCRITICAL CHAMBER", QColor(20,26,8), QColor(42,54,14), QColor(38,48,14), QColor(72,92,24), QColor(130,165,40), QColor(210,255,25), QColor(250,255,190), QColor(145,175,35), QColor(46,52,20), QColor(225,255,85), QColor(155,195,25), QColor(235,255,110), QColor(32,38,14), "bgm_level6.wav"},
        {"TSAR EPICENTER", "FINAL APOCALYPSE ZERO", QColor(38,6,12), QColor(78,12,24), QColor(65,12,22), QColor(120,20,38), QColor(210,40,65), QColor(255,40,85), QColor(255,210,225), QColor(175,35,60), QColor(52,14,22), QColor(255,95,125), QColor(220,25,55), QColor(255,120,145), QColor(46,10,18), "bgm_level4.wav"}
    };

    const ThemeDef &d = defs[themeIndex];
    th.name = QString("SECTOR %1: %2").arg(level).arg(d.name);
    th.subtitle = QString(d.sub) + tierSuffix;
    th.skyTop = d.skyT;
    th.skyBottom = d.skyB;
    th.cloudShadow = d.clS;
    th.cloudBody = d.clB;
    th.cloudHighlight = d.clH;
    th.rainColor = d.rainC;
    th.rainCore = d.rainCore;
    th.terrainSurface = d.terS;
    th.terrainEarth = d.terE;
    th.terrainHighlight = d.terH;
    th.fluidColor = d.flC;
    th.fluidSurface = d.flS;
    th.sceneryColor = d.scC;
    static const char *ncsTracks[3] = {"bgm_ncs1.wav", "bgm_ncs2.wav", "bgm_ncs3.wav"};
    th.bgmFile = ncsTracks[themeIndex % 3];
    return th;
}

// ============================================================
// AUDIO PIPELINE & DYNAMIC BGM
// ============================================================

void MainWindow::initializeAudio()
{
    QStringList roots;
    QDir appDir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 8; ++i)
    {
        roots << appDir.absolutePath();
        if (!appDir.cdUp()) break;
    }
    QDir workingDir(QDir::currentPath());
    for (int i = 0; i < 6; ++i)
    {
        roots << workingDir.absolutePath();
        if (!workingDir.cdUp()) break;
    }

    for (const QString &root : roots)
    {
        const QString candidate = QDir(root).filePath("audio/ghostforest_map.ogg");
        if (QFileInfo::exists(candidate))
        {
            audioDirectory = QDir(root).filePath("audio");
            break;
        }
    }

    musicOutput = new QAudioOutput(this);
    musicOutput->setVolume(0.55f);
    musicPlayer = new QMediaPlayer(this);
    musicPlayer->setAudioOutput(musicOutput);

    connect(musicPlayer, &QMediaPlayer::mediaStatusChanged, this,
            [this](QMediaPlayer::MediaStatus status)
    {
        if (status == QMediaPlayer::EndOfMedia && gameState == PLAYING && !pauseGame)
            musicPlayer->play();
    });

    thunderPlayer = createAudioPlayer("thunder.wav", thunderOutput, 0.90f);
    hurtPlayer = createAudioPlayer("hurt.wav", hurtOutput, 0.85f);
    lifeUpPlayer = createAudioPlayer("lifeup.wav", lifeUpOutput, 0.85f);
    stompPlayer = createAudioPlayer("stomp.wav", stompOutput, 0.85f);
    splashPlayer = createAudioPlayer("splash.ogg", splashOutput, 0.85f);
    checkpointPlayer = createAudioPlayer("tada.ogg", checkpointOutput, 0.85f);
    acidPlayer = createAudioPlayer("acid.wav", acidOutput, 0.80f);
    zombiePlayer = createAudioPlayer("zombie.wav", zombieOutput, 0.80f);
    airlockPlayer = createAudioPlayer("airlock.wav", airlockOutput, 0.90f);
    laserPlayer = createAudioPlayer("laser.wav", laserOutput, 0.75f);
}

void MainWindow::playBGMForLevel(int level)
{
    if (!musicPlayer || audioDirectory.isEmpty()) return;

    LevelTheme theme = getLevelTheme(level);
    const QString path = QDir(audioDirectory).filePath(theme.bgmFile);
    if (QFileInfo::exists(path))
    {
        musicPlayer->stop();
        musicPlayer->setSource(QUrl::fromLocalFile(path));
        musicPlayer->setLoops(QMediaPlayer::Infinite);
        if (gameState == PLAYING && !pauseGame)
            musicPlayer->play();
    }
}

QMediaPlayer *MainWindow::createAudioPlayer(const QString &fileName,
                                             QAudioOutput *&output,
                                             float volume)
{
    output = new QAudioOutput(this);
    output->setVolume(volume);

    QMediaPlayer *player = new QMediaPlayer(this);
    player->setAudioOutput(output);

    if (!audioDirectory.isEmpty())
    {
        const QString path = QDir(audioDirectory).filePath(fileName);
        if (QFileInfo::exists(path))
            player->setSource(QUrl::fromLocalFile(path));
    }
    return player;
}

void MainWindow::playEffect(QMediaPlayer *player)
{
    if (!player || player->source().isEmpty()) return;
    player->stop();
    player->setPosition(0);
    player->play();
}

void MainWindow::setGameplayMusicActive(bool active)
{
    if (!musicPlayer || musicPlayer->source().isEmpty()) return;

    if (active)
    {
        if (musicPlayer->playbackState() != QMediaPlayer::PlayingState)
            musicPlayer->play();
    }
    else
    {
        musicPlayer->pause();
    }
}

// ============================================================
// GAME CONTROL & LEVEL PROGRESSION
// ============================================================

void MainWindow::startGame()
{
    gameState = PLAYING;
    pauseGame = false;
    score = 0;
    survivalFrames = 0;
    levelFrames = 0;
    totalRunFrames = 0;
    newHighScoreNotified = false;
    newHighScoreBannerFrames = 0;
    currentLevel = 1;
    endlessActive = (currentMode == MODE_ENDLESS);
    levelBannerFrames = 110;

    // Apply selected character attributes
    const QVector<CharacterProfile> chars = characterProfiles();
    const CharacterProfile &ch = chars[std::clamp(selectedCharacterIndex, 0, static_cast<int>(chars.size()) - 1)];
    player.maxHealth = ch.initialHealth;
    player.health = ch.initialHealth;
    player.normalSpeed = ch.speed;
    player.currentSpeed = ch.speed;
    player.jumpPower = ch.jumpPower;
    player.shieldFrames = ch.initialShieldSec * FPS;
    player.maxToxicPoolFrames = qRound(ch.toxicPoolSec * FPS);
    player.toxicPoolFrames = player.maxToxicPoolFrames;
    player.umbrellaTier = 0;
    player.umbrellaFrames = 0;
    player.speedBoostFrames = 0;
    player.jumpBoostFrames = 0;
    player.magnetFrames = 0;
    player.slowRainFrames = 0;
    player.doubleScoreFrames = 0;
    player.lanternFrames = 0;
    robot.active = false;
    robot.activeFrames = 0;

    loadLevel(1);

    gameTimer->start();
    setFocus();
    renderScene();
}

void MainWindow::restartGame()
{
    if (currentMode != MODE_IRONMAN && saveSlots[activeSaveSlot].occupied)
        loadFromSlot(activeSaveSlot);
    else
        startGame();
}

void MainWindow::endGame()
{
    saveHighScore();
    if (currentMode == MODE_IRONMAN)
        clearSlot(activeSaveSlot);
    else
        saveCheckpoint(saveSlots[activeSaveSlot].occupied ? saveSlots[activeSaveSlot].checkpointLevel : 1);
    gameState = GAME_OVER;
    gameTimer->stop();
    setGameplayMusicActive(false);
    moveLeft = false;
    moveRight = false;
    moveUp = false;
    moveDown = false;
    jumpQueued = false;
    jumpBufferFrames = 0;
    coyoteFrames = 0;

    ui->restartButton->show();
    ui->exitButton->show();
    setFocus();
    renderScene();
}

void MainWindow::loadLevel(int level)
{
    currentLevel = level;
    difficultyLevel = level;
    levelFrames = 0;
    worldWidth = 6200;
    worldHeight = 1800;
    revealedSnakeIndices.clear();
    consumedShelterIndices.clear();
    brokenPlatformIndices.clear();
    generateLevelTerrain(level);
    if (currentMode != MODE_IRONMAN && (level % 2 == 1))
        saveCheckpoint(level);

    moveLeft = false;
    moveRight = false;
    moveUp = false;
    moveDown = false;
    jumpQueued = false;
    jumpBufferFrames = 0;
    coyoteFrames = 0;

    rainSpawnCounter = 0;
    collectibleSpawnCounter = 60;
    cloudOffset = 0;
    flashFrames = 0;

    // Advance warning for thunder:
    // Level 1: thunder completely disabled for beginners!
    // Level 2+: thunder storm active with generous 100-frame advance warning
    if (currentLevel == 1)
        lightningCountdown = 999999;
    else if (currentLevel == 2)
        lightningCountdown = randomInt(750, 1050);
    else
        lightningCountdown = randomInt(420, 680);

    lightningWarningFrames = 0;
    lightningStrikeFrames = 0;
    lightningX = canvasWidth / 2;

    // Switch background music for this sector theme
    playBGMForLevel(currentLevel);

    // Grant character's initial shield at the start of EVERY level!
    const QVector<CharacterProfile> chars = characterProfiles();
    const CharacterProfile &ch = chars[std::clamp(selectedCharacterIndex, 0, static_cast<int>(chars.size()) - 1)];
    if (ch.initialShieldSec > 0)
        player.shieldFrames = std::max(player.shieldFrames, ch.initialShieldSec * FPS);

    // Player spawn: Bottom-Left corner of the sector
    player.x = 80;
    player.y = groundSurfaceY(80) - player.height;
    player.velocityX = 0.0;
    player.velocityY = 0.0;
    player.facingRight = true;
    player.grounded = true;
    player.swimming = false;
    player.fallingIntoPit = false;
    player.invulnerableFrames = 60;
    if (player.health < 4) player.health = 4;

    // Camera starts at the bottom-left
    cameraSmoothX = 0.0;
    cameraSmoothY = std::max(0.0, static_cast<double>(worldHeight - canvasHeight));
    cameraOffsetX = 0;
    cameraOffsetY = qRound(cameraSmoothY);
    cameraOffset = 0;

    raindrops.clear();
    acidSplashes.clear();
    collectibles.clear();
    enemies.clear();
    robotLasers.clear();
    enemySpawnCounter = 0;

    // Initial enemy count:
    // Sector 1: ONLY 2 very slow shamblers on the ground!
    // Sector 2+: 3 to 6 enemies
    const int initialEnemies = (currentLevel == 1) ? 2 : (2 + currentLevel);
    for (int i = 0; i < initialEnemies; ++i)
        spawnEnemy();

    // Spawn non-linear strategic rewards:
    // 1. High-reward GROUND LEVEL caches (rewarding risk):
    Collectible botItem;
    botItem.x = 1000;
    botItem.y = groundSurfaceY(1000) - 24;
    botItem.type = ROBOT_PET; // Friendly Cyber-Drone on ground!
    collectibles.append(botItem);

    Collectible heavyDome;
    heavyDome.x = 1850;
    heavyDome.y = groundSurfaceY(1850) - 24;
    heavyDome.type = LARGE_UMBRELLA; // Heavy Dome on ground danger zone!
    collectibles.append(heavyDome);

    Collectible megaFuel;
    megaFuel.x = 2650;
    megaFuel.y = groundSurfaceY(2650) - 24;
    megaFuel.type = STAR; // Big score on ground!
    collectibles.append(megaFuel);

    // 2. High West & Mid-Level Walkway Rewards:
    Collectible westUmbrella;
    westUmbrella.x = 220;
    westUmbrella.y = 650;
    westUmbrella.type = UMBRELLA; // Lead Parasol
    collectibles.append(westUmbrella);

    Collectible highWestShield;
    highWestShield.x = 260;
    highWestShield.y = 170;
    highWestShield.type = SHIELD_POWER; // Radiation Energy Shield on High Craneway
    collectibles.append(highWestShield);

    Collectible medkit;
    medkit.x = 1500;
    medkit.y = 160;
    medkit.type = HEALTH_POWER; // Rad-Medkit on High Central Gantry
    collectibles.append(medkit);

    Collectible midCanopy;
    midCanopy.x = 1580;
    midCanopy.y = 530;
    midCanopy.type = BIG_UMBRELLA; // Medium Hazmat Canopy on Mid Hub
    collectibles.append(midCanopy);

    // Extra Robot Beacon and speed boost on East Silo in later levels
    Collectible siloDrone;
    siloDrone.x = 3340;
    siloDrone.y = 530;
    siloDrone.type = ROBOT_PET; // Cyber-Drone on East Silo
    collectibles.append(siloDrone);

    if (currentLevel >= 2)
    {
        Collectible booster;
        booster.x = 2950;
        booster.y = 450;
        booster.type = SPEED_BOOST;
        collectibles.append(booster);
    }
}

QRect MainWindow::shelterExitRect() const
{
    // The Fallout Shelter Vault Hatch is located on the top-right shelter deck of the 6200px world
    return QRect(worldWidth - 260, 155, 84, 85);
}

void MainWindow::completeLevel()
{
    playEffect(checkpointPlayer);
    playEffect(airlockPlayer);

    score += qRound(2500 * currentLevel * difficultyMultiplier());
    saveHighScore();

    if (currentMode != MODE_IRONMAN)
        player.health = std::min(player.maxHealth, player.health + 2); // Shelter rest heals (disabled in Ironman)

    // 13-level campaign completion check
    if (currentLevel >= 13 && !endlessActive && currentMode != MODE_ENDLESS)
    {
        gameState = VICTORY_SCREEN;
        gameTimer->stop();
        setGameplayMusicActive(false);
        renderScene();
        return;
    }

    gameState = LEVEL_CLEARED;
    gameTimer->stop();
    setGameplayMusicActive(false);
    renderScene();
}

void MainWindow::checkLevelExit()
{
    const QRect exitArea = shelterExitRect();
    if (playerRect().intersects(exitArea))
    {
        completeLevel();
    }
}

// ============================================================
// GAME LOOP & ENTITY UPDATES
// ============================================================

void MainWindow::gameLoop()
{
    if (gameState != PLAYING || pauseGame)
        return;

    updateGame();
    renderScene();
}

void MainWindow::updateGame()
{
    survivalFrames++;
    levelFrames++;
    totalRunFrames++;

    if (levelBannerFrames > 0)
        levelBannerFrames--;
    if (newHighScoreBannerFrames > 0)
        newHighScoreBannerFrames--;

    // Survival score reward
    if (survivalFrames % 20 == 0)
        score += player.doubleScoreFrames > 0 ? 3 : 1;

    if (score > highScore)
    {
        saveHighScore();
        if (!newHighScoreNotified)
        {
            newHighScoreNotified = true;
            newHighScoreBannerFrames = 150;
        }
    }

    previousPlayerY = player.y;
    updatePlayer();
    if (gameState != PLAYING) return;

    checkLevelExit();
    if (gameState != PLAYING) return;

    updateRobot();
    updateTerrainHazards();
    if (gameState != PLAYING) return;

    updateLightning();
    if (gameState != PLAYING) return;

    updateRaindrops();
    updateAcidSplashes();
    updateCollectibles();
    updateEnemies();
    checkCollisions();
    if (gameState != PLAYING) return;

    updatePowerTimers();
    updateDifficulty();

    // Acid rain spawn interval - gentler across all levels
    rainSpawnCounter++;
    int baseInterval = 70;
    if (currentLevel == 1) baseInterval = 70;
    else if (currentLevel == 2) baseInterval = 56;
    else if (currentLevel == 3) baseInterval = 44;
    else if (currentLevel == 4) baseInterval = 34;
    else if (currentLevel == 5) baseInterval = 26;
    else baseInterval = std::max(12, 26 - (currentLevel - 5) * 2);

    if (currentMode == MODE_PEACEFUL)
    {
        raindrops.clear();
    }
    else
    {
        if (player.slowRainFrames > 0) baseInterval += 16;
        if (rainSpawnCounter >= baseInterval)
        {
            spawnRaindrop();
            // Multi-drop storm barrages only in Level 5+
            if (currentLevel >= 5 && randomInt(0, 99) < std::min(65, 20 + (currentLevel - 5) * 12))
                spawnRaindrop();

            rainSpawnCounter = 0;
        }
    }

    collectibleSpawnCounter++;
    if (collectibleSpawnCounter >= 160)
    {
        spawnCollectible();
        collectibleSpawnCounter = 0;
    }

    if (flashFrames > 0)
        flashFrames--;

    cloudOffset = (cloudOffset + 1) % 1200;
}

void MainWindow::updatePlayer()
{
    player.currentSpeed = player.speedBoostFrames > 0 ? 8.2 : player.normalSpeed;

    const double direction = (moveRight ? 1.0 : 0.0) - (moveLeft ? 1.0 : 0.0);
    const double targetVelocity = direction * player.currentSpeed;
    const bool reversing = direction != 0.0 && player.velocityX * direction < -0.05;
    const double response = direction == 0.0 ? 0.20 : (reversing ? 0.26 : 0.15);
    player.velocityX += (targetVelocity - player.velocityX) * response;
    if (direction == 0.0 && std::abs(player.velocityX) < 0.06)
        player.velocityX = 0.0;
    if (direction != 0.0)
        player.facingRight = direction > 0.0;
    player.x += player.velocityX;
    clampPlayerToScreen();

    // 2D Camera Tracking
    const double targetCameraX = std::max(0.0, std::min(
        static_cast<double>(worldWidth - canvasWidth),
        player.x + player.width / 2.0 - canvasWidth * 0.44));

    const double targetCameraY = std::max(0.0, std::min(
        static_cast<double>(worldHeight - canvasHeight),
        player.y + player.height / 2.0 - canvasHeight * 0.52));

    cameraSmoothX += (targetCameraX - cameraSmoothX) * 0.12;
    cameraSmoothY += (targetCameraY - cameraSmoothY) * 0.12;
    if (std::abs(targetCameraX - cameraSmoothX) < 0.35) cameraSmoothX = targetCameraX;
    if (std::abs(targetCameraY - cameraSmoothY) < 0.35) cameraSmoothY = targetCameraY;

    cameraOffsetX = qRound(cameraSmoothX);
    cameraOffsetY = qRound(cameraSmoothY);
    cameraOffset = cameraOffsetX;

    // Ladder climbing logic
    const double playerBottom = player.y + player.height;
    const double playerTop = player.y;
    const TerrainFeature *activeLadder = nullptr;
    const QVector<TerrainFeature> ladderFeatures = terrainLayout();

    for (const TerrainFeature &ladder : ladderFeatures)
    {
        if (ladder.type != LADDER) continue;
        const bool horizontalOverlap =
            player.x + player.width > ladder.x - 9 &&
            player.x < ladder.x + ladder.width + 9;
        const bool verticalReach =
            playerBottom >= ladder.y - 12 &&
            playerTop <= ladder.y + ladder.height + 12;

        if (horizontalOverlap && verticalReach && (moveUp || moveDown))
        {
            activeLadder = &ladder;
            break;
        }
    }

    if (activeLadder)
    {
        const double targetX = activeLadder->x + activeLadder->width / 2.0 - player.width / 2.0;
        player.x += std::max(-player.currentSpeed, std::min(player.currentSpeed, targetX - player.x));

        const double ladderTopY = activeLadder->y - player.height + 2;
        const double ladderBottomY = activeLadder->y + activeLadder->height - player.height;

        if (moveUp)
        {
            // Check if another ladder continues directly above!
            if (player.y <= ladderTopY + 2)
            {
                const TerrainFeature *upperLadder = nullptr;
                for (const TerrainFeature &other : ladderFeatures)
                {
                    if (other.type == LADDER && &other != activeLadder &&
                        std::abs((other.x + other.width / 2.0) - (activeLadder->x + activeLadder->width / 2.0)) < 28 &&
                        other.y + other.height >= activeLadder->y - 14 && other.y < activeLadder->y)
                    {
                        upperLadder = &other;
                        break;
                    }
                }
                if (upperLadder)
                    player.y = std::max(upperLadder->y - player.height + 2.0, player.y - player.currentSpeed);
                else
                    player.y = ladderTopY;
            }
            else
            {
                player.y = std::max(ladderTopY, player.y - player.currentSpeed);
            }
        }
        else if (moveDown)
            player.y = std::min(ladderBottomY, player.y + player.currentSpeed);

        if (jumpQueued || jumpBufferFrames > 0)
        {
            // Allow jumping immediately from any position on a ladder (including the top!)
            player.velocityY = -player.jumpPower;
            player.grounded = false;
            jumpQueued = false;
            jumpBufferFrames = 0;
            return;
        }

        player.velocityX = 0.0;
        player.velocityY = 0.0;
        player.grounded = (player.y >= ladderBottomY - 1.0);
        player.swimming = false;
        player.fallingIntoPit = false;
        jumpQueued = false;
        jumpBufferFrames = 0;
        return;
    }

    const bool wasSwimming = player.swimming;
    const double oldBottom = player.y + player.height;

    // Coyote time & Jump Buffer (also allow jumping immediately from any ladder!)
    if (player.grounded || isLadderAt(player.x + player.width / 2.0, player.y + player.height - 2))
        coyoteFrames = 8;
    else if (coyoteFrames > 0) --coyoteFrames;

    if (jumpQueued) jumpBufferFrames = 8;
    else if (jumpBufferFrames > 0) --jumpBufferFrames;

    const double cx = player.x + player.width / 2.0;
    const bool overWater = isWaterAt(cx);
    const bool overPit = isPitAt(cx);
    player.swimming = overWater && oldBottom >= waterSurfaceY() - 8;

    if (jumpBufferFrames > 0 && (player.grounded || coyoteFrames > 0 || player.swimming))
    {
        player.velocityY = player.swimming ? -7.5 : (player.jumpBoostFrames > 0 ? -(player.jumpPower + 1.8) : -player.jumpPower);
        player.grounded = false;
        player.swimming = false;
        coyoteFrames = 0;
        jumpBufferFrames = 0;
    }
    jumpQueued = false;

    if (player.swimming)
    {
        player.velocityY += 0.12;
        player.velocityY = std::min(player.velocityY, 1.8);
    }
    else
    {
        player.velocityY += 0.52;
        player.velocityY = std::min(player.velocityY, 12.0);
    }
    player.y += player.velocityY;
    player.grounded = false;

    // Platforms landing logic (allows dropping through when holding Down / S, and breaks only the cracked middle section)
    const QVector<TerrainFeature> features = terrainLayout();
    for (int idx = 0; idx < features.size(); ++idx)
    {
        const TerrainFeature &t = features[idx];
        if (t.type != PLATFORM && t.type != CRACKED_PLATFORM) continue;
        const bool horizontal = player.x + player.width > t.x && player.x < t.x + t.width;
        const double newBottom = player.y + player.height;
        if (horizontal && player.velocityY >= 0 && oldBottom <= t.y + 4 && newBottom >= t.y)
        {
            if (moveDown)
            {
                // Drop down through elevated platform!
                continue;
            }
            if (t.type == CRACKED_PLATFORM)
            {
                const int mx = t.x + t.width / 2;
                const bool inCrack = (cx >= mx - 28 && cx <= mx + 28);
                if (inCrack)
                {
                    if (!brokenPlatformIndices.contains(idx))
                    {
                        brokenPlatformIndices.append(idx);
                        playEffect(crackPlayer);
                    }
                    player.grounded = false;
                    player.velocityY = 2.5;
                    continue;
                }
            }
            player.y = t.y - player.height;
            player.velocityY = 0;
            player.grounded = true;
            player.fallingIntoPit = false;
        }
    }

    // Ground landing logic
    const double bottom = player.y + player.height;
    const int groundSurface = groundSurfaceY(cx);
    if (!overPit && !overWater && player.velocityY >= 0 && bottom >= groundSurface && oldBottom <= groundSurface + 20)
    {
        player.y = groundSurface - player.height;
        player.velocityY = 0;
        player.grounded = true;
        player.fallingIntoPit = false;
    }
    else if (!overPit && !overWater && player.velocityY >= 0 && bottom >= groundSurface && player.y < groundSurface)
    {
        player.y = groundSurface - player.height;
        player.velocityY = 0;
        player.grounded = true;
        player.fallingIntoPit = false;
    }
    else if (overPit && bottom > groundSurface)
    {
        player.fallingIntoPit = true;
    }

    if (overWater && player.y + player.height > waterSurfaceY() + 24)
    {
        player.y = waterSurfaceY() - player.height + 12;
        player.velocityY = 0;
        player.grounded = false;
        player.swimming = true;
    }
    if (!wasSwimming && player.swimming)
        playEffect(splashPlayer);

    // Toxic pool countdown: drains while submerged, regenerates when out of pool
    if (player.swimming)
    {
        if (player.toxicPoolFrames > 0)
            player.toxicPoolFrames--;
        if (player.toxicPoolFrames <= 0)
        {
            if (player.shieldFrames <= 0)
            {
                player.health--;
                playEffect(acidPlayer);
                flashFrames = 15;
                if (player.health <= 0)
                {
                    endGame();
                    return;
                }
            }
            player.toxicPoolFrames = std::max(45, player.maxToxicPoolFrames / 2);
        }
    }
    else
    {
        if (player.toxicPoolFrames < player.maxToxicPoolFrames)
            player.toxicPoolFrames = std::min(player.maxToxicPoolFrames, player.toxicPoolFrames + 2);
    }

    // Falling below bottom
    if (player.fallingIntoPit && player.y > worldHeight + 10)
    {
        if (player.invulnerableFrames <= 0)
        {
            player.health--;
            playEffect(hurtPlayer);
            player.invulnerableFrames = 90;
            flashFrames = 18;
        }
        player.x = std::max(70.0, player.x - 180.0);
        player.y = groundSurfaceY(player.x + player.width / 2.0) - player.height;
        player.velocityY = 0;
        player.grounded = true;
        player.fallingIntoPit = false;
        if (player.health <= 0) endGame();
    }

    if (player.invulnerableFrames > 0) player.invulnerableFrames--;
    if (player.hazardCooldownFrames > 0) player.hazardCooldownFrames--;
}

// ============================================================
// FRIENDLY ROBOT PET COMPANION (Immortal, Timed, Auto-Shooting)
// ============================================================

void MainWindow::updateRobot()
{
    if (!robot.active) return;

    robot.activeFrames--;
    if (robot.activeFrames <= 0)
    {
        robot.active = false;
        return;
    }

    robot.phase = (robot.phase + 6) % 360;
    double hoverY = std::sin(robot.phase * M_PI / 180.0) * 8.0;

    // Smoothly follows player
    double targetX = player.facingRight ? (player.x - 30.0) : (player.x + player.width + 10.0);
    double targetY = player.y - 34.0 + hoverY;

    robot.x += (targetX - robot.x) * 0.14;
    robot.y += (targetY - robot.y) * 0.14;

    // Targeting & Shooting
    if (robot.shootCooldown > 0)
        robot.shootCooldown--;

    if (robot.shootCooldown <= 0)
    {
        // Find closest active enemy within range (340px)
        Enemy *closestEnemy = nullptr;
        double minDistance = 340.0;

        for (Enemy &e : enemies)
        {
            if (!e.active) continue;
            double dx = (e.x + e.width / 2.0) - robot.x;
            double dy = (e.y + e.height / 2.0) - robot.y;
            double dist = std::hypot(dx, dy);
            if (dist < minDistance)
            {
                minDistance = dist;
                closestEnemy = &e;
            }
        }

        if (closestEnemy)
        {
            double dx = (closestEnemy->x + closestEnemy->width / 2.0) - robot.x;
            double dy = (closestEnemy->y + closestEnemy->height / 2.0) - robot.y;
            double dist = std::max(1.0, std::hypot(dx, dy));
            double laserSpeed = 11.0;

            RobotLaser laser;
            laser.x = robot.x;
            laser.y = robot.y;
            laser.vx = (dx / dist) * laserSpeed;
            laser.vy = (dy / dist) * laserSpeed;
            laser.framesLeft = 35;
            laser.active = true;
            robotLasers.append(laser);

            robot.shootCooldown = 26; // ~2.3 shots per second
            playEffect(laserPlayer);
        }
    }

    // Update active lasers
    for (RobotLaser &l : robotLasers)
    {
        l.x += l.vx;
        l.y += l.vy;
        l.framesLeft--;
        if (l.framesLeft <= 0) l.active = false;

        // Laser collision with enemies
        for (Enemy &e : enemies)
        {
            if (!e.active || !l.active) continue;
            QRect er(qRound(e.x), qRound(e.y), e.width, e.height);
            if (er.contains(qRound(l.x), qRound(l.y)))
            {
                e.active = false;
                l.active = false;
                score += 120;
                playEffect(stompPlayer);
                playEffect(zombiePlayer);

                // Splatter sparks
                for (int s = 0; s < 5; ++s)
                    acidSplashes.append(AcidSplash{qRound(l.x + randomInt(-6, 6)),
                                                   qRound(l.y + randomInt(-6, 6)), 6,
                                                   QColor(0, 210, 255)});
                break;
            }
        }
    }

    // Clean up expired lasers
    for (int i = robotLasers.size() - 1; i >= 0; --i)
        if (!robotLasers[i].active)
            robotLasers.removeAt(i);
}

void MainWindow::drawRobotPet()
{
    if (!robot.active) return;

    int rx = qRound(robot.x);
    int ry = qRound(robot.y);

    // Spherical metallic chassis
    fillCircle(rx, ry, 9, QColor(225, 235, 245));
    drawCircle(rx, ry, 9, QColor(70, 95, 125));

    // Glowing cyan optic sensor
    fillCircle(rx, ry, 4, QColor(0, 210, 255));
    turnOnPixel(rx - 1, ry - 1, QColor(255, 255, 255));

    // Thruster fins
    drawLine(rx - 6, ry - 7, rx - 10, ry - 11, QColor(90, 115, 140));
    drawLine(rx + 6, ry - 7, rx + 10, ry - 11, QColor(90, 115, 140));

    // Pulsing ion exhaust flame
    const int flameLen = 4 + (robot.phase % 5);
    drawLine(rx - 3, ry + 9, rx - 3, ry + 9 + flameLen, QColor(0, 220, 255));
    drawLine(rx + 3, ry + 9, rx + 3, ry + 9 + flameLen, QColor(0, 220, 255));
}

void MainWindow::drawRobotLasers()
{
    for (const RobotLaser &l : robotLasers)
    {
        if (!l.active) continue;
        int lx = qRound(l.x);
        int ly = qRound(l.y);
        int prevX = qRound(l.x - l.vx * 1.5);
        int prevY = qRound(l.y - l.vy * 1.5);

        drawThickLine(prevX, prevY, lx, ly, 3, QColor(0, 220, 255));
        drawLine(prevX, prevY, lx, ly, QColor(255, 255, 255));
    }
}

void MainWindow::drawRobotPickup(int cx, int cy, int size)
{
    // Floating robot orb pickup icon
    fillCircle(cx, cy, size, QColor(220, 235, 245));
    drawCircle(cx, cy, size, QColor(0, 210, 255));
    fillCircle(cx, cy, size / 2, QColor(0, 210, 255));
    turnOnPixel(cx, cy, QColor(255, 255, 255));

    // Antenna & pulse ring
    drawLine(cx, cy - size, cx, cy - size - 4, QColor(255, 220, 40));
    drawCircle(cx, cy, size + 3, QColor(0, 210, 255, 120));
}

// ============================================================
// HAZARDS & THUNDER (Instant Death with Advance Warning)
// ============================================================

void MainWindow::updateTerrainHazards()
{
    if (gameState != PLAYING || player.hazardCooldownFrames > 0) return;
    const QRect p = playerRect();
    const QVector<TerrainFeature> features = terrainLayout();

    for (int idx = 0; idx < features.size(); ++idx)
    {
        const TerrainFeature &t = features[idx];
        if (t.type == SPRING)
        {
            QRect springBox(t.x, t.y - 4, t.width, t.height + 6);
            if (p.intersects(springBox) && player.velocityY >= -2.0)
            {
                // Forced super-jump on spring!
                player.velocityY = -(player.jumpPower * 1.55);
                player.grounded = false;
                playEffect(springPlayer);
                return;
            }
            continue;
        }
        if (t.type == TEMP_SHELTER)
        {
            QRect sBox(t.x, t.y, t.width, t.height);
            if (p.intersects(sBox))
            {
                player.health = std::min(player.maxHealth, player.health + 3);
                player.shieldFrames = std::max(player.shieldFrames, 720);
                if (!consumedShelterIndices.contains(idx))
                {
                    consumedShelterIndices.append(idx);
                    robot.active = true;
                    robot.kind = static_cast<AllyKind>(randomInt(0, 2));
                    robot.activeFrames = std::max(480, qRound(1800.0 / difficultyMultiplier()));
                    robot.x = player.x - 30;
                    robot.y = player.y - 35;
                    playEffect(airlockPlayer);
                }
                player.hazardCooldownFrames = 60;
                return;
            }
            continue;
        }
        if (t.type == ILLUSION_SHELTER && !consumedShelterIndices.contains(idx))
        {
            QRect sBox(t.x, t.y, t.width, t.height);
            if (p.intersects(sBox))
            {
                // Illusion shelter is actually a Snake trap!
                consumedShelterIndices.append(idx);
                player.y = std::min(static_cast<double>(groundSurfaceY(player.x) - player.height), player.y + 150.0);
                player.velocityY = 0;
                if (player.shieldFrames > 0)
                    player.shieldFrames = std::max(0, player.shieldFrames - 120);
                else
                {
                    player.health--;
                    playEffect(hurtPlayer);
                    player.invulnerableFrames = 90;
                    flashFrames = 18;
                }
                player.hazardCooldownFrames = 90;
                if (player.health <= 0) endGame();
                return;
            }
            continue;
        }
        if (t.type == SNAKE)
        {
            // Only the snake's head/mouth at the top triggers the trap & damage!
            QRect snakeHeadBox(t.x + 2, t.y - 12, t.width - 4, 24);
            if (p.intersects(snakeHeadBox))
            {
                if (!revealedSnakeIndices.contains(idx))
                    revealedSnakeIndices.append(idx);
                if (player.shieldFrames > 0)
                {
                    // Rad Shield (and Large Dome's shield) protects from snakes; normal umbrellas only block rain!
                    player.hazardCooldownFrames = 60;
                    return;
                }
                // Snake trap: automatically slides player down to lower level & -1 heart!
                player.y = t.y + t.height - player.height;
                player.velocityY = 0;
                player.grounded = true;
                player.health--;
                playEffect(snakePlayer);
                playEffect(hurtPlayer);
                player.invulnerableFrames = 90;
                flashFrames = 18;
                player.hazardCooldownFrames = 90;
                if (player.health <= 0) endGame();
                return;
            }
            continue;
        }
        if (t.type != SPIKES) continue;
        QRect hazard(t.x, t.y, t.width, t.height);
        if (p.intersects(hazard))
        {
            if (player.shieldFrames > 0)
                player.shieldFrames = std::max(0, player.shieldFrames - 90);
            else
            {
                player.health--;
                playEffect(snakePlayer);
                playEffect(hurtPlayer);
                player.invulnerableFrames = 100;
                flashFrames = 15;
            }
            player.hazardCooldownFrames = 90;
            player.velocityY = -7.0;
            if (player.health <= 0) endGame();
            return;
        }
    }
}

void MainWindow::updateLightning()
{
    if (currentLevel == 1) return; // Completely dormant in introductory sector!

    if (lightningStrikeFrames > 0)
    {
        lightningStrikeFrames--;
        if (lightningStrikeFrames == 0)
        {
            const int minCount = std::max(160, 500 - (currentLevel - 2) * 45);
            const int maxCount = std::max(260, 800 - (currentLevel - 2) * 55);
            lightningCountdown = randomInt(minCount, maxCount);
        }
        return;
    }

    if (lightningWarningFrames > 0)
    {
        lightningWarningFrames--;
        if (lightningWarningFrames == 0)
        {
            // THUNDER DETONATION!
            lightningStrikeFrames = 10;
            playEffect(thunderPlayer);

            const double px = player.x + player.width / 2.0;
            const bool inStrikeColumn = std::abs(px - lightningX) < 70;
            const bool electrifiedWater = player.swimming && isWaterAt(px);
            const bool treeConducts = nearTree(px) && std::abs(px - lightningX) < 180;

            // THUNDER STRIKE RESOLUTION:
            // 1. Active Umbrella or Rad Shield absorbs the strike (finishes shield/umbrella)
            // 2. Unprotected strike deals min(5, player.health) damage
            if (inStrikeColumn || electrifiedWater || treeConducts)
            {
                if (player.shieldFrames > 0 || player.umbrellaFrames > 0)
                {
                    player.shieldFrames = 0;
                    player.umbrellaFrames = 0;
                    player.umbrellaTier = 0;
                    player.invulnerableFrames = 90;
                    flashFrames = 20;
                    playEffect(hurtPlayer);
                }
                else
                {
                    const int dmg = std::min(5, player.health);
                    player.health -= dmg;
                    playEffect(hurtPlayer);
                    player.invulnerableFrames = 90;
                    flashFrames = 30;
                    if (player.health <= 0)
                    {
                        endGame();
                        return;
                    }
                }
            }
        }
        return;
    }

    if (lightningCountdown > 0)
        lightningCountdown--;

    if (lightningCountdown <= 0)
    {
        lightningX = randomInt(std::max(40, cameraOffsetX + 40),
                               std::min(worldWidth - 40, cameraOffsetX + canvasWidth - 40));
        // Generous 100-frame (~1.7s) advance warning
        lightningWarningFrames = 100;
    }
}

void MainWindow::drawLightningStrike()
{
    LevelTheme th = getLevelTheme(currentLevel);

    if (lightningWarningFrames > 0)
    {
        // Advance warning: Red/Amber flashing column + Alert banner
        const bool blink = (lightningWarningFrames / 6) % 2 == 0;
        QColor warnCol = blink ? QColor(255, 45, 50) : QColor(255, 220, 40);

        for (int y = cameraOffsetY + 50; y < groundY(); y += 18)
            drawLine(lightningX, y, lightningX, std::min(groundY(), y + 8), warnCol);

        // Advance Warning Text
        drawText(std::max(10, lightningX - 65), cameraOffsetY + 58, "! THUNDER ALERT !", 2, warnCol);
    }

    if (lightningStrikeFrames > 0)
    {
        // Massive lethal multi-branch lightning bolt
        QVector<QPoint> bolt = {
            QPoint(lightningX - 8, cameraOffsetY + 45),
            QPoint(lightningX + 12, cameraOffsetY + 180),
            QPoint(lightningX - 8, cameraOffsetY + 180),
            QPoint(lightningX + 18, cameraOffsetY + 380),
            QPoint(lightningX - 12, cameraOffsetY + 380),
            QPoint(lightningX + 4, groundY())
        };
        for (int i = 0; i + 1 < bolt.size(); ++i)
        {
            drawThickLine(bolt[i].x(), bolt[i].y(), bolt[i + 1].x(), bolt[i + 1].y(), 9, th.rainColor);
            drawLine(bolt[i].x(), bolt[i].y(), bolt[i + 1].x(), bolt[i + 1].y(), QColor(255, 255, 255));
        }
        drawLine(lightningX - 65, groundY(), lightningX + 65, groundY(), th.rainCore);
    }
}

// ============================================================
// ACID RAIN & PARTICLES
// ============================================================

void MainWindow::updateRaindrops()
{
    const QVector<TerrainFeature> features = terrainLayout();
    LevelTheme th = getLevelTheme(currentLevel);

    for (Raindrop &drop : raindrops)
    {
        drop.y += drop.speed;
        drop.x += std::sin((drop.y + drop.x) * 0.02) * 0.16;

        // Raindrops pass through hanging platforms and fall all the way to the ground!
        if (drop.active && drop.y >= groundSurfaceY(drop.x))
        {
            drop.active = false;
            if (acidSplashes.size() < 40)
                acidSplashes.append(AcidSplash{qRound(drop.x), groundSurfaceY(drop.x), 5, th.rainColor});
        }

        if (drop.y - drop.length > cameraOffsetY + canvasHeight + 40)
            drop.active = false;
    }

    QVector<Raindrop> activeDrops;
    activeDrops.reserve(raindrops.size());
    for (const Raindrop &drop : raindrops)
        if (drop.active) activeDrops.append(drop);
    raindrops.swap(activeDrops);
}

void MainWindow::updateAcidSplashes()
{
    for (AcidSplash &splash : acidSplashes)
        splash.framesLeft--;

    for (int i = acidSplashes.size() - 1; i >= 0; --i)
        if (acidSplashes[i].framesLeft <= 0)
            acidSplashes.removeAt(i);
}

void MainWindow::drawRain()
{
    LevelTheme th = getLevelTheme(currentLevel);
    for (const Raindrop &drop : raindrops)
    {
        if (!drop.active) continue;
        int cx = qRound(drop.x);
        int cy = qRound(drop.y);
        drawRaindropTeardrop(cx, cy, drop.radius, drop.length, th.rainColor, th.rainCore);
    }
}

void MainWindow::drawRaindropTeardrop(int cx, int cy, int radius, int length, const QColor &color, const QColor &coreColor)
{
    // Real-life aerodynamic teardrop:
    // 1. Bulbous rounded lower dome
    fillCircle(cx, cy, radius, color);

    // 2. Upward tapering cone
    const int apexY = cy - length;
    for (int y = apexY; y <= cy; ++y)
    {
        const int dy = y - apexY;
        const int span = (dy * radius) / std::max(1, length);
        drawLine(cx - span, y, cx + span, y, color);
    }

    // 3. Luminous refracted inner core
    const int coreRadius = std::max(1, radius - 1);
    fillCircle(cx, cy - 1, coreRadius, coreColor);
    const int coreApexY = cy - length + 3;
    for (int y = coreApexY; y < cy; ++y)
    {
        const int dy = y - coreApexY;
        const int coreSpan = (dy * coreRadius) / std::max(1, length - 3);
        if (coreSpan <= 0)
            turnOnPixel(cx, y, coreColor);
        else
            drawLine(cx - coreSpan, y, cx + coreSpan, y, coreColor);
    }

    // 4. Specular highlight glint on droplet surface
    turnOnPixel(cx - 1, cy - 1, QColor(255, 255, 255));
}

void MainWindow::drawAcidSplashes()
{
    for (const AcidSplash &s : acidSplashes)
    {
        turnOnPixel(s.x, s.y, s.color);
        turnOnPixel(s.x - 2, s.y - 1, s.color);
        turnOnPixel(s.x + 2, s.y - 1, s.color);
        turnOnPixel(s.x, s.y - 2, QColor(255, 255, 255));
    }
}

void MainWindow::spawnRaindrop()
{
    Raindrop drop;
    if (randomInt(0, 99) < 55)
    {
        double predictedX = player.x + player.width / 2.0;
        if (moveLeft) predictedX -= player.currentSpeed * 6.5;
        if (moveRight) predictedX += player.currentSpeed * 6.5;
        const double spread = randomDouble(-220.0, 220.0);
        drop.x = std::max(15.0, std::min(static_cast<double>(worldWidth - 15), predictedX + spread));
    }
    else
    {
        drop.x = randomDouble(std::max(15, cameraOffsetX - 20),
                              std::min(worldWidth - 15, cameraOffsetX + canvasWidth + 20));
    }

    drop.y = cameraOffsetY + randomDouble(-60, -15);
    drop.length = randomInt(12, 17);
    drop.radius = randomInt(2, 3);

    double baseSpeedMin = (currentLevel == 1) ? 1.6 : std::min(5.5, 2.0 + (currentLevel - 1) * 0.32);
    double baseSpeedMax = (currentLevel == 1) ? 2.3 : std::min(8.0, 2.9 + (currentLevel - 1) * 0.45);
    drop.speed = randomDouble(baseSpeedMin, baseSpeedMax);

    if (player.slowRainFrames > 0) drop.speed *= 0.58;
    drop.active = true;
    raindrops.append(drop);
}

// ============================================================
// COLLECTIBLES & POWERS
// ============================================================

void MainWindow::updateCollectibles()
{
    for (Collectible &item : collectibles)
    {
        if (player.magnetFrames > 0 &&
            std::abs(item.x - (player.x + player.width / 2.0)) < 240 &&
            std::abs(item.y - (player.y + player.height / 2.0)) < 260)
        {
            double dx = player.x + player.width / 2.0 - item.x;
            double dy = player.y + player.height / 2.0 - item.y;
            item.x += std::max(-3.5, std::min(3.5, dx * 0.04));
            item.y += std::max(-3.5, std::min(3.5, dy * 0.04));
        }
        else
        {
            item.y += item.speed;
        }

        item.phase = (item.phase + 5) % 360;
        if (item.y > worldHeight + 30) item.active = false;
    }

    QVector<Collectible> activeItems;
    activeItems.reserve(collectibles.size());
    for (const Collectible &item : collectibles)
        if (item.active) activeItems.append(item);
    collectibles.swap(activeItems);
}

void MainWindow::spawnCollectible()
{
    Collectible item;
    item.x = randomDouble(std::max(30, cameraOffsetX + 30),
                          std::min(worldWidth - 30, cameraOffsetX + canvasWidth - 30));
    item.y = cameraOffsetY + randomDouble(-60, -20);
    item.speed = randomDouble(1.5, 2.3);
    item.active = true;

    int roll = randomInt(0, 99);
    if (roll < 10) item.type = STAR;
    else if (roll < 18) item.type = APPLE;
    else if (roll < 34) item.type = UMBRELLA;
    else if (roll < 48) item.type = BIG_UMBRELLA;
    else if (roll < 60) item.type = LARGE_UMBRELLA;
    else if (roll < 70) item.type = HEALTH_POWER;
    else if (roll < 76) item.type = SPEED_BOOST;
    else if (roll < 88) item.type = SHIELD_POWER;
    else if (roll < 92) item.type = JUMP_BOOST;
    else if (roll < 95) item.type = MAGNET_POWER;
    else if (roll < 97) item.type = ROBOT_PET;
    else if (roll < 99) item.type = LANTERN_POWER;
    else item.type = DOUBLE_SCORE;

    collectibles.append(item);
}

void MainWindow::drawCollectibles()
{
    for (const Collectible &item : collectibles)
    {
        int x = qRound(item.x);
        int y = qRound(item.y + std::sin(item.phase * M_PI / 180.0) * 2.5);

        switch (item.type)
        {
        case STAR:
            drawFuelRod(x, y, 10);
            break;
        case APPLE:
            drawRations(x, y, 9);
            break;
        case UMBRELLA:
            drawUmbrella(x, y, 14, QColor(110, 160, 200), 1);
            break;
        case BIG_UMBRELLA:
            drawUmbrella(x, y, 18, QColor(245, 205, 35), 2);
            break;
        case LARGE_UMBRELLA:
            drawUmbrella(x, y, 22, QColor(60, 235, 190), 3);
            break;
        case HEALTH_POWER:
            drawMedkit(x, y, 9);
            break;
        case ROBOT_PET:
            drawRobotPickup(x, y, 9);
            break;
        case SPEED_BOOST:
            drawLightning(x, y, 16, QColor(255, 225, 40));
            break;
        case SHIELD_POWER:
            drawShield(x, y, 11, QColor(80, 235, 210));
            break;
        case JUMP_BOOST:
            drawThickLine(x - 8, y + 7, x, y - 8, 3, QColor(90, 255, 120));
            drawThickLine(x, y - 8, x + 8, y + 7, 3, QColor(90, 255, 120));
            break;
        case MAGNET_POWER:
            drawEllipse(x, y, 10, 11, QColor(255, 100, 180));
            drawLine(x - 6, y - 2, x - 6, y + 8, QColor(255, 100, 180));
            drawLine(x + 6, y - 2, x + 6, y + 8, QColor(255, 100, 180));
            break;
        case SLOW_RAIN:
            drawThickLine(x, y - 9, x - 5, y + 2, 3, QColor(110, 220, 255));
            drawThickLine(x - 5, y + 2, x + 6, y + 2, 3, QColor(110, 220, 255));
            break;
        case DOUBLE_SCORE:
            drawText(x - 9, y - 6, "2X", 2, QColor(255, 235, 80));
            break;
        }
    }
}

// ============================================================
// ENEMIES & ZOMBIES (Replacing Circular Designs)
// ============================================================

void MainWindow::spawnEnemy()
{
    if (currentMode == MODE_PEACEFUL) return;
    Enemy e;
    const double minX = std::max(260.0, player.x + 220.0);
    const double maxX = std::min(static_cast<double>(worldWidth - 80), cameraOffsetX + canvasWidth + 450.0);
    if (maxX <= minX) return;

    bool placed = false;
    for (int attempt = 0; attempt < 24 && !placed; ++attempt)
    {
        e.x = randomDouble(minX, maxX);
        const bool water = isWaterAt(e.x + e.width / 2.0);
        const bool pit = isPitAt(e.x + e.width / 2.0);
        placed = !(water || pit);
    }
    if (!placed) return;

    const double diff = difficultyMultiplier();
    const double speedMult = ((currentLevel == 1) ? 0.75 : std::min(2.6, 0.9 + (currentLevel - 1) * 0.18)) * diff;
    e.hp = 1;
    if (currentLevel == 1)
    {
        e.kind = ROAMING_ENEMY;
        e.vx = (randomInt(0, 1) ? speedMult : -speedMult);
        e.y = groundSurfaceY(e.x) - e.height;
    }
    else if (currentLevel == 2)
    {
        const int kind = randomInt(0, 2);
        e.kind = (kind == 0) ? ROAMING_ENEMY : (kind == 1 ? BOUNCING_ENEMY : SPITTER_ENEMY);
        e.vx = (randomInt(0, 1) ? speedMult : -speedMult);
        e.y = groundSurfaceY(e.x) - e.height;
    }
    else
    {
        const int kind = randomInt(0, 5);
        e.kind = static_cast<EnemyKind>(kind);
        if (e.kind == BRUTE_ENEMY) { e.hp = 2; e.width = 44; e.height = 52; }
        e.vx = (randomInt(0, 1) ? speedMult : -speedMult);
        e.y = (e.kind == FLYING_ENEMY || e.kind == WISP_ENEMY)
                  ? groundSurfaceY(e.x) - randomInt(220, 680)
                  : groundSurfaceY(e.x) - e.height;
    }

    e.phase = randomInt(0, 359);
    // 50% chance for ground-type enemies to spawn on an elevated platform!
    if (e.kind != FLYING_ENEMY && e.kind != WISP_ENEMY && randomInt(0, 99) < 50)
    {
        QVector<TerrainFeature> plats;
        for (const TerrainFeature &tf : cachedTerrain)
        {
            if (tf.type == PLATFORM && tf.width >= 160 && tf.x >= minX - 100 && tf.x <= maxX)
                plats.append(tf);
        }
        if (!plats.isEmpty())
        {
            const TerrainFeature &pf = plats[randomInt(0, plats.size() - 1)];
            e.x = pf.x + pf.width / 2.0 - e.width / 2.0;
            e.y = pf.y - e.height;
        }
    }
    enemies.append(e);
}

void MainWindow::updateEnemies()
{
    if (currentMode == MODE_PEACEFUL)
    {
        enemies.clear();
        return;
    }
    enemySpawnCounter++;
    const double diff = difficultyMultiplier();
    const int maxEnemies = (currentLevel == 1) ? qRound(2 * diff + 1) : std::min(18, qRound((3 + currentLevel) * diff));
    const int spawnInterval = (currentLevel == 1) ? 360 : std::max(90, qRound((280 - (currentLevel - 2) * 20) / diff));
    if (enemySpawnCounter >= spawnInterval && enemies.size() < maxEnemies)
    {
        spawnEnemy();
        enemySpawnCounter = 0;
    }

    for (Enemy &e : enemies)
    {
        if (!e.active) continue;
        e.phase = (e.phase + 5) % 360;

        // Lantern repulsion: pushes enemies away from the player!
        if (player.lanternFrames > 0)
        {
            const double ex = e.x + e.width / 2.0;
            const double ey = e.y + e.height / 2.0;
            const double px = player.x + player.width / 2.0;
            const double py = player.y + player.height / 2.0;
            const double dist = std::hypot(ex - px, ey - py);
            if (dist < 260.0 && dist > 1.0)
            {
                const double push = 3.5;
                e.x += ((ex - px) / dist) * push;
                e.vx = (ex >= px) ? std::abs(e.vx) : -std::abs(e.vx);
            }
        }

        if (e.kind == FLYING_ENEMY || e.kind == WISP_ENEMY)
        {
            e.x += e.vx;
            e.y += std::sin(e.phase * M_PI / 180.0) * 1.5;
            if (e.x < cameraOffsetX - 150 || e.x > worldWidth - 80) e.vx = -e.vx;
        }
        else
        {
            // Check if enemy is on an elevated platform
            const TerrainFeature *hostPlat = nullptr;
            for (const TerrainFeature &tf : cachedTerrain)
            {
                if (tf.type == PLATFORM &&
                    e.x + e.width > tf.x + 2 && e.x < tf.x + tf.width - 2 &&
                    e.y + e.height <= tf.y + 14 && e.y + e.height >= tf.y - 60)
                {
                    hostPlat = &tf;
                    break;
                }
            }

            const double nextX = e.x + e.vx;
            if (hostPlat)
            {
                if (nextX < hostPlat->x + 4 || nextX + e.width > hostPlat->x + hostPlat->width - 4)
                    e.vx = -e.vx;
                else
                    e.x = nextX;
            }
            else
            {
                const double supportX = nextX + e.width / 2.0;
                if (!isSolidGroundAt(supportX) || std::abs(groundSurfaceY(supportX) - groundSurfaceY(e.x + e.width / 2.0)) > 26)
                    e.vx = -e.vx;
                else
                    e.x = nextX;
            }

            const int floor = hostPlat ? (hostPlat->y - e.height) : (groundSurfaceY(e.x + e.width / 2.0) - e.height);
            if (e.kind == BOUNCING_ENEMY && e.y >= floor - 1 && e.vy >= 0)
            {
                e.vy = -7.4;
            }
            e.vy = std::min(8.0, e.vy + 0.38);
            e.y += e.vy;
            if (e.y > floor)
            {
                e.y = floor;
                e.vy = 0;
            }
        }
    for (int i = enemies.size() - 1; i >= 0; --i)
        if (!enemies[i].active || enemies[i].x < cameraOffsetX - 220)
            enemies.removeAt(i);
}

}
void MainWindow::drawEnemies()
{
    for (const Enemy &e : enemies)
    {
        if (!e.active) continue;
        const int x = qRound(e.x);
        const int y = qRound(e.y);

        if (e.kind == ROAMING_ENEMY)
            drawZombieShambler(x, y, e.width, e.height, e.vx > 0, e.phase);
        else if (e.kind == BOUNCING_ENEMY)
            drawZombieGhoul(x, y, e.width, e.height, e.vx > 0, e.vy);
        else
            drawZombieFlying(x, y, e.width, e.height, e.vx > 0, e.phase);
    }
}

void MainWindow::drawZombieShambler(int x, int y, int w, int h, bool facingRight, int phase)
{
    const int cx = x + w / 2;
    const int dir = facingRight ? 1 : -1;
    const int legStride = qRound(std::sin(phase * M_PI / 180.0) * 4.0);

    QVector<QPoint> coat = {
        QPoint(cx - 8, y + 14),
        QPoint(cx + 8, y + 14),
        QPoint(cx + 10, y + 32),
        QPoint(cx - 10, y + 32)
    };
    fillPolygon(coat, QColor(58, 48, 42));

    fillCircle(cx, y + 7, 7, QColor(88, 132, 82));
    drawCircle(cx, y + 7, 7, QColor(35, 45, 32));
    fillCircle(cx - dir * 2, y + 4, 3, QColor(165, 155, 140));

    fillCircle(cx + dir * 3, y + 6, 2, QColor(25, 20, 20));
    turnOnPixel(cx + dir * 3, y + 6, QColor(255, 50, 40));

    drawThickLine(cx - 5, y + 32, cx - 6 + legStride, y + h, 4, QColor(42, 50, 65));
    drawThickLine(cx + 5, y + 32, cx + 6 - legStride, y + h, 4, QColor(42, 50, 65));

    drawThickLine(cx, y + 18, cx + dir * 16, y + 20, 3, QColor(88, 132, 82));
    drawThickLine(cx, y + 22, cx + dir * 14, y + 25, 3, QColor(88, 132, 82));
    turnOnPixel(cx + dir * 17, y + 19, QColor(215, 220, 180));
    turnOnPixel(cx + dir * 15, y + 24, QColor(215, 220, 180));
}

void MainWindow::drawZombieGhoul(int x, int y, int w, int h, bool facingRight, double vy)
{
    const int cx = x + w / 2;
    const int dir = facingRight ? 1 : -1;

    QVector<QPoint> torso = {
        QPoint(cx - 12, y + 16),
        QPoint(cx + 12, y + 16),
        QPoint(cx + 8, y + 34),
        QPoint(cx - 8, y + 34)
    };
    fillPolygon(torso, QColor(135, 95, 60));

    // Glowing dorsal tumors
    fillCircle(cx - dir * 6, y + 14, 4, QColor(140, 255, 45));
    fillCircle(cx - dir * 2, y + 10, 3, QColor(160, 255, 60));
    fillCircle(cx - dir * 9, y + 20, 3, QColor(140, 255, 45));

    fillCircle(cx + dir * 6, y + 16, 7, QColor(110, 80, 52));
    turnOnPixel(cx + dir * 8, y + 15, QColor(255, 235, 40));

    if (vy < 0)
    {
        drawThickLine(cx - 6, y + 32, cx - 12, y + h, 4, QColor(110, 80, 52));
        drawThickLine(cx + 6, y + 32, cx + 12, y + h, 4, QColor(110, 80, 52));
    }
    else
    {
        drawThickLine(cx - 6, y + 32, cx - 10, y + h, 5, QColor(110, 80, 52));
        drawThickLine(cx + 6, y + 32, cx + 10, y + h, 5, QColor(110, 80, 52));
    }
}

void MainWindow::drawZombieFlying(int x, int y, int w, int h, bool facingRight, int phase)
{
    const int cx = x + w / 2;
    const int cy = y + h / 2;
    const int wingFlap = qRound(std::sin(phase * M_PI / 180.0) * 10.0);
    const int dir = facingRight ? 1 : -1;

    fillCircle(cx, cy, 6, QColor(68, 85, 75));

    QVector<QPoint> leftWing = {
        QPoint(cx, cy),
        QPoint(cx - 20, cy - 14 + wingFlap),
        QPoint(cx - 26, cy + 2 + wingFlap),
        QPoint(cx - 10, cy + 8)
    };
    fillPolygon(leftWing, QColor(48, 62, 52));

    QVector<QPoint> rightWing = {
        QPoint(cx, cy),
        QPoint(cx + 20, cy - 14 + wingFlap),
        QPoint(cx + 26, cy + 2 + wingFlap),
        QPoint(cx + 10, cy + 8)
    };
    fillPolygon(rightWing, QColor(48, 62, 52));

    drawLine(cx, cy, cx - 20, cy - 14 + wingFlap, QColor(130, 220, 110));
    drawLine(cx, cy, cx + 20, cy - 14 + wingFlap, QColor(130, 220, 110));

    fillCircle(cx + dir * 2, cy - 6, 5, QColor(140, 150, 135));
    turnOnPixel(cx + dir * 2 - 2, cy - 7, QColor(255, 40, 30));
    turnOnPixel(cx + dir * 2 + 2, cy - 7, QColor(255, 40, 30));
}

// ============================================================
// COLLISION & COMBAT
// ============================================================

void MainWindow::checkCollisions()
{
    const QRect pRect = playerRect();
    bool stompedThisFrame = false;

    const double previousPlayerBottom = previousPlayerY + player.height;
    const double currentPlayerBottom = player.y + player.height;
    const bool descendingAcrossFrame = player.y > previousPlayerY + 0.1 || player.velocityY > 0.0;

    for (Enemy &e : enemies)
    {
        if (!e.active) continue;
        const QRect er(qRound(e.x + 3), qRound(e.y + 2), e.width - 6, e.height - 2);
        if (!pRect.intersects(er)) continue;

        const double enemyTop = er.top();
        const bool horizontalOverlap = pRect.right() >= er.left() + 2 && pRect.left() <= er.right() - 2;
        const bool crossedTopFromAbove = previousPlayerBottom <= enemyTop + 10.0 && currentPlayerBottom >= enemyTop;

        if (descendingAcrossFrame && horizontalOverlap && crossedTopFromAbove)
        {
            e.active = false;
            playEffect(stompPlayer);
            playEffect(zombiePlayer);
            stompedThisFrame = true;
            score += player.doubleScoreFrames > 0 ? 250 : 125;
            player.velocityY = -8.8;
            player.stompGraceFrames = 12;
            player.grounded = false;
            player.swimming = false;
            player.y = enemyTop - player.height - 1;
            flashFrames = 5;

            for (int s = 0; s < 6; ++s)
                acidSplashes.append(AcidSplash{qRound(e.x + e.width / 2 + randomInt(-12, 12)),
                                               qRound(enemyTop + randomInt(-6, 6)), 8,
                                               QColor(100, 255, 60)});
        }
    }

    if (player.invulnerableFrames <= 0)
    {
        for (Raindrop &drop : raindrops)
        {
            if (!drop.active) continue;

            QRect protectionRect = pRect;
            if (player.umbrellaTier == 1)
                protectionRect = pRect.adjusted(-14, -18, 14, 0);
            else if (player.umbrellaTier == 2)
                protectionRect = pRect.adjusted(-24, -26, 24, 6);
            else if (player.umbrellaTier == 3)
                protectionRect = pRect.adjusted(-36, -34, 36, 12);

            if (protectionRect.intersects(raindropRect(drop)))
            {
                drop.active = false;
                acidSplashes.append(AcidSplash{qRound(drop.x), qRound(drop.y), 4, getLevelTheme(currentLevel).rainColor});

                if (!stompedThisFrame && player.stompGraceFrames <= 0 && !protectedFromRain())
                {
                    player.health--;
                    playEffect(acidPlayer);
                    playEffect(hurtPlayer);
                    player.invulnerableFrames = 95;
                    flashFrames = 14;
                    if (player.health <= 0) { endGame(); return; }
                }
            }
        }
    }

    if (!stompedThisFrame && player.stompGraceFrames <= 0)
    {
        for (Enemy &e : enemies)
        {
            if (!e.active) continue;
            const QRect er(qRound(e.x + 3), qRound(e.y + 2), e.width - 6, e.height - 2);
            if (!pRect.intersects(er) || player.invulnerableFrames > 0) continue;

            if (player.shieldFrames > 0)
            {
                player.shieldFrames = std::max(0, player.shieldFrames - 60);
            }
            else
            {
                player.health--;
                playEffect(snakePlayer);
                playEffect(hurtPlayer);
                player.invulnerableFrames = 90;
                player.velocityY = -6.0;
                flashFrames = 14;
            }
            if (player.health <= 0) { endGame(); return; }
            break;
        }
    }

    for (Collectible &item : collectibles)
    {
        if (!item.active) continue;
        if (playerRect().intersects(collectibleRect(item)))
        {
            applyCollectible(item);
            item.active = false;
        }
    }
}

void MainWindow::applyCollectible(Collectible &item)
{
    switch (item.type)
    {
    case STAR:
        score += 150;
        break;

    case APPLE:
        score += 250;
        break;

    case UMBRELLA:
        player.umbrellaTier = std::max(player.umbrellaTier, 1);
        player.umbrellaFrames = std::max(player.umbrellaFrames, 1200); // 20s
        score += 60;
        break;

    case BIG_UMBRELLA:
        player.umbrellaTier = std::max(player.umbrellaTier, 2);
        player.umbrellaFrames = std::max(player.umbrellaFrames, 1800); // 30s
        score += 90;
        break;

    case LARGE_UMBRELLA:
        player.umbrellaTier = 3;
        player.umbrellaFrames = 2400; // 40s
        player.shieldFrames = std::max(player.shieldFrames, 2400); // Doubles as full Rad Shield!
        score += 140;
        break;

    case HEALTH_POWER:
        if (player.health < MAX_HEALTH) playEffect(lifeUpPlayer);
        player.health = std::min(MAX_HEALTH, player.health + 1);
        score += 150;
        break;

    case ROBOT_PET:
        // Activate Friendly Robot Companion Drone (shorter on higher difficulties)
        robot.active = true;
        robot.kind = ALLY_CYBER_DRONE;
        robot.activeFrames = std::max(480, qRound(1800.0 / difficultyMultiplier()));
        robot.x = player.x - 30;
        robot.y = player.y - 35;
        robot.shootCooldown = 15;
        playEffect(lifeUpPlayer);
        score += 200;
        break;

    case MEDIC_PET:
        robot.active = true;
        robot.kind = ALLY_MEDIC_BOT;
        robot.activeFrames = std::max(480, qRound(1800.0 / difficultyMultiplier()));
        robot.x = player.x - 30;
        robot.y = player.y - 35;
        robot.shootCooldown = 180;
        playEffect(lifeUpPlayer);
        score += 200;
        break;

    case AEGIS_PET:
        robot.active = true;
        robot.kind = ALLY_AEGIS_DRONE;
        robot.activeFrames = std::max(480, qRound(1800.0 / difficultyMultiplier()));
        robot.x = player.x - 30;
        robot.y = player.y - 35;
        playEffect(lifeUpPlayer);
        score += 200;
        break;

    case SPEED_BOOST: player.speedBoostFrames = 360; score += 75; break;
    case SHIELD_POWER: player.shieldFrames = 720; score += 100; break;
    case JUMP_BOOST: player.jumpBoostFrames = 480; score += 75; break;
    case MAGNET_POWER: player.magnetFrames = 480; score += 75; break;
    case SLOW_RAIN: player.slowRainFrames = 420; score += 100; break;
    case DOUBLE_SCORE: player.doubleScoreFrames = 480; score += 75; break;
    case LANTERN_POWER: player.lanternFrames = 600; score += 120; playEffect(powerupPlayer); break;
    }
}

void MainWindow::updateDifficulty()
{
    difficultyLevel = currentLevel;
}

void MainWindow::updatePowerTimers()
{
    if (player.stompGraceFrames > 0) player.stompGraceFrames--;

    if (player.umbrellaFrames > 0)
    {
        player.umbrellaFrames--;
        if (player.umbrellaFrames == 0)
            player.umbrellaTier = 0;
    }
    player.bigUmbrellaFrames = (player.umbrellaTier >= 2) ? player.umbrellaFrames : 0;

    if (player.speedBoostFrames > 0) player.speedBoostFrames--;
    if (player.shieldFrames > 0) player.shieldFrames--;
    if (player.jumpBoostFrames > 0) player.jumpBoostFrames--;
    if (player.magnetFrames > 0) player.magnetFrames--;
    if (player.slowRainFrames > 0) player.slowRainFrames--;
    if (player.doubleScoreFrames > 0) player.doubleScoreFrames--;
    if (player.lanternFrames > 0) player.lanternFrames--;
}

// ============================================================
// KEYBOARD CONTROLS
// ============================================================

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    switch (event->key())
    {
    case Qt::Key_Left:
    case Qt::Key_A:
        if (gameState == START_SCREEN)
        {
            const int n = characterProfiles().size();
            selectedCharacterIndex = (selectedCharacterIndex - 1 + n) % n;
            renderScene();
        }
        else
            moveLeft = true;
        break;

    case Qt::Key_Right:
    case Qt::Key_D:
        if (gameState == START_SCREEN)
        {
            const int n = characterProfiles().size();
            selectedCharacterIndex = (selectedCharacterIndex + 1) % n;
            renderScene();
        }
        else
            moveRight = true;
        break;

    case Qt::Key_M:
        if (gameState == START_SCREEN)
        {
            currentMode = static_cast<GameMode>((static_cast<int>(currentMode) + 1) % 4);
            renderScene();
        }
        break;

    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (gameState == START_SCREEN)
        {
            const auto chars = characterProfiles();
            if (highScore >= chars[selectedCharacterIndex].unlockScore)
                startGame();
        }
        else if (gameState == LEVEL_CLEARED)
        {
            gameState = PLAYING;
            levelBannerFrames = 110;
            loadLevel(currentLevel + 1);
            setGameplayMusicActive(true);
            gameTimer->start();
            renderScene();
        }
        else if (gameState == VICTORY_SCREEN)
        {
            endlessActive = true;
            gameState = PLAYING;
            loadLevel(1);
            gameTimer->start();
            renderScene();
        }
        else if (gameState == GAME_OVER) restartGame();
        break;

    case Qt::Key_Space:
        if (gameState == START_SCREEN)
        {
            const auto chars = characterProfiles();
            if (currentMode == MODE_PEACEFUL || highScore >= chars[selectedCharacterIndex].unlockScore)
                startGame();
        }
        else if (gameState == LEVEL_CLEARED)
        {
            gameState = PLAYING;
            levelBannerFrames = 110;
            loadLevel(currentLevel + 1);
            setGameplayMusicActive(true);
            gameTimer->start();
            renderScene();
        }
        else if (gameState == VICTORY_SCREEN)
        {
            endlessActive = true;
            gameState = PLAYING;
            loadLevel(1);
            gameTimer->start();
            renderScene();
        }
        else if (gameState == PLAYING)
        {
            jumpQueued = true;
            jumpBufferFrames = 8;
        }
        break;

    case Qt::Key_Up:
    case Qt::Key_W:
        if (gameState == START_SCREEN)
        {
            // Up arrow INCREASES difficulty (Trinity -> ... -> Tsar Bomba)
            currentDifficulty = static_cast<DifficultySetting>((static_cast<int>(currentDifficulty) + 1) % 7);
            renderScene();
        }
        else if (gameState == PLAYING)
        {
            if (isLadderAt(player.x + player.width / 2.0, player.y + player.height / 2.0) ||
                isLadderAt(player.x + player.width / 2.0, player.y + player.height - 4))
                moveUp = true;
            else { jumpQueued = true; jumpBufferFrames = 8; }
        }
        break;

    case Qt::Key_S:
        if (gameState == PLAYING && currentMode != MODE_IRONMAN)
        {
            saveCheckpoint(saveSlots[activeSaveSlot].occupied ? saveSlots[activeSaveSlot].checkpointLevel : 1);
            saveHighScore();
        }
        break;

    case Qt::Key_Down:
        if (gameState == START_SCREEN)
        {
            // Down arrow DECREASES difficulty
            currentDifficulty = static_cast<DifficultySetting>((static_cast<int>(currentDifficulty) + 6) % 7);
            renderScene();
        }
        else
        {
            moveDown = true;
            if (gameState == PLAYING && player.grounded)
            {
                const double cx = player.x + player.width / 2.0;
                const double cy = player.y + player.height / 2.0;
                if (!isLadderAt(cx, cy))
                {
                    // Disengage platform surface to immediately initiate drop-down
                    player.y += 2.0;
                    player.velocityY = 1.0;
                    player.grounded = false;
                }
            }
        }
        break;

    case Qt::Key_F11:
    case Qt::Key_F:
        toggleFullScreen();
        break;

    case Qt::Key_R:
        if (gameState == GAME_OVER)
            restartGame();
        break;

    case Qt::Key_P:
        if (gameState == PLAYING)
        {
            pauseGame = !pauseGame;
            setGameplayMusicActive(!pauseGame);
            renderScene();
        }
        break;

    case Qt::Key_Backspace:
        if (gameState == PLAYING || gameState == LEVEL_CLEARED)
        {
            if (currentMode == MODE_IRONMAN)
                clearSlot(activeSaveSlot);
            else
                saveCheckpoint(saveSlots[activeSaveSlot].occupied ? saveSlots[activeSaveSlot].checkpointLevel : 1);
            saveHighScore();
            gameTimer->stop();
            setGameplayMusicActive(false);
            gameState = START_SCREEN;
            ui->startButton->show();
            ui->restartButton->show();
            ui->exitButton->show();
            renderScene();
        }
        else if (gameState == VICTORY_SCREEN)
        {
            gameState = START_SCREEN;
            ui->startButton->show();
            ui->restartButton->show();
            ui->exitButton->show();
            renderScene();
        }
        break;

    case Qt::Key_Escape:
        if (showHelpOverlay)
        {
            showHelpOverlay = false;
            renderScene();
        }
        else if (isFullScreen())
        {
            toggleFullScreen();
        }
        break;

    default:
        QMainWindow::keyPressEvent(event);
        return;
    }
    event->accept();
}

void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    if (event->key() == Qt::Key_Left || event->key() == Qt::Key_A)
        moveLeft = false;
    else if (event->key() == Qt::Key_Right || event->key() == Qt::Key_D)
        moveRight = false;
    else if (event->key() == Qt::Key_Up || event->key() == Qt::Key_W)
        moveUp = false;
    else if (event->key() == Qt::Key_Down || event->key() == Qt::Key_S)
        moveDown = false;
    else
    {
        QMainWindow::keyReleaseEvent(event);
        return;
    }
    event->accept();
}

void MainWindow::mousePressEvent(QMouseEvent *event)
{
    if (!ui || !ui->frame)
    {
        QMainWindow::mousePressEvent(event);
        return;
    }

    const QPoint pos = ui->frame->mapFrom(this, event->pos());

    if (gameState == START_SCREEN)
    {
        if (showHelpOverlay)
        {
            showHelpOverlay = false;
            renderScene();
            event->accept();
            return;
        }
        if (menuHelpRect.contains(pos))
        {
            showHelpOverlay = true;
            renderScene();
            event->accept();
            return;
        }
        if (menuForgetRect.contains(pos))
        {
            highScore = 0;
            selectedCharacterIndex = 0;
            QSettings settings("CG_Lab", "NuclearRaindropEvasion");
            settings.setValue("highScore", 0);
            settings.setValue("selectedCharacter", 0);
            renderScene();
            event->accept();
            return;
        }
        if (openDropdown != 0)
        {
            for (int i = 0; i < dropdownItemRects.size(); ++i)
            {
                if (dropdownItemRects[i].contains(pos))
                {
                    if (openDropdown == 1) selectedCharacterIndex = i;
                    else if (openDropdown == 2) currentDifficulty = static_cast<DifficultySetting>(i);
                    else if (openDropdown == 3) currentMode = static_cast<GameMode>(i);
                    openDropdown = 0;
                    renderScene();
                    event->accept();
                    return;
                }
            }
            openDropdown = 0;
            renderScene();
            event->accept();
            return;
        }

        for (int i = 0; i < 4; ++i)
        {
            if (menuSlotRects[i].contains(pos))
            {
                loadFromSlot(i);
                event->accept();
                return;
            }
        }

        const int n = characterProfiles().size();
        if (menuCharDropRect.contains(pos))
        {
            openDropdown = 1;
            renderScene();
        }
        else if (menuCharPrevRect.contains(pos))
        {
            selectedCharacterIndex = (selectedCharacterIndex - 1 + n) % n;
            renderScene();
        }
        else if (menuCharNextRect.contains(pos))
        {
            selectedCharacterIndex = (selectedCharacterIndex + 1) % n;
            renderScene();
        }
        else if (menuDiffDropRect.contains(pos))
        {
            openDropdown = 2;
            renderScene();
        }
        else if (menuDiffPrevRect.contains(pos))
        {
            currentDifficulty = static_cast<DifficultySetting>((static_cast<int>(currentDifficulty) + 6) % 7);
            renderScene();
        }
        else if (menuDiffNextRect.contains(pos))
        {
            currentDifficulty = static_cast<DifficultySetting>((static_cast<int>(currentDifficulty) + 1) % 7);
            renderScene();
        }
        else if (menuModeRect.contains(pos))
        {
            openDropdown = 3;
            renderScene();
        }
        else if (menuDeployRect.contains(pos))
        {
            const auto chars = characterProfiles();
            if (currentMode == MODE_PEACEFUL || highScore >= chars[selectedCharacterIndex].unlockScore)
                startGame();
        }
        event->accept();
        return;
    }
    else if (gameState == LEVEL_CLEARED)
    {
        if (levelCharPrevRect.contains(pos))
        {
            const auto chars = characterProfiles();
            for (int step = 1; step <= chars.size(); ++step)
            {
                int cand = (selectedCharacterIndex - step + chars.size()) % chars.size();
                if (currentMode == MODE_PEACEFUL || highScore >= chars[cand].unlockScore)
                {
                    selectedCharacterIndex = cand;
                    player.maxHealth = chars[cand].initialHealth;
                    player.health = std::min(player.health, player.maxHealth);
                    player.normalSpeed = chars[cand].speed;
                    player.jumpPower = chars[cand].jumpPower;
                    break;
                }
            }
            renderScene();
            event->accept();
            return;
        }
        else if (levelCharNextRect.contains(pos))
        {
            const auto chars = characterProfiles();
            for (int step = 1; step <= chars.size(); ++step)
            {
                int cand = (selectedCharacterIndex + step) % chars.size();
                if (currentMode == MODE_PEACEFUL || highScore >= chars[cand].unlockScore)
                {
                    selectedCharacterIndex = cand;
                    player.maxHealth = chars[cand].initialHealth;
                    player.health = std::min(player.health, player.maxHealth);
                    player.normalSpeed = chars[cand].speed;
                    player.jumpPower = chars[cand].jumpPower;
                    break;
                }
            }
            renderScene();
            event->accept();
            return;
        }
        gameState = PLAYING;
        levelBannerFrames = 110;
        loadLevel(currentLevel + 1);
        gameTimer->start();
        renderScene();
        event->accept();
        return;
    }
    else if (gameState == VICTORY_SCREEN)
    {
        if (victoryEndlessRect.contains(pos))
        {
            endlessActive = true;
            gameState = PLAYING;
            loadLevel(1);
            gameTimer->start();
            renderScene();
        }
        else if (victoryMenuRect.contains(pos))
        {
            gameState = START_SCREEN;
            ui->startButton->show();
            ui->restartButton->show();
            ui->exitButton->show();
            renderScene();
        }
        event->accept();
        return;
    }

    QMainWindow::mousePressEvent(event);
}

// ============================================================
// RASTER FRAMEBUFFER & 2D CAMERA
// ============================================================

void MainWindow::clearFrame(const QColor &color)
{
    frameBuffer.fill(color);
}

void MainWindow::presentFrame()
{
    ui->frame->setPixmap(QPixmap::fromImage(frameBuffer));
}

void MainWindow::turnOnPixel(int x, int y, const QColor &color)
{
    const int sx = x - cameraOffsetX;
    const int sy = y - cameraOffsetY;
    if (sx < 0 || sy < 0 || sx >= frameBuffer.width() || sy >= frameBuffer.height())
        return;

    frameBuffer.setPixelColor(sx, sy, color);
}

void MainWindow::drawLine(int x1, int y1, int x2, int y2, const QColor &color)
{
    int dx = std::abs(x2 - x1);
    int dy = std::abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx - dy;

    while (true)
    {
        turnOnPixel(x1, y1, color);
        if (x1 == x2 && y1 == y2) break;

        int e2 = 2 * err;
        if (e2 > -dy)
        {
            err -= dy;
            x1 += sx;
        }
        if (e2 < dx)
        {
            err += dx;
            y1 += sy;
        }
    }
}

void MainWindow::drawCircle(int xc, int yc, int radius, const QColor &color)
{
    if (radius <= 0) return;

    int x = 0;
    int y = radius;
    int d = 1 - radius;

    auto plot8 = [&](int px, int py)
    {
        turnOnPixel(xc + px, yc + py, color);
        turnOnPixel(xc - px, yc + py, color);
        turnOnPixel(xc + px, yc - py, color);
        turnOnPixel(xc - px, yc - py, color);
        turnOnPixel(xc + py, yc + px, color);
        turnOnPixel(xc - py, yc + px, color);
        turnOnPixel(xc + py, yc - px, color);
        turnOnPixel(xc - py, yc - px, color);
    };

    while (x <= y)
    {
        plot8(x, y);
        if (d < 0)
            d += 2 * x + 3;
        else
        {
            d += 2 * (x - y) + 5;
            y--;
        }
        x++;
    }
}

void MainWindow::fillCircle(int xc, int yc, int radius, const QColor &color)
{
    if (radius <= 0) return;

    for (int y = -radius; y <= radius; ++y)
    {
        int xx = static_cast<int>(std::floor(std::sqrt(
            static_cast<double>(radius * radius - y * y))));
        drawLine(xc - xx, yc + y, xc + xx, yc + y, color);
    }
}

void MainWindow::drawEllipse(int xc, int yc, int rx, int ry, const QColor &color)
{
    if (rx <= 0 || ry <= 0) return;

    double rx2 = static_cast<double>(rx) * rx;
    double ry2 = static_cast<double>(ry) * ry;
    double x = 0;
    double y = ry;
    double px = 0;
    double py = 2 * rx2 * y;
    double p = ry2 - rx2 * ry + 0.25 * rx2;

    auto plot4 = [&](int pxl, int pyl)
    {
        turnOnPixel(xc + pxl, yc + pyl, color);
        turnOnPixel(xc - pxl, yc + pyl, color);
        turnOnPixel(xc + pxl, yc - pyl, color);
        turnOnPixel(xc - pxl, yc - pyl, color);
    };

    while (px < py)
    {
        plot4(qRound(x), qRound(y));
        x++;
        px += 2 * ry2;
        if (p < 0)
            p += ry2 + px;
        else
        {
            y--;
            py -= 2 * rx2;
            p += ry2 + px - py;
        }
    }

    p = ry2 * (x + 0.5) * (x + 0.5) + rx2 * (y - 1) * (y - 1) - rx2 * ry2;
    while (y >= 0)
    {
        plot4(qRound(x), qRound(y));
        y--;
        py -= 2 * rx2;
        if (p > 0)
            p += rx2 - py;
        else
        {
            x++;
            px += 2 * ry2;
            p += rx2 - py + px;
        }
    }
}

void MainWindow::fillEllipse(int xc, int yc, int rx, int ry, const QColor &color)
{
    if (rx <= 0 || ry <= 0) return;

    for (int y = -ry; y <= ry; ++y)
    {
        double term = 1.0 - (static_cast<double>(y) * y) / (static_cast<double>(ry) * ry);
        int xx = static_cast<int>(std::floor(rx * std::sqrt(std::max(0.0, term))));
        drawLine(xc - xx, yc + y, xc + xx, yc + y, color);
    }
}

void MainWindow::fillPolygon(const QVector<QPoint> &points, const QColor &color)
{
    if (points.size() < 3) return;

    int minY = points[0].y();
    int maxY = points[0].y();
    for (const QPoint &p : points)
    {
        minY = std::min(minY, p.y());
        maxY = std::max(maxY, p.y());
    }

    const int visibleWorldTop = cameraOffsetY;
    const int visibleWorldBottom = cameraOffsetY + canvasHeight - 1;
    minY = std::max(visibleWorldTop, minY);
    maxY = std::min(visibleWorldBottom, maxY);

    for (int y = minY; y <= maxY; ++y)
    {
        QVector<int> intersections;
        for (int i = 0; i < points.size(); ++i)
        {
            QPoint p1 = points[i];
            QPoint p2 = points[(i + 1) % points.size()];
            if (p1.y() == p2.y()) continue;

            int lowerY = std::min(p1.y(), p2.y());
            int upperY = std::max(p1.y(), p2.y());

            if (y >= lowerY && y < upperY)
            {
                double x = p1.x() + (static_cast<double>(y - p1.y()) * (p2.x() - p1.x())) /
                                        static_cast<double>(p2.y() - p1.y());
                intersections.append(qRound(x));
            }
        }

        std::sort(intersections.begin(), intersections.end());
        const int visibleWorldLeft = cameraOffsetX;
        const int visibleWorldRight = cameraOffsetX + canvasWidth - 1;

        for (int i = 0; i + 1 < intersections.size(); i += 2)
        {
            int x1 = std::max(visibleWorldLeft, intersections[i]);
            int x2 = std::min(visibleWorldRight, intersections[i + 1]);
            if (x1 <= x2)
                drawLine(x1, y, x2, y, color);
        }
    }
}

void MainWindow::drawPolygon(const QVector<QPoint> &points, const QColor &color)
{
    if (points.size() < 2) return;
    fillPolygon(points, color);
    for (int i = 0; i < points.size(); ++i)
    {
        const QPoint &p1 = points[i];
        const QPoint &p2 = points[(i + 1) % points.size()];
        drawLine(p1.x(), p1.y(), p2.x(), p2.y(), QColor(215, 235, 220));
    }
}

void MainWindow::drawThickLine(int x1, int y1, int x2, int y2, int thickness, const QColor &color)
{
    int half = std::max(1, thickness / 2);
    for (int i = -half; i <= half; ++i)
    {
        drawLine(x1 + i, y1, x2 + i, y2, color);
        drawLine(x1, y1 + i, x2, y2 + i, color);
    }
}

void MainWindow::drawStar(int cx, int cy, int outerRadius, int innerRadius, const QColor &color)
{
    QVector<QPoint> points;
    points.reserve(10);
    const double pi = std::acos(-1.0);
    for (int i = 0; i < 10; ++i)
    {
        double angle = -pi / 2.0 + i * pi / 5.0;
        int radius = (i % 2 == 0) ? outerRadius : innerRadius;
        points.append(QPoint(
            qRound(cx + radius * std::cos(angle)),
            qRound(cy + radius * std::sin(angle))));
    }
    fillPolygon(points, color);
    for (int i = 0; i < points.size(); ++i)
        drawLine(points[i].x(), points[i].y(),
                 points[(i + 1) % points.size()].x(),
                 points[(i + 1) % points.size()].y(),
                 QColor(255, 255, 180));
}

void MainWindow::drawApple(int cx, int cy, int radius)
{
    drawRations(cx, cy, radius);
}

void MainWindow::drawRations(int cx, int cy, int size)
{
    QVector<QPoint> tin = {
        QPoint(cx - size, cy - size / 2),
        QPoint(cx + size, cy - size / 2),
        QPoint(cx + size, cy + size / 2),
        QPoint(cx - size, cy + size / 2)
    };
    fillPolygon(tin, QColor(140, 150, 155));
    drawThickLine(cx - size, cy - size / 2, cx + size, cy - size / 2, 2, QColor(220, 225, 230));
    drawThickLine(cx - size, cy + size / 2, cx + size, cy + size / 2, 2, QColor(220, 225, 230));
    drawLine(cx - size + 2, cy - 2, cx + size - 2, cy - 2, QColor(45, 180, 75));
    drawLine(cx - size + 2, cy + 2, cx + size - 2, cy + 2, QColor(45, 180, 75));
    turnOnPixel(cx, cy, QColor(255, 255, 255));
}

void MainWindow::drawFuelRod(int cx, int cy, int size)
{
    LevelTheme th = getLevelTheme(currentLevel);
    QVector<QPoint> rod = {
        QPoint(cx - size / 2, cy - size),
        QPoint(cx + size / 2, cy - size),
        QPoint(cx + size / 2, cy + size),
        QPoint(cx - size / 2, cy + size)
    };
    fillPolygon(rod, th.rainColor);

    drawLine(cx - size / 2 - 2, cy - size, cx + size / 2 + 2, cy - size, QColor(240, 200, 40));
    drawLine(cx - size / 2 - 2, cy + size, cx + size / 2 + 2, cy + size, QColor(240, 200, 40));
    drawLine(cx - size / 2, cy - size / 2, cx + size / 2, cy - size / 2, QColor(30, 30, 30));
    drawLine(cx - size / 2, cy + size / 2, cx + size / 2, cy + size / 2, QColor(30, 30, 30));
    drawCircle(cx, cy, size + 2, th.rainCore);
}

void MainWindow::drawMedkit(int cx, int cy, int size)
{
    QVector<QPoint> box = {
        QPoint(cx - size, cy - size * 3 / 4),
        QPoint(cx + size, cy - size * 3 / 4),
        QPoint(cx + size, cy + size * 3 / 4),
        QPoint(cx - size, cy + size * 3 / 4)
    };
    fillPolygon(box, QColor(245, 248, 250));
    drawLine(cx - 4, cy - size * 3 / 4 - 3, cx + 4, cy - size * 3 / 4 - 3, QColor(80, 85, 90));
    drawLine(cx - 4, cy - size * 3 / 4 - 3, cx - 4, cy - size * 3 / 4, QColor(80, 85, 90));
    drawLine(cx + 4, cy - size * 3 / 4 - 3, cx + 4, cy - size * 3 / 4, QColor(80, 85, 90));
    drawThickLine(cx - 5, cy, cx + 5, cy, 2, QColor(235, 45, 60));
    drawThickLine(cx, cy - 5, cx, cy + 5, 2, QColor(235, 45, 60));
}

void MainWindow::drawUmbrella(int cx, int cy, int radius, const QColor &color, int tier)
{
    int r = radius;
    int handle = 24;
    if (tier == 1) { r = 16; handle = 18; }
    else if (tier == 2) { r = 24; handle = 24; }
    else if (tier == 3) { r = 32; handle = 28; }

    for (int x = -r; x <= r; ++x)
    {
        double ratio = static_cast<double>(x) / r;
        int h = qRound(std::sqrt(std::max(0.0, 1.0 - ratio * ratio)) * r * 0.58);
        drawLine(cx + x, cy, cx + x, cy - h, color);
    }

    if (tier == 2)
    {
        drawLine(cx - r / 2, cy - 4, cx - r / 4, cy - 10, QColor(30, 30, 30));
        drawLine(cx + r / 4, cy - 10, cx + r / 2, cy - 4, QColor(30, 30, 30));
    }
    else if (tier == 3)
    {
        drawCircle(cx, cy - 4, r + 4, QColor(80, 255, 220));
    }

    drawLine(cx - r, cy, cx, cy - static_cast<int>(r * 0.58), QColor(245, 245, 255));
    drawLine(cx, cy - static_cast<int>(r * 0.58), cx + r, cy, QColor(245, 245, 255));
    drawThickLine(cx, cy, cx, cy + handle, 2, QColor(220, 230, 240));
    drawCircle(cx + 4, cy + handle, 4, QColor(220, 230, 240));
}

void MainWindow::drawHeart(int cx, int cy, int size, const QColor &color, bool filled)
{
    if (filled)
    {
        fillCircle(cx - size / 2, cy - size / 4, size / 2, color);
        fillCircle(cx + size / 2, cy - size / 4, size / 2, color);
        QVector<QPoint> points = {
            QPoint(cx - size, cy - size / 4),
            QPoint(cx + size, cy - size / 4),
            QPoint(cx, cy + size)
        };
        fillPolygon(points, color);
        turnOnPixel(cx - size / 2, cy - size / 3, QColor(255, 220, 230));
    }
    else
    {
        drawCircle(cx - size / 2, cy - size / 4, size / 2, color);
        drawCircle(cx + size / 2, cy - size / 4, size / 2, color);
        drawLine(cx - size, cy - size / 4, cx, cy + size, color);
        drawLine(cx + size, cy - size / 4, cx, cy + size, color);
    }
}

void MainWindow::drawLightning(int cx, int cy, int size, const QColor &color)
{
    QVector<QPoint> bolt = {
        QPoint(cx + size / 4, cy - size),
        QPoint(cx - size / 3, cy),
        QPoint(cx, cy),
        QPoint(cx - size / 4, cy + size),
        QPoint(cx + size / 3, cy - size / 5),
        QPoint(cx, cy - size / 5)
    };
    fillPolygon(bolt, color);
}

void MainWindow::drawShield(int cx, int cy, int size, const QColor &color)
{
    QVector<QPoint> shield = {
        QPoint(cx, cy - size),
        QPoint(cx + size, cy - size / 2),
        QPoint(cx + size * 3 / 4, cy + size / 2),
        QPoint(cx, cy + size),
        QPoint(cx - size * 3 / 4, cy + size / 2),
        QPoint(cx - size, cy - size / 2)
    };
    fillPolygon(shield, color);
    drawLine(cx, cy - size / 2, cx, cy + size / 2, QColor(235, 255, 240));
    drawLine(cx - size / 2, cy, cx + size / 2, cy, QColor(235, 255, 240));
}

// ============================================================
// BITMAP FONT RASTERIZATION
// ============================================================

const QVector<QString> &MainWindow::glyph(char c) const
{
    static const QVector<QString> blank = {
        ".....", ".....", ".....", ".....", ".....", ".....", "....."
    };

    static const QVector<QString> A = {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"};
    static const QVector<QString> B = {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."};
    static const QVector<QString> C = {".####", "#....", "#....", "#....", "#....", "#....", ".####"};
    static const QVector<QString> D = {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."};
    static const QVector<QString> E = {"#####", "#....", "#....", "####.", "#....", "#....", "#####"};
    static const QVector<QString> F = {"#####", "#....", "#....", "####.", "#....", "#....", "#...."};
    static const QVector<QString> G = {".####", "#....", "#....", "#.###", "#...#", "#...#", ".###."};
    static const QVector<QString> H = {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"};
    static const QVector<QString> I = {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "#####"};
    static const QVector<QString> J = {"..###", "...#.", "...#.", "...#.", "#..#.", "#..#.", ".##.."};
    static const QVector<QString> K = {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"};
    static const QVector<QString> L = {"#....", "#....", "#....", "#....", "#....", "#....", "#####"};
    static const QVector<QString> M = {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"};
    static const QVector<QString> N = {"#...#", "##..#", "##..#", "#.#.#", "#..##", "#..##", "#...#"};
    static const QVector<QString> O = {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."};
    static const QVector<QString> P = {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."};
    static const QVector<QString> Q = {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"};
    static const QVector<QString> R = {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"};
    static const QVector<QString> S = {".####", "#....", "#....", ".###.", "....#", "....#", "####."};
    static const QVector<QString> T = {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."};
    static const QVector<QString> U = {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."};
    static const QVector<QString> V = {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."};
    static const QVector<QString> W = {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"};
    static const QVector<QString> X = {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"};
    static const QVector<QString> Y = {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."};
    static const QVector<QString> Z = {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"};

    static const QVector<QString> zero = {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."};
    static const QVector<QString> one  = {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."};
    static const QVector<QString> two  = {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"};
    static const QVector<QString> three= {"####.", "....#", "....#", ".###.", "....#", "....#", "####."};
    static const QVector<QString> four = {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."};
    static const QVector<QString> five = {"#####", "#....", "#....", "####.", "....#", "....#", "####."};
    static const QVector<QString> six  = {".###.", "#....", "#....", "####.", "#...#", "#...#", ".###."};
    static const QVector<QString> seven= {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."};
    static const QVector<QString> eight= {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."};
    static const QVector<QString> nine = {".###.", "#...#", "#...#", ".####", "....#", "....#", ".###."};

    static const QVector<QString> dash = {".....", ".....", ".....", ".###.", ".....", ".....", "....."};
    static const QVector<QString> colon = {".....", "..#..", ".....", ".....", "..#..", ".....", "....."};
    static const QVector<QString> slash = {"....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...."};
    static const QVector<QString> exclamation = {"..#..", "..#..", "..#..", "..#..", ".....", "..#..", "....."};
    static const QVector<QString> plus = {".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."};

    switch (c)
    {
    case 'A': return A; case 'B': return B; case 'C': return C; case 'D': return D;
    case 'E': return E; case 'F': return F; case 'G': return G; case 'H': return H;
    case 'I': return I; case 'J': return J; case 'K': return K; case 'L': return L;
    case 'M': return M; case 'N': return N; case 'O': return O; case 'P': return P;
    case 'Q': return Q; case 'R': return R; case 'S': return S; case 'T': return T;
    case 'U': return U; case 'V': return V; case 'W': return W; case 'X': return X;
    case 'Y': return Y; case 'Z': return Z;
    case '0': return zero; case '1': return one; case '2': return two; case '3': return three;
    case '4': return four; case '5': return five; case '6': return six; case '7': return seven;
    case '8': return eight; case '9': return nine;
    case '-': return dash; case ':': return colon; case '/': return slash;
    case '!': return exclamation; case '+': return plus;
    default: return blank;
    }
}

void MainWindow::drawChar(int x, int y, char c, int scale, const QColor &color)
{
    const QVector<QString> &g = glyph(c);
    for (int row = 0; row < 7; ++row)
    {
        for (int col = 0; col < 5; ++col)
        {
            if (g[row][col] == '#')
            {
                for (int sy = 0; sy < scale; ++sy)
                    for (int sx = 0; sx < scale; ++sx)
                        turnOnPixel(x + col * scale + sx,
                                    y + row * scale + sy,
                                    color);
            }
        }
    }
}

void MainWindow::drawText(int x, int y, const QString &text, int scale, const QColor &color, int spacing)
{
    int cursorX = x;
    for (QChar qc : text)
    {
        char c = qc.toLatin1();
        if (c == ' ')
        {
            cursorX += 4 * scale;
            continue;
        }
        drawChar(cursorX, y, c, scale, color);
        cursorX += 5 * scale + spacing * scale;
    }
}

int MainWindow::textWidth(const QString &text, int scale, int spacing) const
{
    int width = 0;
    for (QChar qc : text)
    {
        if (qc == ' ')
            width += 4 * scale;
        else
            width += 5 * scale + spacing * scale;
    }
    if (!text.isEmpty())
        width -= spacing * scale;
    return width;
}

// ============================================================
// SCENE RENDERING
// ============================================================

void MainWindow::renderScene()
{
    LevelTheme th = getLevelTheme(currentLevel);
    clearFrame(th.skyTop);

    if (gameState == START_SCREEN)
    {
        drawStartScreen();
    }
    else
    {
        // 1. Draw Viewport Background
        const int savedCamX = cameraOffsetX;
        const int savedCamY = cameraOffsetY;
        cameraOffsetX = 0;
        cameraOffsetY = 0;
        drawBackground();

        // 2. Draw World Entities (2D Camera)
        cameraOffsetX = savedCamX;
        cameraOffsetY = savedCamY;
        drawTerrain();
        drawExitShelter();
        drawRain();
        drawAcidSplashes();
        drawCollectibles();
        drawEnemies();
        drawPlayer();
        drawRobotPet();
        drawRobotLasers();
        drawLightningStrike();

        // 3. Draw HUD & Viewport Overlays
        cameraOffsetX = 0;
        cameraOffsetY = 0;
        drawHUD();

        if (levelBannerFrames > 0)
            drawLevelBanner();

        if (pauseGame && gameState == PLAYING)
        {
            int w = textWidth("PAUSED", 5);
            drawText((canvasWidth - w) / 2, canvasHeight / 2 - 30, "PAUSED", 5, QColor(255, 245, 120));
            drawText((canvasWidth - textWidth("PRESS P", 2)) / 2, canvasHeight / 2 + 15, "PRESS P", 2, QColor(200, 240, 210));
        }

        if (gameState == LEVEL_CLEARED)
            drawLevelClearedScreen();
        else if (gameState == VICTORY_SCREEN)
            drawVictoryScreen();
        else if (gameState == GAME_OVER)
            drawGameOverScreen();
    }

    presentFrame();
    updateStatusLabels();
}

void MainWindow::drawBackground()
{
    LevelTheme th = getLevelTheme(currentLevel);

    // Sky gradient matching active theme
    for (int y = 0; y < canvasHeight; ++y)
    {
        const double factor = static_cast<double>(y) / std::max(1, canvasHeight);
        int r = qRound(th.skyTop.red() + (th.skyBottom.red() - th.skyTop.red()) * factor);
        int g = qRound(th.skyTop.green() + (th.skyBottom.green() - th.skyTop.green()) * factor);
        int b = qRound(th.skyTop.blue() + (th.skyBottom.blue() - th.skyTop.blue()) * factor);
        const QRgb pixel = qRgb(r, g, b);

        auto *row = reinterpret_cast<QRgb *>(frameBuffer.scanLine(y));
        std::fill(row, row + canvasWidth, pixel);
    }

    // Parallax silhouettes (cooling towers, ruined chimneys, reactors)
    const int parallaxX = qRound(cameraSmoothX * 0.15);
    const int horizonY = canvasHeight - 110;

    for (int i = 0; i < 4; ++i)
    {
        const int towerX = (i * 380 - parallaxX) % (canvasWidth + 240) - 80;
        const int baseWidth = 58;
        const int topWidth = 40;
        const int towerHeight = 115;

        QVector<QPoint> tower = {
            QPoint(towerX - topWidth / 2, horizonY - towerHeight),
            QPoint(towerX + topWidth / 2, horizonY - towerHeight),
            QPoint(towerX + baseWidth / 2, horizonY),
            QPoint(towerX - baseWidth / 2, horizonY)
        };
        fillPolygon(tower, th.sceneryColor);

        // Warning red obstruction beacon
        turnOnPixel(towerX, horizonY - towerHeight - 2, QColor(255, 50, 40));
    }

    // Drifting clouds tinted to active sector
    const int drift = cloudOffset % 360;
    for (int i = -1; i < 5; ++i)
    {
        const int x = i * 360 - drift;
        const int baseY = (i % 2 == 0) ? 68 : 82;

        fillEllipse(x + 65,  baseY + 10, 58, 16, th.cloudShadow);
        fillEllipse(x + 105, baseY + 1,  52, 25, th.cloudBody);
        fillEllipse(x + 155, baseY - 6,  44, 30, th.cloudBody);
        fillEllipse(x + 195, baseY + 6,  56, 18, th.cloudShadow);
        fillEllipse(x + 120, baseY - 5,  30, 12, th.cloudHighlight);
        fillEllipse(x + 162, baseY - 10, 26, 11, th.cloudHighlight);
    }
}

int MainWindow::groundY() const
{
    return worldHeight - 80;
}

int MainWindow::waterSurfaceY() const
{
    return groundY() - 4;
}

int MainWindow::groundSurfaceY(double worldX) const
{
    const double x = std::max(0.0, std::min(static_cast<double>(worldWidth), worldX));
    const double period = 1120.0;
    const double local = std::fmod(x, period);
    const double phase = local / period;
    const double hill = 24.0 * (1.0 - std::cos(2.0 * M_PI * phase)) * 0.5;
    const double longRoll = 8.0 * (1.0 - std::cos(2.0 * M_PI * x / 2800.0)) * 0.5;
    return qRound(groundY() - hill - longRoll);
}

bool MainWindow::isSolidGroundAt(double worldX) const
{
    for (const TerrainFeature &f : terrainLayout())
        if ((f.type == PIT || f.type == WATER) && worldX >= f.x && worldX < f.x + f.width)
            return false;
    return true;
}

// ============================================================
// IRREGULAR / RANDOMIZED MULTI-PATH SECTOR LAYOUT (6200x1800)
// ============================================================

void MainWindow::generateLevelTerrain(int level)
{
    cachedTerrain.clear();
    const int gy = groundY();
    QRandomGenerator rng(static_cast<quint32>(level * 7919 + 104729));

    // Fallout Shelter Vault Bunker (Top-Right):
    cachedTerrain.append(TerrainFeature{worldWidth - 380, 240, 340, 18, PLATFORM}); // Shelter Deck
    cachedTerrain.append(TerrainFeature{worldWidth - 120, 240, 24, gy - 240, LADDER}); // East Express Ladder

    // Fixed vertical tiers spaced 110px apart (comfortably within 138px jump height of basic Scavenger)
    // Deterministic per level so platform locations are identical every time you play!
    const int tierStep = 110;
    const int numTiers = (gy - 220) / tierStep; // ~13 fixed vertical levels
    for (int tIdx = 1; tIdx <= numTiers; ++tIdx)
    {
        const int y = gy - tIdx * tierStep;
        int x = 90 + ((tIdx * 73 + level * 41) % 120);
        while (x < worldWidth - 460)
        {
            const int w = 180 + static_cast<int>(rng.bounded(110)); // 180..289px wide
            const bool isCracked = (tIdx >= 2 && rng.bounded(100) < 15);
            cachedTerrain.append(TerrainFeature{x, y, w, 14, isCracked ? CRACKED_PLATFORM : PLATFORM});

            // Occasional Spring on platform
            if (!isCracked && rng.bounded(100) < 12)
                cachedTerrain.append(TerrainFeature{x + 28, y - 12, 32, 12, SPRING});

            // Platform spikes on wider platforms in Level 2+
            if (level >= 2 && w >= 220 && rng.bounded(100) < std::min(35, 10 + level * 3))
            {
                const int spX = x + w / 2 - 20;
                cachedTerrain.append(TerrainFeature{spX, y - 16, 40, 16, SPIKES});
            }

            // Ladders (frequent, snapping to nearest platform below or ground)
            if (rng.bounded(100) < 38)
            {
                const int lx = x + 24 + static_cast<int>(rng.bounded(std::max(10, w - 68)));
                int targetBottomY = groundSurfaceY(lx + 12);
                for (const TerrainFeature &other : cachedTerrain)
                {
                    if (other.type == PLATFORM && other.y > y + 40 &&
                        (lx + 12) >= other.x && (lx + 12) <= other.x + other.width)
                    {
                        targetBottomY = std::min(targetBottomY, other.y);
                    }
                }
                cachedTerrain.append(TerrainFeature{lx, y, 24, std::max(40, targetBottomY - y), LADDER});
            }
            // Snakes (much rarer than ladders: ~8% chance, takes you down 1-3 tiers & -1 heart)
            else if (tIdx >= 2 && rng.bounded(100) < 8)
            {
                const int sx = x + w - 44;
                int targetBottomY = groundSurfaceY(sx + 12);
                for (const TerrainFeature &other : cachedTerrain)
                {
                    if (other.type == PLATFORM && other.y > y + 80 &&
                        (sx + 12) >= other.x && (sx + 12) <= other.x + other.width)
                    {
                        targetBottomY = std::min(targetBottomY, other.y);
                    }
                }
                cachedTerrain.append(TerrainFeature{sx, y, 24, std::max(80, targetBottomY - y), SNAKE});
            }

            // Airy horizontal spacing (200..310px) so platforms add flavor without cramming
            x += w + 200 + static_cast<int>(rng.bounded(110));
        }
    }

    // Guaranteed stepping platforms near the Shelter Deck so upper paths always reach the exit
    cachedTerrain.append(TerrainFeature{worldWidth - 680, 360, 220, 14, PLATFORM});
    cachedTerrain.append(TerrainFeature{worldWidth - 490, 290, 140, 14, PLATFORM});

    // Temporary Shelters (ground + platforms) & Illusion Shelters (ground + platforms)
    for (int i = 0; i < 2; ++i)
    {
        const int sx = 1400 + i * 2200 + static_cast<int>(rng.bounded(300));
        const int sy = groundSurfaceY(sx + 25) - 54;
        cachedTerrain.append(TerrainFeature{sx, sy, 50, 54, TEMP_SHELTER});
    }
    for (int i = 0; i < 2; ++i)
    {
        const int ix = 2100 + i * 2100 + static_cast<int>(rng.bounded(300));
        const int iy = groundSurfaceY(ix + 25) - 54;
        cachedTerrain.append(TerrainFeature{ix, iy, 50, 54, ILLUSION_SHELTER});
    }
    // Also place 3 real shelters and 2 illusion shelters on elevated platforms
    int platShelters = 0;
    for (int i = 0; i < cachedTerrain.size(); i += 3)
    {
        const TerrainFeature &pf = cachedTerrain[i];
        if (pf.type == PLATFORM && pf.width >= 190 && pf.x > 600 && pf.x < worldWidth - 700)
        {
            if (platShelters % 2 == 0)
                cachedTerrain.append(TerrainFeature{pf.x + pf.width / 2 - 25, pf.y - 54, 50, 54, TEMP_SHELTER});
            else
                cachedTerrain.append(TerrainFeature{pf.x + pf.width / 2 - 25, pf.y - 54, 50, 54, ILLUSION_SHELTER});
            platShelters++;
            if (platShelters >= 5) break;
        }
    }

    // Ground-level hazards scaling with level (NEVER buried under rolling hills!)
    const int numPools = std::min(6, 1 + level / 2);
    for (int i = 0; i < numPools; ++i)
    {
        const int px = 700 + i * ((worldWidth - 1200) / std::max(1, numPools)) + static_cast<int>(rng.bounded(160));
        const int pw = 160 + static_cast<int>(rng.bounded(110));
        cachedTerrain.append(TerrainFeature{px, waterSurfaceY(), pw, worldHeight - waterSurfaceY(), WATER});
    }

    if (level >= 2)
    {
        const int numSpikes = std::min(6, 1 + level / 2);
        for (int i = 0; i < numSpikes; ++i)
        {
            const int sx = 520 + i * 900 + static_cast<int>(rng.bounded(180));
            const int sy = groundSurfaceY(sx + 22) - 16; // Exact surface height!
            cachedTerrain.append(TerrainFeature{sx, sy, 45, 16, SPIKES});
        }
    }

    if (level >= 3)
    {
        const int numPits = std::min(3, (level - 1) / 2);
        for (int i = 0; i < numPits; ++i)
        {
            const int pitX = 1100 + i * 1600 + static_cast<int>(rng.bounded(180));
            cachedTerrain.append(TerrainFeature{pitX, gy, 65, worldHeight - gy, PIT});
        }
    }
}

QVector<MainWindow::TerrainFeature> MainWindow::terrainLayout() const
{
    return cachedTerrain;
}

bool MainWindow::isWaterAt(double x) const
{
    for (const TerrainFeature &t : terrainLayout())
        if (t.type == WATER && x >= t.x && x <= t.x + t.width) return true;
    return false;
}

bool MainWindow::isPitAt(double x) const
{
    for (const TerrainFeature &t : terrainLayout())
        if (t.type == PIT && x >= t.x && x <= t.x + t.width) return true;
    return false;
}

bool MainWindow::isLadderAt(double x, double y) const
{
    for (const TerrainFeature &t : terrainLayout())
        if (t.type == LADDER && x >= t.x - 9 && x <= t.x + t.width + 9 &&
            y >= t.y - 6 && y <= t.y + t.height + 6) return true;
    return false;
}

void MainWindow::drawExitShelter()
{
    const QRect exitRect = shelterExitRect();
    const int cx = exitRect.center().x();
    const int cy = exitRect.center().y();
    LevelTheme th = getLevelTheme(currentLevel);

    QVector<QPoint> bunker = {
        QPoint(exitRect.left() - 8, exitRect.bottom()),
        QPoint(exitRect.left() - 8, exitRect.top() - 10),
        QPoint(exitRect.right() + 8, exitRect.top() - 10),
        QPoint(exitRect.right() + 8, exitRect.bottom())
    };
    fillPolygon(bunker, QColor(48, 55, 52));

    for (int y = exitRect.top() - 10; y <= exitRect.bottom(); y += 8)
    {
        drawLine(exitRect.left() - 8, y, exitRect.left() - 4, y,
                 (y % 16 < 8) ? QColor(245, 205, 30) : QColor(25, 25, 25));
        drawLine(exitRect.right() + 4, y, exitRect.right() + 8, y,
                 (y % 16 < 8) ? QColor(245, 205, 30) : QColor(25, 25, 25));
    }

    fillCircle(cx, cy, 32, QColor(62, 68, 66));
    drawCircle(cx, cy, 32, QColor(245, 210, 40));
    drawCircle(cx, cy, 26, QColor(30, 35, 33));

    for (int a = 0; a < 8; ++a)
    {
        double angle = a * M_PI / 4.0;
        int bx = qRound(cx + 29 * std::cos(angle));
        int by = qRound(cy + 29 * std::sin(angle));
        fillCircle(bx, by, 3, QColor(245, 210, 40));
    }

    fillCircle(cx, cy, 7, QColor(245, 210, 40));
    drawCircle(cx, cy, 7, QColor(30, 35, 33));
    fillCircle(cx, cy, 2, QColor(30, 35, 33));

    const bool beaconBlink = (survivalFrames / 15) % 2 == 0;
    fillCircle(cx, exitRect.top() - 18, 6, beaconBlink ? QColor(255, 220, 40) : QColor(255, 110, 20));
    drawCircle(cx, exitRect.top() - 18, 10, QColor(255, 200, 40, 130));
    drawThickLine(cx - 6, exitRect.top() - 10, cx + 6, exitRect.top() - 10, 3, QColor(80, 85, 90));

    drawText(cx - 24, exitRect.top() - 32, "SHELTER", 1, th.rainColor);
    drawText(cx - 18, exitRect.bottom() + 4, "==> IN", 1, QColor(245, 245, 150));
}

void MainWindow::drawTerrain()
{
    LevelTheme th = getLevelTheme(currentLevel);
    const QVector<TerrainFeature> features = terrainLayout();

    const int viewStart = std::max(0, cameraOffsetX);
    const int viewEnd = std::min(worldWidth, cameraOffsetX + canvasWidth);

    for (int wx = viewStart; wx < viewEnd; ++wx)
    {
        bool gap = false;
        for (const TerrainFeature &f : features)
        {
            if ((f.type == WATER || f.type == PIT) && wx >= f.x && wx < f.x + f.width)
            { gap = true; break; }
        }
        if (gap) continue;

        const int sy = groundSurfaceY(wx);
        const int screenY = sy - cameraOffsetY;
        if (screenY >= canvasHeight) continue;

        const int startY = std::max(0, screenY);
        const int endY = std::min(canvasHeight - 1, startY + 6);
        for (int y = startY; y <= endY; ++y)
            turnOnPixel(wx, y + cameraOffsetY, th.terrainSurface);

        for (int y = endY + 1; y < canvasHeight; ++y)
            turnOnPixel(wx, y + cameraOffsetY, th.terrainEarth);

        if (screenY >= 0 && screenY < canvasHeight)
            turnOnPixel(wx, sy, th.terrainHighlight);
    }

    for (int idx = 0; idx < features.size(); ++idx)
    {
        const TerrainFeature &f = features[idx];
        if (f.type == PLATFORM || f.type == CRACKED_PLATFORM)
        {
            const int mx = f.x + f.width / 2;
            const bool isBroken = (f.type == CRACKED_PLATFORM && brokenPlatformIndices.contains(idx));
            if (isBroken)
            {
                // Draw only left & right intact halves, leaving the cracked middle gap open!
                for (int y = f.y; y < f.y + f.height; ++y)
                {
                    const QColor c = (y < f.y + 4) ? th.terrainSurface : th.terrainEarth;
                    drawLine(f.x, y, mx - 28, y, c);
                    drawLine(mx + 28, y, f.x + f.width, y, c);
                }
                drawLine(f.x, f.y, mx - 28, f.y, th.terrainHighlight);
                drawLine(mx + 28, f.y, f.x + f.width, f.y, th.terrainHighlight);
            }
            else
            {
                for (int y = f.y; y < f.y + f.height; ++y)
                    drawLine(f.x, y, f.x + f.width, y, (y < f.y + 4) ? th.terrainSurface : th.terrainEarth);

                drawLine(f.x, f.y, f.x + f.width, f.y, th.terrainHighlight);
                drawLine(f.x, f.y + f.height, f.x + f.width, f.y + f.height, QColor(30, 35, 30));

                if (f.type == CRACKED_PLATFORM)
                {
                    // Visible jagged cracks on breakable middle section
                    drawLine(mx - 18, f.y, mx - 8, f.y + 7, QColor(255, 95, 75));
                    drawLine(mx - 8, f.y + 7, mx + 2, f.y + 3, QColor(255, 95, 75));
                    drawLine(mx + 2, f.y + 3, mx + 14, f.y + f.height, QColor(255, 95, 75));
                }
                else
                {
                    QVector<QPoint> wedge = {
                        QPoint(f.x - 12, f.y + f.height),
                        QPoint(f.x, f.y),
                        QPoint(f.x, f.y + f.height)
                    };
                    fillPolygon(wedge, th.terrainSurface);
                }
            }
        }
        else if (f.type == SPRING)
        {
            // Coiled metallic spring pad
            drawThickLine(f.x, f.y + f.height, f.x + f.width, f.y + f.height, 2, QColor(120, 130, 140));
            drawThickLine(f.x + 2, f.y + 2, f.x + f.width - 2, f.y + 2, 3, QColor(255, 225, 50));
            drawLine(f.x + 6, f.y + 4, f.x + f.width - 6, f.y + f.height - 2, QColor(200, 210, 220));
            drawLine(f.x + f.width - 6, f.y + 4, f.x + 6, f.y + f.height - 2, QColor(200, 210, 220));
        }
        else if (f.type == LADDER)
        {
            drawThickLine(f.x + 3, f.y, f.x + 3, f.y + f.height, 2, QColor(185, 145, 75));
            drawThickLine(f.x + f.width - 3, f.y, f.x + f.width - 3, f.y + f.height, 2, QColor(185, 145, 75));
            for (int ry = f.y + 7; ry < f.y + f.height; ry += 12)
                drawLine(f.x + 3, ry, f.x + f.width - 3, ry, QColor(240, 195, 110));
        }
        else if (f.type == TEMP_SHELTER || (f.type == ILLUSION_SHELTER && !consumedShelterIndices.contains(idx)))
        {
            const bool isIllusion = (f.type == ILLUSION_SHELTER);
            const QColor frameCol = isIllusion ? QColor(185, 70, 210) : QColor(70, 220, 175);
            for (int y = f.y; y < f.y + f.height; ++y)
                drawLine(f.x, y, f.x + f.width, y, QColor(32, 42, 38));
            drawThickLine(f.x, f.y, f.x + f.width, f.y, 2, frameCol);
            drawThickLine(f.x, f.y, f.x, f.y + f.height, 2, frameCol);
            drawThickLine(f.x + f.width, f.y, f.x + f.width, f.y + f.height, 2, frameCol);
            fillCircle(f.x + f.width / 2, f.y + f.height / 2, 10, frameCol);
            drawText(f.x + 6, f.y - 12, "SHELTER", 1, frameCol);
        }
        else if (f.type == SNAKE)
        {
            const int cx = f.x + f.width / 2;
            if (revealedSnakeIndices.contains(idx))
            {
                // Full snake body revealed when triggered!
                int prevX = cx;
                int prevY = f.y + 8;
                for (int sy = f.y + 14; sy <= f.y + f.height - 6; sy += 8)
                {
                    const int waveX = cx + qRound(std::sin((sy - f.y) * 0.14) * 9.0);
                    drawThickLine(prevX, prevY, waveX, sy, 4, (sy % 16 < 8) ? QColor(80, 210, 65) : QColor(220, 195, 45));
                    prevX = waveX;
                    prevY = sy;
                }
            }
            // Snake head always visible
            fillCircle(cx, f.y + 8, 7, QColor(90, 230, 75));
            fillCircle(cx - 2, f.y + 6, 2, QColor(255, 50, 50));
            fillCircle(cx + 2, f.y + 6, 2, QColor(255, 50, 50));
            drawLine(cx, f.y + 1, cx - 3, f.y - 3, QColor(255, 60, 60));
            drawLine(cx, f.y + 1, cx + 3, f.y - 3, QColor(255, 60, 60));
        }
        else if (f.type == SPIKES)
        {
            const int count = std::max(2, f.width / 16);
            for (int i = 0; i < count; ++i)
            {
                int x1 = f.x + i * f.width / count;
                int x2 = f.x + (i + 1) * f.width / count;
                int tipX = (x1 + x2) / 2;
                int baseY = f.y + f.height;
                int tipY = f.y;

                QVector<QPoint> spike = {
                    QPoint(x1, baseY),
                    QPoint(tipX, tipY),
                    QPoint(x2, baseY)
                };
                fillPolygon(spike, QColor(220, 65, 45));
                drawLine(x1, baseY, tipX, tipY, QColor(255, 175, 150));
                drawLine(tipX, tipY, x2, baseY, QColor(255, 175, 150));
            }
        }
        else if (f.type == WATER)
        {
            for (int y = f.y; y < f.y + f.height; ++y)
            {
                const QColor sludge = (y % 6 < 3) ? th.fluidColor : th.terrainEarth;
                drawLine(f.x, y, f.x + f.width, y, sludge);
            }
            drawLine(f.x, f.y, f.x + f.width, f.y, th.fluidSurface);

            for (int bx = f.x + 15; bx < f.x + f.width - 15; bx += 35)
            {
                int bubbleY = f.y + 12 + ((bx * 7 + survivalFrames * 2) % 24);
                drawCircle(bx, bubbleY, 3, th.fluidSurface);
            }
        }
        else if (f.type == PIT)
        {
            for (int y = f.y; y < f.y + f.height; y += 14)
                drawLine(f.x + 4, y, f.x + f.width - 4, y, QColor(20, 28, 22));
            drawLine(f.x, f.y, f.x, f.y + f.height, QColor(160, 75, 60));
            drawLine(f.x + f.width, f.y, f.x + f.width, f.y + f.height, QColor(160, 75, 60));
        }
    }

    drawText(560, 810, "--> SHELTER UP", 1, QColor(245, 230, 110));
    drawText(1750, 380, "^ SKYWAY ROUTE", 1, QColor(245, 230, 110));
    drawText(3120, 950, "^ EXPRESS LADDER TO SHELTER", 1, QColor(255, 220, 50));
}

// ============================================================
// PLAYER & UMBRELLA RENDERING
// ============================================================

void MainWindow::drawPlayer()
{
    int x = qRound(player.x);
    int y = qRound(player.y);

    if (player.invulnerableFrames > 0 && ((player.invulnerableFrames / 5) % 2 == 0))
        return;

    const int cx = x + player.width / 2;
    const int dir = player.facingRight ? 1 : -1;

    const auto chars = characterProfiles();
    const CharacterProfile &ch = chars[std::clamp(selectedCharacterIndex, 0, static_cast<int>(chars.size()) - 1)];

    fillEllipse(cx, y + 28, 17, 18, ch.suitColor);
    drawEllipse(cx, y + 28, 17, 18, ch.trimColor);

    fillCircle(cx, y + 8, 12, ch.suitColor.darker(120));
    drawCircle(cx, y + 8, 12, ch.trimColor);

    fillCircle(cx + dir * 6, y + 13, 4, QColor(80, 85, 82));
    drawCircle(cx + dir * 6, y + 13, 4, QColor(160, 170, 165));

    fillCircle(cx + dir * 3, y + 7, 3, QColor(90, 255, 150));
    turnOnPixel(cx + dir * 3, y + 7, QColor(255, 255, 255));

    const bool walking = player.grounded && std::abs(player.velocityX) > 0.35;
    const int stride = walking ? qRound(std::sin(survivalFrames * 0.42) * 4.0) : 0;

    drawThickLine(cx - 6, y + 43, cx - 7 + stride, y + 50, 4, QColor(32, 40, 36));
    drawThickLine(cx + 6, y + 43, cx + 7 - stride, y + 50, 4, QColor(32, 40, 36));

    drawThickLine(cx - 10, y + 26, cx - 14 - stride / 2, y + 34, 4, QColor(48, 85, 68));
    drawThickLine(cx + 10, y + 26, cx + 14 + stride / 2, y + 34, 4, QColor(48, 85, 68));

    if (player.umbrellaTier > 0)
        drawPlayerUmbrella(cx, y - 5, player.umbrellaTier);

    if (player.shieldFrames > 0)
        drawEllipse(cx, y + 24, 28, 30, QColor(90, 245, 215));

    if (player.speedBoostFrames > 0)
    {
        drawLightning(x - 6, y + 20, 10, QColor(255, 235, 50));
        drawLightning(x + player.width + 6, y + 20, 10, QColor(255, 235, 50));
    }
}

void MainWindow::drawPlayerUmbrella(int cx, int topY, int tier)
{
    int r = 26;
    QColor c = QColor(120, 170, 210);

    if (tier == 2)
    {
        r = 38;
        c = QColor(245, 205, 35);
    }
    else if (tier == 3)
    {
        r = 52;
        c = QColor(60, 240, 195);
    }

    for (int x = -r; x <= r; ++x)
    {
        double ratio = static_cast<double>(x) / r;
        int h = qRound(std::sqrt(std::max(0.0, 1.0 - ratio * ratio)) * r * 0.48);
        drawLine(cx + x, topY, cx + x, topY - h, c);
    }

    if (tier == 2)
    {
        drawLine(cx - r / 2, topY - 3, cx - r / 4, topY - 10, QColor(30, 30, 30));
        drawLine(cx + r / 4, topY - 10, cx + r / 2, topY - 3, QColor(30, 30, 30));
    }
    else if (tier == 3)
    {
        drawCircle(cx, topY - 4, r + 4, QColor(140, 255, 230));
    }

    drawLine(cx - r, topY, cx, topY - r / 2, QColor(240, 255, 245));
    drawLine(cx, topY - r / 2, cx + r, topY, QColor(240, 255, 245));
    drawThickLine(cx, topY, cx, topY + 18, 2, QColor(220, 230, 235));
}

// ============================================================
// UI & HUD OVERLAYS
// ============================================================

void MainWindow::drawLevelBanner()
{
    const int bannerY = canvasHeight / 2 - 50;
    LevelTheme th = getLevelTheme(currentLevel);

    for (int y = bannerY - 10; y <= bannerY + 60; ++y)
        drawLine(80, y, canvasWidth - 80, y, QColor(15, 25, 20));

    for (int x = 80; x <= canvasWidth - 80; ++x)
    {
        turnOnPixel(x, bannerY - 10, th.rainColor);
        turnOnPixel(x, bannerY + 60, th.rainColor);
    }

    const QString clearText = "SECTOR SECURED!";
    drawText((canvasWidth - textWidth(clearText, 4)) / 2, bannerY, clearText, 4, QColor(255, 225, 60));

    const QString nextText = th.name + " - " + th.subtitle;
    drawText((canvasWidth - textWidth(nextText, 2)) / 2, bannerY + 36, nextText, 2, th.rainColor);
}

void MainWindow::drawHUD()
{
    LevelTheme th = getLevelTheme(currentLevel);

    for (int y = 0; y < 48; ++y)
        drawLine(0, y, canvasWidth - 1, y, QColor(12, 18, 15));

    drawLine(0, 48, canvasWidth - 1, 48, th.terrainHighlight);

    drawText(15, 10, "SCORE", 2, QColor(160, 215, 175));
    drawText(15, 27, QString::number(score), 2, QColor(255, 245, 140));

    drawText(150, 10, "HEALTH", 2, QColor(160, 215, 175));
    for (int i = 0; i < player.maxHealth; ++i)
    {
        const bool activeHeart = (i < player.health);
        drawHeart(162 + i * 20, 34, 7,
                  activeHeart ? QColor(255, 60, 75) : QColor(65, 30, 35),
                  activeHeart);
    }

    drawText(330, 10, th.name, 1, th.rainColor);
    const int lvlSec = levelFrames / FPS;
    const int totSec = totalRunFrames / FPS;
    const QString timeStr = QString("LVL %1:%2  TOT %3:%4")
                                .arg(lvlSec / 60, 2, 10, QChar('0')).arg(lvlSec % 60, 2, 10, QChar('0'))
                                .arg(totSec / 60, 2, 10, QChar('0')).arg(totSec % 60, 2, 10, QChar('0'));
    drawText(330, 27, timeStr, 1, QColor(180, 225, 200));

    if (newHighScoreBannerFrames > 0 && (newHighScoreBannerFrames / 10) % 2 == 0)
    {
        const QString hiMsg = "NEW HIGH SCORE!";
        drawText((canvasWidth - textWidth(hiMsg, 3)) / 2, 62, hiMsg, 3, QColor(255, 235, 60));
    }

    // TOP-RIGHT COUNTDOWNS: Lightning & Toxic Pool
    const int rightX = std::max(540, canvasWidth - 235);
    if (currentLevel == 1)
    {
        drawText(rightX, 10, "THUNDER: DORMANT", 1, QColor(120, 160, 140));
    }
    else if (lightningWarningFrames > 0)
    {
        const double sec = lightningWarningFrames / static_cast<double>(FPS);
        drawText(rightX, 10, QString("STRIKE IN: %1S").arg(sec, 0, 'f', 1), 2, QColor(255, 70, 70));
    }
    else
    {
        const double sec = std::max(0, lightningCountdown) / static_cast<double>(FPS);
        drawText(rightX, 10, QString("THUNDER: %1S").arg(sec, 0, 'f', 1), 1, QColor(255, 225, 90));
    }

    const double toxicSec = std::max(0, player.toxicPoolFrames) / static_cast<double>(FPS);
    const QColor toxicColor = player.swimming ? QColor(255, 90, 90) : QColor(110, 255, 150);
    drawText(rightX, 29, QString("TOXIC POOL: %1S").arg(toxicSec, 0, 'f', 1), 1, toxicColor);

    QString active = "NONE";
    QColor activeColor(140, 160, 150);
    int remaining = 0;

    if (robot.active)
    {
        active = "ROBOT DRONE";
        activeColor = QColor(0, 220, 255);
        remaining = robot.activeFrames;
    }
    else if (player.umbrellaTier == 3)
    {
        active = "RAD DOME [L]"; activeColor = QColor(80, 245, 210); remaining = player.umbrellaFrames;
    }
    else if (player.umbrellaTier == 2)
    {
        active = "HAZMAT CANOPY [M]"; activeColor = QColor(245, 210, 40); remaining = player.umbrellaFrames;
    }
    else if (player.umbrellaTier == 1)
    {
        active = "LEAD PARASOL [S]"; activeColor = QColor(130, 185, 230); remaining = player.umbrellaFrames;
    }
    else if (player.speedBoostFrames > 0)
    {
        active = "ADRENALINE"; activeColor = QColor(255, 225, 50); remaining = player.speedBoostFrames;
    }
    else if (player.shieldFrames > 0)
    {
        active = "RAD SHIELD"; activeColor = QColor(90, 235, 215); remaining = player.shieldFrames;
    }
    else if (player.jumpBoostFrames > 0)
    {
        active = "EXO JUMP"; activeColor = QColor(110, 255, 130); remaining = player.jumpBoostFrames;
    }
    else if (player.magnetFrames > 0)
    {
        active = "SCAVENGER MAGNET"; activeColor = QColor(255, 110, 190); remaining = player.magnetFrames;
    }
    else if (player.slowRainFrames > 0)
    {
        active = "DECONTAMINANT"; activeColor = QColor(120, 215, 255); remaining = player.slowRainFrames;
    }
    else if (player.doubleScoreFrames > 0)
    {
        active = "2X SCAVENGE"; activeColor = QColor(255, 235, 90); remaining = player.doubleScoreFrames;
    }

    drawText(470, 10, "ACTIVE GEAR", 2, QColor(160, 215, 175));
    drawText(470, 27, active, 2, activeColor);

    if (remaining > 0)
    {
        int seconds = (remaining + FPS - 1) / FPS;
        drawText(730, 27, QString::number(seconds) + "S", 2, activeColor);
    }

    if (flashFrames > 0)
        drawText(canvasWidth - 150, canvasHeight - 28, "RADIATION!", 2, QColor(255, 80, 80));
}

void MainWindow::drawStartScreen()
{
    // 1. Atmospheric Sky Gradient
    for (int y = 0; y < canvasHeight; ++y)
    {
        const double t = static_cast<double>(y) / std::max(1, canvasHeight - 1);
        const int r = qRound(8 + t * 14);
        const int g = qRound(18 + t * 28);
        const int b = qRound(12 + t * 18);
        drawLine(0, y, canvasWidth - 1, y, QColor(r, g, b));
    }

    // 2. Wasteland Silhouette along bottom
    for (int x = 0; x < canvasWidth; x += 60)
    {
        const int bh = 55 + ((x * 37 + 19) % 90);
        for (int y = canvasHeight - bh; y < canvasHeight; ++y)
            drawLine(x, y, std::min(canvasWidth - 1, x + 56), y, QColor(10, 18, 14));
    }

    // 3. Naturally Scattered Raindrops (no diagonal line!)
    for (int i = 0; i < 65; ++i)
    {
        const int x = ((i * 397 + 71) ^ (i * 113)) % std::max(1, canvasWidth);
        const int y = ((i * 613 + 43) ^ (i * 251)) % std::max(1, canvasHeight);
        drawRaindropTeardrop(std::abs(x), std::abs(y), 2, 13, QColor(45, 175, 70), QColor(185, 255, 145));
    }

    // Proportional Vertical Centering
    const int totalUIH = 580;
    const int topY = std::max(18, (canvasHeight - totalUIH) / 2);
    const int cx = canvasWidth / 2;

    const int titleScale = (canvasWidth >= 1300) ? 6 : 5;
    const QString title = "NUCLEAR RAINDROP EVASION";
    const int titleW = textWidth(title, titleScale, 2);
    const int titleX = cx - titleW / 2;
    // Crisp drop-shadow + bold neon title
    drawText(titleX + 3, topY + 3, title, titleScale, QColor(12, 35, 16), 2);
    drawText(titleX, topY, title, titleScale, QColor(115, 255, 85), 2);
    drawThickLine(titleX, topY + titleScale * 7 + 4, titleX + titleW, topY + titleScale * 7 + 4, 2, QColor(75, 200, 65));

    const QString story1 = "WHEN THE SKY IGNITED, HE FELL INTO THE ABYSS OF A TOXIC WASTELAND.";
    const QString story2 = "SURROUNDED BY MUTANT FOES AND FEW ALLIES, ONLY ONE HOPE REMAINS:";
    const QString story3 = "CLIMB THROUGH 13 FALLOUT SECTORS TO REUNITE WITH HIS FAMILY.";
    drawText(cx - textWidth(story1, 2) / 2, topY + 52, story1, 2, QColor(195, 230, 205), 1);
    drawText(cx - textWidth(story2, 2) / 2, topY + 74, story2, 2, QColor(195, 230, 205), 1);
    drawText(cx - textWidth(story3, 2) / 2, topY + 96, story3, 2, QColor(255, 225, 100), 1);

    const QString hiText = QString("HIGH SCORE: %1").arg(highScore);
    drawText(cx - textWidth(hiText, 2) / 2, topY + 122, hiText, 2, QColor(255, 235, 90), 2);

    // Character Selection Card
    const QVector<CharacterProfile> chars = characterProfiles();
    const int idx = std::clamp(selectedCharacterIndex, 0, static_cast<int>(chars.size()) - 1);
    const CharacterProfile &ch = chars[idx];
    const bool unlocked = (currentMode == MODE_PEACEFUL) || (highScore >= ch.unlockScore);

    const int boxW = std::min(860, canvasWidth - 80);
    const int boxX = cx - boxW / 2;
    const int boxY = topY + 150;
    const int boxH = 225;

    for (int y = boxY; y < boxY + boxH; ++y)
        drawLine(boxX, y, boxX + boxW, y, QColor(16, 28, 22));
    const QColor borderCol = unlocked ? ch.trimColor : QColor(200, 65, 65);
    drawThickLine(boxX, boxY, boxX + boxW, boxY, 2, borderCol);
    drawThickLine(boxX, boxY + boxH, boxX + boxW, boxY + boxH, 2, borderCol);
    drawThickLine(boxX, boxY, boxX, boxY + boxH, 2, borderCol);
    drawThickLine(boxX + boxW, boxY, boxX + boxW, boxY + boxH, 2, borderCol);

    // Bright Left/Right Character Buttons
    menuCharPrevRect = QRect(boxX + 14, boxY + 86, 42, 52);
    menuCharNextRect = QRect(boxX + boxW - 56, boxY + 86, 42, 52);
    for (int y = menuCharPrevRect.top(); y <= menuCharPrevRect.bottom(); ++y)
    {
        drawLine(menuCharPrevRect.left(), y, menuCharPrevRect.right(), y, QColor(38, 68, 52));
        drawLine(menuCharNextRect.left(), y, menuCharNextRect.right(), y, QColor(38, 68, 52));
    }
    drawText(menuCharPrevRect.left() + 13, menuCharPrevRect.top() + 14, "<", 3, QColor(255, 240, 120));
    drawText(menuCharNextRect.left() + 13, menuCharNextRect.top() + 14, ">", 3, QColor(255, 240, 120));

    // Character Skin Preview
    const int px = boxX + 125;
    const int py = boxY + 125;
    fillEllipse(px, py + 18, 28, 32, ch.suitColor);
    fillCircle(px, py - 18, 19, ch.suitColor.darker(120));
    fillCircle(px + 6, py - 19, 5, ch.visorColor);
    drawPlayerUmbrella(px, py - 40, 2);

    // Character Dropdown Header
    const int infoX = boxX + 200;
    const QString charHeader = QString("[%1/7] %2  v").arg(idx + 1).arg(ch.name);
    menuCharDropRect = QRect(infoX, boxY + 14, boxW - 270, 34);
    for (int y = menuCharDropRect.top(); y <= menuCharDropRect.bottom(); ++y)
        drawLine(menuCharDropRect.left(), y, menuCharDropRect.right(), y, QColor(28, 48, 38));
    drawText(infoX + 12, boxY + 21, charHeader, 3, unlocked ? ch.trimColor : QColor(255, 95, 95), 2);
    drawText(infoX, boxY + 56, "CLASS: " + ch.role, 2, QColor(200, 235, 215), 1);

    // Clean Scale-2 Stat Bars
    auto drawStatBar = [&](int sy, const QString &label, double val, double maxVal, const QColor &col) {
        drawText(infoX, sy, label, 2, QColor(190, 220, 200));
        const int barX = infoX + 185;
        const int barW = std::max(140, boxW - 460);
        for (int y = sy + 1; y < sy + 13; ++y)
            drawLine(barX, y, barX + barW, y, QColor(30, 44, 36));
        const int fillW = std::clamp(qRound((val / maxVal) * barW), 4, barW);
        for (int y = sy + 2; y < sy + 12; ++y)
            drawLine(barX + 1, y, barX + fillW - 1, y, col);
    };
    drawStatBar(boxY + 84,  QString("HEARTS %1").arg(ch.initialHealth), ch.initialHealth, 8.0, QColor(255, 70, 90));
    drawStatBar(boxY + 108, QString("SPEED %1").arg(ch.speed, 0, 'f', 1), ch.speed, 7.5, QColor(255, 225, 70));
    drawStatBar(boxY + 132, QString("SHIELD %1S").arg(ch.initialShieldSec), ch.initialShieldSec, 15.0, QColor(80, 240, 220));
    drawStatBar(boxY + 156, QString("TOXIC %1S").arg(ch.toxicPoolSec, 0, 'f', 1), ch.toxicPoolSec, 10.0, QColor(110, 255, 130));

    if (unlocked)
        drawText(infoX, boxY + 190, (currentMode == MODE_PEACEFUL) ? "UNLOCKED (PEACEFUL MODE)" : "STATUS: UNLOCKED & READY", 2, QColor(100, 255, 130), 1);
    else
        drawText(infoX, boxY + 190, QString("LOCKED - REACH %1 PTS").arg(ch.unlockScore), 2, QColor(255, 95, 95), 1);

    // Side-by-Side Difficulty & Mode Row
    const int ctrlY = boxY + boxH + 14;
    const int halfW = (boxW - 16) / 2;
    menuDiffPrevRect = QRect(boxX, ctrlY, 38, 38);
    menuDiffDropRect = QRect(boxX + 42, ctrlY, halfW - 84, 38);
    menuDiffNextRect = QRect(boxX + halfW - 38, ctrlY, 38, 38);
    for (int y = ctrlY; y <= ctrlY + 38; ++y)
    {
        drawLine(menuDiffPrevRect.left(), y, menuDiffPrevRect.right(), y, QColor(58, 48, 25));
        drawLine(menuDiffDropRect.left(), y, menuDiffDropRect.right(), y, QColor(36, 30, 18));
        drawLine(menuDiffNextRect.left(), y, menuDiffNextRect.right(), y, QColor(58, 48, 25));
    }
    drawText(menuDiffPrevRect.left() + 12, ctrlY + 10, "<", 2, QColor(255, 215, 80));
    drawText(menuDiffNextRect.left() + 12, ctrlY + 10, ">", 2, QColor(255, 215, 80));
    const QString diffStr = QString("DIFF: %1 v").arg(difficultyName(currentDifficulty));
    drawText(menuDiffDropRect.left() + (menuDiffDropRect.width() - textWidth(diffStr, 2)) / 2, ctrlY + 11, diffStr, 2, QColor(255, 215, 80), 1);

    menuModeRect = QRect(boxX + halfW + 16, ctrlY, halfW, 38);
    for (int y = menuModeRect.top(); y <= menuModeRect.bottom(); ++y)
        drawLine(menuModeRect.left(), y, menuModeRect.right(), y, QColor(22, 46, 58));
    const QString modeStr = QString("MODE: %1 v").arg(modeName(currentMode));
    drawText(menuModeRect.left() + (menuModeRect.width() - textWidth(modeStr, 2)) / 2, ctrlY + 11, modeStr, 2, QColor(110, 235, 255), 1);

    // Big Glowing DEPLOY Button
    menuDeployRect = QRect(cx - 230, ctrlY + 50, 460, 48);
    const QColor deployBg = unlocked ? QColor(35, 125, 58) : QColor(95, 35, 35);
    for (int y = menuDeployRect.top(); y <= menuDeployRect.bottom(); ++y)
        drawLine(menuDeployRect.left(), y, menuDeployRect.right(), y, deployBg);
    drawThickLine(menuDeployRect.left(), menuDeployRect.top(), menuDeployRect.right(), menuDeployRect.top(), 2, QColor(140, 255, 160));
    drawThickLine(menuDeployRect.left(), menuDeployRect.bottom(), menuDeployRect.right(), menuDeployRect.bottom(), 2, QColor(140, 255, 160));
    const QString deployMsg = unlocked ? "DEPLOY TO SECTOR 1" : "CHARACTER LOCKED";
    drawText(cx - textWidth(deployMsg, 3) / 2, menuDeployRect.top() + 13,
             deployMsg, 3, unlocked ? QColor(255, 255, 160) : QColor(255, 120, 120), 2);

    // 4 Save Slots Bar
    const int slotW = (boxW - 30) / 4;
    const int slotY = ctrlY + 110;
    for (int i = 0; i < 4; ++i)
    {
        menuSlotRects[i] = QRect(boxX + i * (slotW + 10), slotY, slotW, 56);
        const QColor bg = (i == activeSaveSlot) ? QColor(28, 56, 42) : QColor(18, 30, 24);
        for (int y = menuSlotRects[i].top(); y <= menuSlotRects[i].bottom(); ++y)
            drawLine(menuSlotRects[i].left(), y, menuSlotRects[i].right(), y, bg);
        drawLine(menuSlotRects[i].left(), menuSlotRects[i].top(), menuSlotRects[i].right(), menuSlotRects[i].top(), QColor(90, 185, 120));
        drawText(menuSlotRects[i].left() + 10, menuSlotRects[i].top() + 8, QString("SLOT %1").arg(i + 1), 2, QColor(255, 225, 90));
        const QString info = saveSlots[i].occupied
                                 ? QString("SEC %1 | %2").arg(saveSlots[i].checkpointLevel).arg(saveSlots[i].score)
                                 : "EMPTY (NEW)";
        drawText(menuSlotRects[i].left() + 10, menuSlotRects[i].top() + 30, info, 2, QColor(180, 230, 200));
    }

    // FORGET ALL CHARACTERS Button (top-left of Main Menu)
    menuForgetRect = QRect(20, 18, 170, 36);
    for (int y = menuForgetRect.top(); y <= menuForgetRect.bottom(); ++y)
        drawLine(menuForgetRect.left(), y, menuForgetRect.right(), y, QColor(65, 28, 32));
    drawThickLine(menuForgetRect.left(), menuForgetRect.top(), menuForgetRect.right(), menuForgetRect.top(), 2, QColor(255, 95, 95));
    drawText(menuForgetRect.left() + 14, menuForgetRect.top() + 10, "FORGET ALL", 2, QColor(255, 140, 140));

    // HELP Button (top-right of Main Menu)
    menuHelpRect = QRect(canvasWidth - 130, 18, 110, 36);
    for (int y = menuHelpRect.top(); y <= menuHelpRect.bottom(); ++y)
        drawLine(menuHelpRect.left(), y, menuHelpRect.right(), y, QColor(32, 58, 72));
    drawThickLine(menuHelpRect.left(), menuHelpRect.top(), menuHelpRect.right(), menuHelpRect.top(), 2, QColor(110, 235, 255));
    drawText(menuHelpRect.left() + 26, menuHelpRect.top() + 10, "HELP", 2, QColor(110, 235, 255));

    // Render Active Dropdown Overlay
    dropdownItemRects.clear();
    if (openDropdown != 0)
    {
        QStringList items;
        QRect anchor;
        if (openDropdown == 1)
        {
            anchor = menuCharDropRect;
            for (const auto &c : chars)
                items << (highScore >= c.unlockScore ? c.name : QString("%1 (LOCKED %2)").arg(c.name).arg(c.unlockScore));
        }
        else if (openDropdown == 2)
        {
            anchor = menuDiffDropRect;
            for (int i = 0; i < 7; ++i)
                items << difficultyName(static_cast<DifficultySetting>(i));
        }
        else if (openDropdown == 3)
        {
            anchor = menuModeRect;
            for (int i = 0; i < 4; ++i)
                items << modeName(static_cast<GameMode>(i));
        }

        const int itemH = 26;
        const int listY = anchor.bottom() + 2;
        for (int i = 0; i < items.size(); ++i)
        {
            QRect r(anchor.left(), listY + i * itemH, anchor.width(), itemH);
            dropdownItemRects.append(r);
            for (int y = r.top(); y < r.bottom(); ++y)
                drawLine(r.left(), y, r.right(), y, (i % 2 == 0) ? QColor(20, 32, 26) : QColor(26, 40, 32));
            drawLine(r.left(), r.bottom(), r.right(), r.bottom(), QColor(80, 140, 100));
            drawText(r.left() + 10, r.top() + 6, items[i], 2, QColor(235, 250, 220), 1);
        }
    }

    if (showHelpOverlay)
    {
        const int hw = std::min(820, canvasWidth - 60);
        const int hx = cx - hw / 2;
        const int hy = std::max(30, (canvasHeight - 460) / 2);
        for (int y = hy; y < hy + 460; ++y)
            drawLine(hx, y, hx + hw, y, QColor(12, 22, 18));
        drawThickLine(hx, hy, hx + hw, hy, 2, QColor(110, 235, 255));
        drawThickLine(hx, hy + 460, hx + hw, hy + 460, 2, QColor(110, 235, 255));

        drawText(cx - textWidth("FIELD MANUAL: ALLIES, ENEMIES & HAZARDS", 3) / 2, hy + 18,
                 "FIELD MANUAL: ALLIES, ENEMIES & HAZARDS", 3, QColor(110, 235, 255));

        drawText(hx + 24, hy + 65,  "ALLIES (TIMED COMPANIONS):", 2, QColor(110, 255, 130));
        drawText(hx + 24, hy + 90,  "- CYBER-DRONE: AUTO-TARGETS & SHOOTS LASERS AT ENEMIES", 2, QColor(200, 235, 215));
        drawText(hx + 24, hy + 114, "- MEDIC-BOT: PERIODICALLY RESTORES +1 HEART", 2, QColor(200, 235, 215));
        drawText(hx + 24, hy + 138, "- AEGIS-DRONE: PROJECTS A PROTECTIVE ENERGY BARRIER", 2, QColor(200, 235, 215));

        drawText(hx + 24, hy + 176, "ENEMIES:", 2, QColor(255, 95, 95));
        drawText(hx + 24, hy + 201, "- SHAMBLER ZOMBIE & LEAPING GHOUL: GROUND PATROL (STOMPABLE)", 2, QColor(235, 200, 200));
        drawText(hx + 24, hy + 225, "- WINGED RAD-BAT & VOLT-WISP: AERIAL HAZARDS", 2, QColor(235, 200, 200));
        drawText(hx + 24, hy + 249, "- ACID SPITTER & ARMORED BRUTE (2-HIT TANK)", 2, QColor(235, 200, 200));

        drawText(hx + 24, hy + 287, "SHIELDS, SHELTERS & TRAPS:", 2, QColor(255, 225, 90));
        drawText(hx + 24, hy + 312, "- RAD SHIELD: PROTECTS FROM EVERYTHING (RAIN, ZOMBIES, SNAKES, THUNDER)", 2, QColor(100, 245, 235));
        drawText(hx + 24, hy + 336, "- REAL SHELTER (CYAN): HEALS +3 HEARTS, GRANTS SHIELD & PET", 2, QColor(140, 245, 220));
        drawText(hx + 24, hy + 360, "- ILLUSION SHELTER (PURPLE): ACTUALLY A SNAKE TRAP!", 2, QColor(215, 120, 255));
        drawText(hx + 24, hy + 384, "- THUNDER: UMBRELLA/SHIELD ABSORBS IT, ELSE MIN(5, HP) DMG", 2, QColor(255, 225, 120));

        drawText(cx - textWidth("CLICK ANYWHERE OR PRESS ESC TO CLOSE", 2) / 2, hy + 415,
                 "CLICK ANYWHERE OR PRESS ESC TO CLOSE", 2, QColor(255, 245, 140));
    }
}

void MainWindow::drawLevelClearedScreen()
{
    for (int y = 90; y < 510; ++y)
        drawLine(80, y, canvasWidth - 80, y, QColor(12, 22, 18));

    static const char *nolanQuotes[12] = {
        "HIS JOURNEY TAKES THE NEXT PHASE THROUGH THE SULFUR REFINERY. DO NOT TRUST YOUR MEMENTO.",
        "NOW HE MUST CLEAR THIS LEVEL. AN IDEA IS LIKE A VIRUS - RESILIENT AND CONTAGIOUS.",
        "THE CHERENKOV CORE HUMS. WE LIVE IN A TWILIGHT WORLD, AND THERE ARE NO FRIENDS AT DUSK.",
        "REACTOR MELTDOWN AHEAD. DO NOT GO GENTLE INTO THAT GOOD NIGHT.",
        "GROUND ZERO CITADEL. EVERY GREAT MAGIC TRICK CONSISTS OF THREE PARTS: THE PRESTIGE.",
        "RADIOLYTIC PYRE BURNS. IT IS NOT WHO WE ARE UNDERNEATH, BUT WHAT WE DO THAT DEFINES US.",
        "OBSIDIAN TRENCH. YOU MUST NOT BE AFRAID TO DREAM A LITTLE BIGGER, DARLING.",
        "COBALT FALLOUT. TIME IS RELATIVE - WHAT HAPPENED, HAPPENED.",
        "ASH WASTES. SOME MEN JUST WANT TO WATCH THE WORLD BURN.",
        "PLASMA STORMFRONT. MANKIND WAS BORN ON EARTH, IT WAS NEVER MEANT TO DIE HERE.",
        "BIO-DOME RUINS. THE NIGHT IS DARKEST JUST BEFORE THE DAWN.",
        "URANIUM CORE. NOW I AM BECOME DEATH, THE DESTROYER OF WORLDS - ONE LAST CLIMB!"
    };

    const int qIdx = std::clamp(currentLevel - 1, 0, 11);
    const int lvlSec = levelFrames / FPS;
    const int totSec = totalRunFrames / FPS;

    const QString hdr = QString("SECTOR %1 CLEARED!").arg(currentLevel);
    drawText((canvasWidth - textWidth(hdr, 4)) / 2, 120, hdr, 4, QColor(110, 255, 130), 2);

    const QString tStr = QString("SECTOR TIME: %1:%2   |   TOTAL TIME: %3:%4")
                             .arg(lvlSec / 60, 2, 10, QChar('0')).arg(lvlSec % 60, 2, 10, QChar('0'))
                             .arg(totSec / 60, 2, 10, QChar('0')).arg(totSec % 60, 2, 10, QChar('0'));
    drawText((canvasWidth - textWidth(tStr, 2)) / 2, 175, tStr, 2, QColor(255, 235, 120), 1);

    const QString quote = QString(nolanQuotes[qIdx]);
    drawText((canvasWidth - textWidth(quote, 2)) / 2, 230, quote, 2, QColor(180, 235, 255), 1);

    // Allow switching unlocked characters on the loading screen!
    const auto chars = characterProfiles();
    const CharacterProfile &curChar = chars[std::clamp(selectedCharacterIndex, 0, static_cast<int>(chars.size()) - 1)];
    levelCharPrevRect = QRect(canvasWidth / 2 - 220, 285, 40, 30);
    levelCharNextRect = QRect(canvasWidth / 2 + 180, 285, 40, 30);
    for (int y = 285; y <= 315; ++y)
    {
        drawLine(levelCharPrevRect.left(), y, levelCharPrevRect.right(), y, QColor(35, 55, 45));
        drawLine(levelCharNextRect.left(), y, levelCharNextRect.right(), y, QColor(35, 55, 45));
    }
    drawText(levelCharPrevRect.left() + 12, 291, "<", 2, QColor(255, 235, 110));
    drawText(levelCharNextRect.left() + 12, 291, ">", 2, QColor(255, 235, 110));
    const QString charSwitch = "OPERATIVE: " + curChar.name;
    drawText((canvasWidth - textWidth(charSwitch, 2)) / 2, 292, charSwitch, 2, curChar.trimColor, 1);

    const QString nextMsg = "CLICK ANYWHERE OR PRESS ENTER / SPACE FOR NEXT SECTOR";
    drawText((canvasWidth - textWidth(nextMsg, 2)) / 2, 355, nextMsg, 2, QColor(255, 245, 140), 1);
}

void MainWindow::drawVictoryScreen()
{
    for (int y = 70; y < 520; ++y)
        drawLine(70, y, canvasWidth - 70, y, QColor(12, 26, 20));

    const QString title = "CAMPAIGN VICTORY!";
    drawText((canvasWidth - textWidth(title, 4)) / 2, 95, title, 4, QColor(110, 255, 130), 2);

    const int totSec = totalRunFrames / FPS;
    const QString finalScore = QString("SCORE: %1  |  HIGH: %2  |  TIME: %3:%4")
                                   .arg(score).arg(highScore)
                                   .arg(totSec / 60, 2, 10, QChar('0')).arg(totSec % 60, 2, 10, QChar('0'));
    drawText((canvasWidth - textWidth(finalScore, 2)) / 2, 150, finalScore, 2, QColor(140, 240, 255), 1);

    const QString c1 = "AFTER AN ODYSSEY OF INTERSTELLAR PROPORTIONS THROUGH INSOMNIA AND HORRORS";
    const QString c2 = "OF OPPENHEIMER'S WORST DREAMS, HE FINALLY REUNITES WITH HIS FAMILY AND GAINS";
    const QString c3 = "WORLDWIDE PRESTIGE. SHOULD HE KEEP THIS HERO'S JOURNEY, NO LESS IN PROPORTION";
    const QString c4 = "THAN BATMAN AS A MENTAL MEMENTO, OR PARTAKE IN ANOTHER INCEPTION TO SEE HOW FAR HE CAN GO?";
    drawText((canvasWidth - textWidth(c1, 1)) / 2, 195, c1, 1, QColor(235, 245, 210), 1);
    drawText((canvasWidth - textWidth(c2, 1)) / 2, 212, c2, 1, QColor(235, 245, 210), 1);
    drawText((canvasWidth - textWidth(c3, 1)) / 2, 229, c3, 1, QColor(235, 245, 210), 1);
    drawText((canvasWidth - textWidth(c4, 1)) / 2, 246, c4, 1, QColor(255, 225, 120), 1);

    victoryEndlessRect = QRect(canvasWidth / 2 - 230, 305, 460, 42);
    for (int y = victoryEndlessRect.top(); y <= victoryEndlessRect.bottom(); ++y)
        drawLine(victoryEndlessRect.left(), y, victoryEndlessRect.right(), y, QColor(40, 95, 55));
    const QString endTxt = "ANOTHER INCEPTION (ENDLESS MODE FROM SECTOR 1)";
    drawText((canvasWidth - textWidth(endTxt, 2)) / 2, victoryEndlessRect.top() + 13, endTxt, 2, QColor(255, 235, 110), 1);

    victoryMenuRect = QRect(canvasWidth / 2 - 170, 365, 340, 38);
    for (int y = victoryMenuRect.top(); y <= victoryMenuRect.bottom(); ++y)
        drawLine(victoryMenuRect.left(), y, victoryMenuRect.right(), y, QColor(45, 55, 65));
    const QString menuTxt = "END GAMEPLAY (MAIN MENU)";
    drawText((canvasWidth - textWidth(menuTxt, 2)) / 2, victoryMenuRect.top() + 11, menuTxt, 2, QColor(200, 230, 210), 1);
}

void MainWindow::drawGameOverScreen()
{
    for (int y = 140; y < 460; ++y)
        drawLine(150, y, canvasWidth - 150, y, QColor(15, 25, 18));

    for (int x = 150; x < canvasWidth - 149; ++x)
    {
        drawLine(x, 140, x, 146, QColor(160, 45, 55));
        drawLine(x, 454, x, 460, QColor(160, 45, 55));
    }

    const QString title = "CRITICAL TOXICITY";
    drawText((canvasWidth - textWidth(title, 5)) / 2, 175,
             title, 5, QColor(255, 80, 95), 2);

    QString finalScore = "FINAL SCORE  " + QString::number(score);
    drawText((canvasWidth - textWidth(finalScore, 4)) / 2, 260,
             finalScore, 4, QColor(255, 235, 140), 2);

    QString reached = "REACHED " + getLevelTheme(currentLevel).name;
    drawText((canvasWidth - textWidth(reached, 2)) / 2, 310,
             reached, 2, QColor(160, 235, 185), 1);

    const QString failStory = "THE WASTELAND CLAIMED YOU, BUT HIS FAMILY STILL WAITS. RISE AGAIN!";
    drawText((canvasWidth - textWidth(failStory, 2)) / 2, 345,
             failStory, 2, QColor(255, 200, 120), 1);

    drawText((canvasWidth - textWidth("PRESS R OR CLICK RESTART", 3)) / 2, 390,
             "PRESS R OR CLICK RESTART", 3, QColor(120, 240, 170), 2);
}

void MainWindow::drawInstructions()
{
    drawText(15, canvasHeight - 24, "ARROWS MOVE  SPACE JUMP  S DROP  F11 FULLSCREEN  W/S CLIMB", 2,
             QColor(140, 180, 160));
}

// ============================================================
// COLLISION / BOUNDARIES / UTILITY
// ============================================================

QRect MainWindow::playerRect() const
{
    return QRect(qRound(player.x + 4), qRound(player.y + 2),
                 player.width - 8, player.height - 2);
}

QRect MainWindow::raindropRect(const Raindrop &drop) const
{
    const int cx = qRound(drop.x);
    const int cy = qRound(drop.y);
    const int r = drop.radius;
    const int len = drop.length;
    return QRect(cx - r - 1, cy - len, (r + 1) * 2, len + r + 2);
}

QRect MainWindow::collectibleRect(const Collectible &item) const
{
    int x = qRound(item.x);
    int y = qRound(item.y);
    return QRect(x - 14, y - 14, 28, 28);
}

void MainWindow::clampPlayerToScreen()
{
    const double clampedX = std::max(5.0,
        std::min(static_cast<double>(worldWidth - player.width - 5), player.x));
    if (clampedX != player.x)
        player.velocityX = 0.0;
    player.x = clampedX;

    if (player.y < 30.0)
    {
        player.y = 30.0;
        player.velocityY = 0.0;
    }
}

bool MainWindow::protectedFromRain() const
{
    return player.umbrellaFrames > 0 || player.shieldFrames > 0 ||
           shelteredByPlatform() || shelteredByTree();
}

bool MainWindow::shelteredByPlatform() const
{
    // Platforms no longer shield players from raindrops; only Umbrellas and Rad Shields protect!
    return false;
}

bool MainWindow::nearTree(double worldX) const
{
    for (int tx = 180; tx < worldWidth; tx += 520)
        if (std::abs(worldX - tx) < 80) return true;
    return false;
}

bool MainWindow::shelteredByTree() const
{
    const double cx = player.x + player.width / 2.0;
    const double headY = player.y;
    if (headY < groundY() - 110 || headY > groundY() - 20) return false;
    for (int tx = 180; tx < worldWidth; tx += 520)
        if (std::abs(cx - tx) < 80 && player.y > groundY() - 110 && player.y < groundY() - 20) return true;
    return false;
}

int MainWindow::randomInt(int minValue, int maxValue) const
{
    return QRandomGenerator::global()->bounded(minValue, maxValue + 1);
}

double MainWindow::randomDouble(double minValue, double maxValue) const
{
    double r = QRandomGenerator::global()->generateDouble();
    return minValue + r * (maxValue - minValue);
}

QColor MainWindow::powerColor(PowerType type) const
{
    switch (type)
    {
    case STAR: return QColor(100, 255, 60);
    case APPLE: return QColor(220, 225, 230);
    case UMBRELLA: return QColor(120, 170, 210);
    case BIG_UMBRELLA: return QColor(245, 205, 35);
    case LARGE_UMBRELLA: return QColor(60, 240, 195);
    case HEALTH_POWER: return QColor(255, 65, 80);
    case ROBOT_PET:
    case MEDIC_PET:
    case AEGIS_PET: return QColor(0, 210, 255);
    case LANTERN_POWER: return QColor(255, 195, 50);
    case SPEED_BOOST: return QColor(255, 235, 50);
    case SHIELD_POWER: return QColor(80, 245, 215);
    case JUMP_BOOST: return QColor(110, 255, 130);
    case MAGNET_POWER: return QColor(255, 110, 190);
    case SLOW_RAIN: return QColor(120, 215, 255);
    case DOUBLE_SCORE: return QColor(255, 235, 90);
    }
    return Qt::white;
}

QString MainWindow::powerName(PowerType type) const
{
    switch (type)
    {
    case STAR: return "FUEL ROD";
    case APPLE: return "RATIONS";
    case UMBRELLA: return "LEAD PARASOL [S]";
    case BIG_UMBRELLA: return "HAZMAT CANOPY [M]";
    case LARGE_UMBRELLA: return "RAD DOME [L]";
    case HEALTH_POWER: return "RAD-MEDKIT";
    case ROBOT_PET: return "CYBER-DRONE PET";
    case SPEED_BOOST: return "ADRENALINE";
    case SHIELD_POWER: return "RAD SHIELD";
    case JUMP_BOOST: return "EXO JUMP";
    case MAGNET_POWER: return "SCAVENGER MAGNET";
    case SLOW_RAIN: return "DECONTAMINANT";
    case DOUBLE_SCORE: return "2X SCAVENGE";
    }
    return "NONE";
}

void MainWindow::updateStatusLabels()
{
    if (!ui) return;

    if (gameState == START_SCREEN)
    {
        ui->statusLabel->setText("Ready  |  SPACE or START to enter Sector 1");
        ui->scoreLabel->setText("Score: 0");
        ui->healthLabel->setText("Health: 5");
        ui->powerLabel->setText("Gear: NONE");
        ui->levelLabel->setText("Sector: 1");
    }
    else
    {
        ui->scoreLabel->setText("Score: " + QString::number(score));
        ui->healthLabel->setText("Health: " + QString::number(player.health) + " / " + QString::number(MAX_HEALTH));
        ui->levelLabel->setText("Sector: " + QString::number(currentLevel));

        QString power = "NONE";
        int frames = 0;
        if (robot.active)
        {
            power = "CYBER-DRONE"; frames = robot.activeFrames;
        }
        else if (player.umbrellaTier == 3)
        {
            power = "RAD DOME [L]"; frames = player.umbrellaFrames;
        }
        else if (player.umbrellaTier == 2)
        {
            power = "HAZMAT CANOPY [M]"; frames = player.umbrellaFrames;
        }
        else if (player.umbrellaTier == 1)
        {
            power = "LEAD PARASOL [S]"; frames = player.umbrellaFrames;
        }
        else if (player.speedBoostFrames > 0) { power = "ADRENALINE"; frames = player.speedBoostFrames; }
        else if (player.shieldFrames > 0) { power = "RAD SHIELD"; frames = player.shieldFrames; }
        else if (player.jumpBoostFrames > 0) { power = "EXO JUMP"; frames = player.jumpBoostFrames; }
        else if (player.magnetFrames > 0) { power = "SCAVENGER MAGNET"; frames = player.magnetFrames; }
        else if (player.slowRainFrames > 0) { power = "DECONTAMINANT"; frames = player.slowRainFrames; }
        else if (player.doubleScoreFrames > 0) { power = "2X SCAVENGE"; frames = player.doubleScoreFrames; }

        if (frames > 0)
            power += "  " + QString::number((frames + FPS - 1) / FPS) + "s";

        ui->powerLabel->setText("Gear: " + power);

        if (gameState == GAME_OVER)
            ui->statusLabel->setText("CRITICAL TOXICITY  |  Press R or click RESTART");
        else if (pauseGame)
            ui->statusLabel->setText("PAUSED  |  Press P to continue");
        else
            ui->statusLabel->setText("Ascend right & up to Shelter  |  F11 for Fullscreen");
    }
}

// ============================================================
// BUTTON SLOTS
// ============================================================

void MainWindow::on_startButton_clicked()
{
    startGame();
}

void MainWindow::on_restartButton_clicked()
{
    restartGame();
}

void MainWindow::on_exitButton_clicked()
{
    gameTimer->stop();
    gameState = START_SCREEN;
    ui->restartButton->show();
    ui->exitButton->show();
    ui->startButton->show();
    renderScene();
    setFocus();
}
