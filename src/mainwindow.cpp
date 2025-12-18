#include "mainwindow.h"
#include <QTimer>
#include <QMenuBar>
#include <QFileDialog>
#include <QMessageBox>
#include <QGraphicsTextItem>
#include <QApplication>
#include <QMouseEvent>
#include <QStatusBar>
#include <QSoundEffect>
#include <fstream>
#include <QGridLayout>
#include <QLabel>
#include <QDir>
#include <QFileInfo>
#include <QEasingCurve>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QCoreApplication>
#include <QFile>
#include <QRandomGenerator>
#include <QPainter>
#include <QPixmap>
#include <QHash>
#include <algorithm>
#include <QSvgRenderer>

static bool readTextFileQt(const QString &path, QString &outText, QString &outErr) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        outErr = f.errorString();
        return false;
    }
    outText = QString::fromUtf8(f.readAll());
    return true;
}

static bool isQtResourcePath(const QString &p) {
    return p.startsWith(":/");
}

static QString buildTheme(bool dark, QString &bgOut) {
    const QString bg          = dark ? "#0f1115" : "#f7f9fc";
    const QString panel       = dark ? "#151a20" : "#eef2f8";
    const QString btn         = dark ? "#1f252d" : "#ffffff";
    const QString btnBorder   = dark ? "#2c333d" : "#d4d9e1";
    const QString btnHover    = dark ? "#29323d" : "#e9eef5";
    const QString btnPressed  = dark ? "#1a2028" : "#dbe2ec";
    const QString disabledBg  = dark ? "#1a1f27" : "#e5e8ed";
    const QString disabledTxt = dark ? "#5f6877" : "#a0a7b3";
    const QString text        = dark ? "#e6edf3" : "#1e2430";
    const QString accent      = "#00c896";
    const QString accentHover = "#00e0aa";
    const QString accentPress = "#00a67f";
    const QString textOnAccent= dark ? "#0b1014" : "#0b1014";

    bgOut = bg;

    return QString(R"(
QWidget { background-color:%1; color:%2; font-family:'Segoe UI'; }
QLabel { color:%2; }
QPushButton {
    background-color:%3;
    border:1px solid %4;
    border-radius:12px;
    color:%2;
    padding:12px 18px;
    font-size:16px;
    font-weight:600;
}
QPushButton:hover { background-color:%5; border-color:%5; color:%2; }
QPushButton:pressed { background-color:%6; }
QPushButton:disabled { background-color:%7; color:%8; border-color:%7; }
QPushButton[accent="true"] { background-color:%9; color:%10; border-color:%9; }
QPushButton[accent="true"]:hover { background-color:%11; color:%10; border-color:%11; }
QPushButton[accent="true"]:pressed { background-color:%12; color:%10; }
QPushButton[ghost="true"] { background-color:transparent; border-color:%4; color:%2; }
QPushButton[ghost="true"]:hover { border-color:%9; color:%9; }
QWidget[panel="true"] { background-color:%13; }
QGraphicsView { background:%1; border:none; }
QScrollArea, QFrame { background-color:%1; }
)" )
        .arg(bg)
        .arg(text)
        .arg(btn)
        .arg(btnBorder)
        .arg(btnHover)
        .arg(btnPressed)
        .arg(disabledBg)
        .arg(disabledTxt)
        .arg(accent)
        .arg(textOnAccent)
        .arg(accentHover)
        .arg(accentPress)
        .arg(panel);
}

static QString spritePathForType(CompType type) {
    switch (type) {
        case CompType::AND: return ":/sprites/sprites/gate_and.svg";
        case CompType::OR: return ":/sprites/sprites/gate_or.svg";
        case CompType::NOT: return ":/sprites/sprites/gate_not.svg";
        case CompType::XOR: return ":/sprites/sprites/gate_xor.svg";
        case CompType::Input: return ":/sprites/sprites/input.svg";
        case CompType::Output: return ":/sprites/sprites/output.svg";
        case CompType::Wire: return ":/sprites/sprites/wire.svg";
        default: return QString();
    }
}

static QPixmap renderSvgSprite(const QString &resourcePath, int size) {
    if (resourcePath.isEmpty()) return QPixmap();

    const QString key = QString("%1|%2").arg(resourcePath).arg(size);
    static QHash<QString, QPixmap> cache;
    auto it = cache.constFind(key);
    if (it != cache.constEnd()) return it.value();

    QSvgRenderer renderer(resourcePath);
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    if (renderer.isValid()) {
        QPainter painter(&pm);
        painter.setRenderHint(QPainter::Antialiasing, true);
        renderer.render(&painter, QRectF(0, 0, size, size));
        painter.end();
    }

    cache.insert(key, pm);
    return pm;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), board(6,6)
{
    setWindowTitle("Circuit Crafters");
    resize(1024, 768);

    // Central Stacked Widget
    stackedWidget = new QStackedWidget(this);
    setCentralWidget(stackedWidget);

    loadAvailableLevels();

    // Initialize Screens
    setupStartScreen();
    setupLevelSelectScreen();
    setupGameScreen();
    setupSettingsScreen(); // New
    setupHelpScreen();
    applyTheme();

    // Audio
    placeSound.setSource(QUrl::fromLocalFile("sounds/place.wav"));
    winSound.setSource(QUrl::fromLocalFile("sounds/win.wav"));
    placeSound.setVolume(0.5f);
    winSound.setVolume(0.7f);

    // Timer
    animTimer = new QTimer(this);
    connect(animTimer, &QTimer::timeout, this, [this]() {
        animStep++;
        drawBoard();
        if (animStep > board.rows() + board.cols() + 5) {
            animTimer->stop();
            animating = false;
        }
    });

    showMainMenu();
}

MainWindow::~MainWindow() {}

void MainWindow::setupStartScreen() {
    startScreenWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(startScreenWidget);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(16);

    // Title with emoji
    QLabel *title = new QLabel("⚡ CIRCUIT CRAFTERS", startScreenWidget);
    title->setStyleSheet("font-size: 52px; font-weight: bold; color: #00C896; margin-bottom: 20px;");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    // Subtitle
    QLabel *subtitle = new QLabel("Build Logic, Master Circuits", startScreenWidget);
    subtitle->setStyleSheet("font-size: 16px; color: #6b7c8e; margin-bottom: 30px;");
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitle);

    // Main play button - bigger and more prominent
    QPushButton *playBtn = new QPushButton("▶  START", startScreenWidget);
    playBtn->setFixedSize(240, 70);
    playBtn->setProperty("accent", true);
    playBtn->setStyleSheet("font-size: 26px; border-radius: 16px; font-weight: bold;");
    connect(playBtn, &QPushButton::clicked, this, &MainWindow::showLevelSelect);
    layout->addWidget(playBtn, 0, Qt::AlignCenter);

    // Secondary buttons in horizontal layout
    QHBoxLayout *secondaryLayout = new QHBoxLayout();
    secondaryLayout->setSpacing(12);

    QPushButton *editorBtn = new QPushButton("✎ Editor", startScreenWidget);
    editorBtn->setFixedSize(110, 48);
    editorBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    connect(editorBtn, &QPushButton::clicked, [this]() {
        editorMode = true;
        currentObjective = "Editor: design your own level";
        currentLevel = -1;
        currentMaxGates = -1;
        currentMaxMoves = -1;
        currentBanned.clear();
        board = Board(8,8);
        undoStack.clear();
        incorrectOutputs.clear();
        moveCount = 0;
        if (objectiveLabel) objectiveLabel->setText(currentObjective);
        stackedWidget->setCurrentWidget(gameScreenWidget);
        animateIn(gameScreenWidget);
        drawBoard();
    });
    secondaryLayout->addWidget(editorBtn);

    QPushButton *helpBtn = new QPushButton("? Help", startScreenWidget);
    helpBtn->setFixedSize(110, 48);
    helpBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    connect(helpBtn, &QPushButton::clicked, this, &MainWindow::showHelp);
    secondaryLayout->addWidget(helpBtn);

    QPushButton *settingsBtn = new QPushButton("⚙ Settings", startScreenWidget);
    settingsBtn->setFixedSize(110, 48);
    settingsBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    connect(settingsBtn, &QPushButton::clicked, this, &MainWindow::showSettings);
    secondaryLayout->addWidget(settingsBtn);

    layout->addLayout(secondaryLayout);

    stackedWidget->addWidget(startScreenWidget);
}

void MainWindow::setupSettingsScreen() {
    settingsWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(settingsWidget);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(30);

    QLabel *title = new QLabel("SETTINGS", settingsWidget);
    title->setStyleSheet("font-size: 36px; font-weight: bold; color: #00C896;");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title, 0, Qt::AlignCenter);

    // Dark Mode Toggle
    QPushButton *themeBtn = new QPushButton("Toggle Theme", settingsWidget);
    themeBtn->setFixedSize(250, 60);
    themeBtn->setProperty("accent", true);
    themeBtn->setStyleSheet("font-size: 20px; border-radius: 12px;");
    connect(themeBtn, &QPushButton::clicked, [this]() {
        darkMode = !darkMode;
        applyTheme();
    });
    layout->addWidget(themeBtn, 0, Qt::AlignCenter);

    QPushButton *eduBtn = new QPushButton("Toggle Edu Overlay", settingsWidget);
    eduBtn->setFixedSize(250, 60);
    eduBtn->setStyleSheet("font-size: 20px; border-radius: 12px;");
    connect(eduBtn, &QPushButton::clicked, [this]() {
        eduOverlay = !eduOverlay;
        drawBoard();
    });
    layout->addWidget(eduBtn, 0, Qt::AlignCenter);

    // Back Button
    QPushButton *backBtn = new QPushButton("BACK", settingsWidget);
    backBtn->setFixedSize(200, 60);
    backBtn->setProperty("ghost", true);
    backBtn->setStyleSheet("font-size: 24px; border-radius: 12px; margin-top: 40px;");
    connect(backBtn, &QPushButton::clicked, this, &MainWindow::showMainMenu);
    layout->addWidget(backBtn, 0, Qt::AlignCenter);

    stackedWidget->addWidget(settingsWidget);
}

void MainWindow::showSettings() {
    stackedWidget->setCurrentWidget(settingsWidget);
    animateIn(settingsWidget);
}

void MainWindow::setupLevelSelectScreen() {
    levelSelectWidget = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(levelSelectWidget);
    
    QLabel *title = new QLabel("SELECT LEVEL", levelSelectWidget);
    title->setStyleSheet("font-size: 32px; font-weight: bold; color: #00C896; margin-bottom: 20px;");
    title->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(title);

    levelGridLayout = new QGridLayout();
    levelGridLayout->setSpacing(16);

    QWidget *gridContainer = new QWidget();
    gridContainer->setLayout(levelGridLayout);
    mainLayout->addWidget(gridContainer, 0, Qt::AlignCenter);

    levelHintLabel = new QLabel("Select a level");
    levelHintLabel->setAlignment(Qt::AlignCenter);
    levelHintLabel->setStyleSheet("font-size: 14px; color: #9aa5b5; margin-top: 8px;");
    mainLayout->addWidget(levelHintLabel, 0, Qt::AlignCenter);

    QPushButton *backBtn = new QPushButton("BACK", levelSelectWidget);
    backBtn->setFixedSize(150, 50);
    backBtn->setProperty("ghost", true);
    connect(backBtn, &QPushButton::clicked, this, &MainWindow::showMainMenu);
    mainLayout->addWidget(backBtn, 0, Qt::AlignCenter);

    rebuildLevelGrid();
    stackedWidget->addWidget(levelSelectWidget);
}

void MainWindow::setupGameScreen() {
    gameScreenWidget = new QWidget(this);
    QHBoxLayout *mainLayout = new QHBoxLayout(gameScreenWidget);

    // Sidebar
    QWidget *sidebar = new QWidget(gameScreenWidget);
    sidebar->setFixedWidth(250);
    sidebar->setProperty("panel", true);
    QVBoxLayout *sideLayout = new QVBoxLayout(sidebar);

    QLabel *toolsLabel = new QLabel("COMPONENTS", sidebar);
    toolsLabel->setStyleSheet("font-size: 18px; font-weight: bold; margin-bottom: 10px; color: #00C896;");
    sideLayout->addWidget(toolsLabel);

    // Component Buttons
    auto addBtn = [&](QString name, CompType type) {
        QPushButton *btn = new QPushButton(name, sidebar);
        connect(btn, &QPushButton::clicked, [this, type]() {
            selectedType = type;
            statusBar()->showMessage("Selected: " + compTypeToString(type));
        });
        sideLayout->addWidget(btn);
    };

    addBtn("Wire", CompType::Wire);
    addBtn("AND Gate", CompType::AND);
    addBtn("OR Gate", CompType::OR);
    addBtn("NOT Gate", CompType::NOT);
    addBtn("XOR Gate", CompType::XOR);
    addBtn("Input", CompType::Input);
    addBtn("Output", CompType::Output);
    addBtn("Delete", CompType::Empty);

    sideLayout->addStretch();

    QPushButton *evalBtn = new QPushButton("EVALUATE", sidebar);
    evalBtn->setProperty("accent", true);
    evalBtn->setStyleSheet("height: 50px; font-size: 18px;");
    connect(evalBtn, &QPushButton::clicked, this, &MainWindow::onEvaluateClicked);
    sideLayout->addWidget(evalBtn);

    QPushButton *hintBtn = new QPushButton("HINT", sidebar);
    hintBtn->setProperty("ghost", true);
    connect(hintBtn, &QPushButton::clicked, [this]() {
        QString hint;
        QString desc = (currentLevel >=0 && currentLevel < levelDescriptions.size()) ? levelDescriptions[currentLevel] : QString();
        QString tag = difficultyTag(currentLevel);
        if (!desc.isEmpty()) hint = desc; else hint = "Focus on matching outputs; check gate orientation.";
        hint = QString("%1 Hint: %2").arg(tag, hint);
        QMessageBox::information(this, "Hint", hint);
    });
    sideLayout->addWidget(hintBtn);

    undoBtn = new QPushButton("UNDO", sidebar);
    undoBtn->setProperty("ghost", true);
    connect(undoBtn, &QPushButton::clicked, this, &MainWindow::onUndoClicked);
    sideLayout->addWidget(undoBtn);

    restartBtn = new QPushButton("RESTART", sidebar);
    restartBtn->setProperty("ghost", true);
    connect(restartBtn, &QPushButton::clicked, this, &MainWindow::onRestartClicked);
    sideLayout->addWidget(restartBtn);

    QPushButton *loadBtn = new QPushButton("LOAD", sidebar);
    loadBtn->setProperty("ghost", true);
    connect(loadBtn, &QPushButton::clicked, this, &MainWindow::onLoadClicked);
    sideLayout->addWidget(loadBtn);

    QPushButton *saveBtn = new QPushButton("SAVE", sidebar);
    saveBtn->setProperty("ghost", true);
    connect(saveBtn, &QPushButton::clicked, this, &MainWindow::onSaveClicked);
    sideLayout->addWidget(saveBtn);

    QPushButton *menuBtn = new QPushButton("MENU", sidebar);
    menuBtn->setProperty("ghost", true);
    connect(menuBtn, &QPushButton::clicked, this, &MainWindow::showMainMenu);
    sideLayout->addWidget(menuBtn);

    mainLayout->addWidget(sidebar);

    // Game View
    scene = new QGraphicsScene(this);
    view = new QGraphicsView(scene);
    view->setRenderHint(QPainter::Antialiasing);
    view->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    view->viewport()->installEventFilter(this);
    
    // Right side: objective + board
    QVBoxLayout *boardLayout = new QVBoxLayout();
    objectiveLabel = new QLabel("Objective will appear here.");
    objectiveLabel->setAlignment(Qt::AlignLeft);
    objectiveLabel->setStyleSheet("font-size: 14px; font-weight: 600; margin: 4px 0 6px 0;");
    boardLayout->addWidget(objectiveLabel);

    // Stats and combo display
    QHBoxLayout *statsLayout = new QHBoxLayout();
    statsLabel = new QLabel("Stars: 0 | Perfect: 0");
    statsLabel->setStyleSheet("font-size: 12px; color: #6b7c8e;");
    statsLayout->addWidget(statsLabel);
    
    comboLabel = new QLabel("");
    comboLabel->setStyleSheet("font-size: 12px; font-weight: bold; color: #00C896;");
    comboLabel->setAlignment(Qt::AlignRight);
    statsLayout->addWidget(comboLabel);
    boardLayout->addLayout(statsLayout);

    boardLayout->addWidget(view);

    mainLayout->addLayout(boardLayout, 1);

    stackedWidget->addWidget(gameScreenWidget);
}

void MainWindow::showMainMenu() {
    stackedWidget->setCurrentWidget(startScreenWidget);
    animateIn(startScreenWidget);
}

void MainWindow::showLevelSelect() {
    rebuildLevelGrid();
    stackedWidget->setCurrentWidget(levelSelectWidget);
    animateIn(levelSelectWidget);
}

void MainWindow::showHelp() {
    stackedWidget->setCurrentWidget(helpWidget);
    animateIn(helpWidget);
}

void MainWindow::startGame(int levelIndex) {
    if (levelIndex < 0 || levelIndex >= levelFiles.size()) {
        QMessageBox::warning(this, "Level", "Level not available.");
        return;
    }
    currentLevel = levelIndex;
    loadLevel(levelIndex);
    
    moveCount = 0;
    undoStack.clear();
    incorrectOutputs.clear();
    updateStatsDisplay();
    statusBar()->showMessage("Level " + QString::number(levelIndex + 1) + " Started");
    stackedWidget->setCurrentWidget(gameScreenWidget);
    animateIn(gameScreenWidget);
    drawBoard();
}

QString MainWindow::compTypeToString(CompType type) {
    switch (type) {
        case CompType::Wire: return "Wire";
        case CompType::Input: return "Input";
        case CompType::Output: return "Output";
        case CompType::AND: return "AND";
        case CompType::OR: return "OR";
        case CompType::NOT: return "NOT";
        case CompType::XOR: return "XOR";
        case CompType::Empty: return "Delete";
        default: return "Unknown";
    }
}

void MainWindow::applyTheme() {
    QString bg;
    const QString qss = buildTheme(darkMode, bg);
    palette = currentPalette();
    this->setStyleSheet(qss);

    if (view) {
        view->setBackgroundBrush(QColor(palette.bg));
    }
}

MainWindow::UiPalette MainWindow::currentPalette() const {
    UiPalette p;
    if (darkMode) {
        p.bg = QColor("#0f1115");
        p.panel = QColor("#151a20");
        p.gridBg = QColor("#1c2129");
        p.gridBorder = QColor("#2a303a");
        p.inputOn = QColor(0, 190, 120);
        p.inputOff = QColor(170, 60, 60);
        p.gateOn = QColor(0, 140, 90);
        p.gateOff = QColor(90, 40, 40);
        p.wireOn = QColor(0, 255, 170);
        p.wireOff = QColor(120, 60, 60);
        p.wave = QColor(0, 200, 150);
        p.text = QColor("#e6edf3");
    } else {
        p.bg = QColor("#f7f9fc");
        p.panel = QColor("#eef2f8");
        p.gridBg = QColor("#ffffff");
        p.gridBorder = QColor("#d8dde5");
        p.inputOn = QColor(0, 170, 100);
        p.inputOff = QColor(190, 80, 80);
        p.gateOn = QColor(0, 150, 100);
        p.gateOff = QColor(170, 90, 90);
        p.wireOn = QColor(0, 200, 150);
        p.wireOff = QColor(160, 90, 90);
        p.wave = QColor("#00c896");
        p.text = QColor("#1e2430");
    }
    return p;
}

void MainWindow::loadAvailableLevels() {
    levelFiles.clear();
    levelDescriptions.clear();

    // Prefer levels embedded in the Qt resource system.
    {
        QDir resDir(":/levels");
        if (resDir.exists()) {
            const QStringList files = resDir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
            for (const QString &f : files) {
                levelFiles << (":/levels/" + f);
            }
        }
    }

    // Fallback: Try to find levels directory on disk.
    if (levelFiles.isEmpty()) {
        QString levelsPath = absoluteLevelPath("levels");
        QDir dir(levelsPath);
        if (dir.exists()) {
            const QStringList files = dir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
            for (const QString &f : files) {
                levelFiles << ("levels/" + f);
            }
        }
    }

    // Fallback to legacy list if no files found
    if (levelFiles.isEmpty()) {
        levelFiles = {
            "levels/level1.json",
            "levels/level2.json",
            "levels/level3.json",
            "levels/level4.json",
            "levels/level5.json"
        };
    }

    const QStringList defaults = {
        "Bridge the signal across",
        "Invert to light the target",
        "Combine two highs to win",
        "One of them must be on",
        "Three inputs, one goal"
    };

    for (int i = 0; i < levelFiles.size(); ++i) {
        const QString base = QFileInfo(levelFiles[i]).baseName().toLower();
        if (base.contains("tutorial")) {
            levelDescriptions << "Guided tutorial: learn the basics";
        } else {
            levelDescriptions << (i < defaults.size() ? defaults[i] : QString("Build the logic to reach the target"));
        }
    }
}

void MainWindow::rebuildLevelGrid() {
    if (!levelGridLayout) return;

    loadAvailableLevels();

    while (QLayoutItem *item = levelGridLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }

    if (levelFiles.isEmpty()) {
        QLabel *empty = new QLabel("No level files found in /levels.");
        empty->setAlignment(Qt::AlignCenter);
        levelGridLayout->addWidget(empty, 0, 0);
        return;
    }

    const int columns = 5;
    for (int i = 0; i < levelFiles.size(); ++i) {
        QString base = QFileInfo(levelFiles[i]).baseName();
        QString desc = (i < levelDescriptions.size()) ? levelDescriptions[i] : QString("Build the logic");
        QString label = QString("Level %1").arg(i + 1);
        QPushButton *lvlBtn = new QPushButton(label);
        lvlBtn->setFixedSize(110, 90);
        lvlBtn->setProperty("accent", true);
        QString tag = difficultyTag(i);
        lvlBtn->setToolTip(QString("%1 (%2)\n%3").arg(base, tag, desc));
        lvlBtn->setStyleSheet("font-size: 16px; font-weight: 700; line-height: 1.2; text-align: center;");
        lvlBtn->setProperty("levelIndex", i);

        connect(lvlBtn, &QPushButton::clicked, [this, i]() {
            startGame(i);
        });

        lvlBtn->installEventFilter(this);

        int row = i / columns;
        int col = i % columns;
        levelGridLayout->addWidget(lvlBtn, row, col);
    }
}


void MainWindow::drawBoard() {
    scene->clear();
    tutorialHighlight = nullptr;

    int R = board.rows();
    int C = board.cols();
    
    // Center the board in the view
    int boardWidth = C * cellSize;
    int boardHeight = R * cellSize;
    scene->setSceneRect(-50, -50, boardWidth + 100, boardHeight + 100);

    for (int r = 0; r < R; r++) {
        for (int c = 0; c < C; c++) {

            int x = c * cellSize;
            int y = r * cellSize;

            const Comp &cp = board.at(r, c);
            QColor fillColor = palette.gridBg;
            QColor borderColor = palette.gridBorder;

            int dist = r + c; // animation wave distance

            // Animation Logic
            if (animating && dist == animStep) {
                borderColor = palette.wave; // Wave front
            }

            // Logic Coloring
            if (!animating || (animating && dist <= animStep)) {
                if (cp.type == CompType::Input) {
                    fillColor = cp.value ? palette.inputOn : palette.inputOff;
                } else if (cp.type != CompType::Empty && cp.type != CompType::Wire) {
                     auto key = std::make_pair(r, c);
                     if (lastEval.cellValues.count(key)) {
                         bool val = lastEval.cellValues.at(key);
                         fillColor = val ? palette.gateOn : palette.gateOff;
                     } else {
                         fillColor = palette.gateOff;
                     }
                } else if (cp.type == CompType::Wire) {
                    auto key = std::make_pair(r, c);
                    if (lastEval.cellValues.count(key)) {
                        bool val = lastEval.cellValues.at(key);
                        fillColor = val ? palette.wireOn : palette.wireOff;
                    } else {
                        fillColor = palette.wireOff;
                    }
                }
            }

            // Draw Cell Background
            QPen borderPen(borderColor);
            if (cp.type == CompType::Output) {
                // Highlight incorrect outputs
                for (const QPoint &p : incorrectOutputs) {
                    if (p.x() == r && p.y() == c) {
                        borderPen.setColor(QColor(220, 80, 80));
                        borderPen.setWidth(3);
                        break;
                    }
                }
            }

            // Signal flow emphasis
            if (lastEval.cellValues.count({r,c})) {
                bool val = lastEval.cellValues[{r,c}];
                if (val) {
                    borderPen.setWidth(2);
                    borderPen.setColor(palette.wave);
                }
            }

            QGraphicsRectItem *rect = scene->addRect(x, y, cellSize, cellSize, borderPen, QBrush(palette.gridBg));
            rect->setZValue(0);
            
            // Draw Component
            if (cp.type != CompType::Empty) {
                // Wire gets special rendering - draw it differently
                if (cp.type == CompType::Wire) {
                    // Draw visible wire background
                    QGraphicsRectItem *wireBox = scene->addRect(x+4, y+4, cellSize-8, cellSize-8, 
                        QPen(fillColor, 2), QBrush(fillColor.lighter(150)));
                    wireBox->setOpacity(0.4);
                    wireBox->setZValue(5);
                    // Draw wire lines
                    QPen wirePen(fillColor, 4);
                    wirePen.setCapStyle(Qt::RoundCap);
                    auto *h = scene->addLine(x+8, y+cellSize/2, x+cellSize-8, y+cellSize/2, wirePen);
                    auto *v = scene->addLine(x+cellSize/2, y+8, x+cellSize/2, y+cellSize-8, wirePen);
                    h->setZValue(6);
                    v->setZValue(6);
                } else {
                    const int spriteSize = cellSize - 12;
                    // Fill background for the sprite (keeps theme-driven coloring)
                    auto *inner = scene->addRect(x+4, y+4, cellSize-8, cellSize-8, Qt::NoPen, QBrush(fillColor));
                    inner->setZValue(5);

                    const QString spriteRes = spritePathForType(cp.type);
                    const QPixmap pm = renderSvgSprite(spriteRes, spriteSize);
                    auto *pixItem = scene->addPixmap(pm);
                    pixItem->setPos(x + 6, y + 6);
                    pixItem->setZValue(10);
                    pixItem->setTransformOriginPoint(spriteSize / 2.0, spriteSize / 2.0);
                    pixItem->setRotation(90.0 * cp.rotation);

                    // Minimal numeric overlay for IO clarity
                    if (cp.type == CompType::Input || cp.type == CompType::Output) {
                        const QString ioText = (cp.type == CompType::Input)
                            ? QString::number(cp.value ? 1 : 0)
                            : QString(cp.targetValue ? "T1" : "T0");
                        QGraphicsTextItem *t = scene->addText(ioText);
                        QFont f("Segoe UI", 10, QFont::Bold);
                        t->setFont(f);
                        t->setDefaultTextColor(palette.text);
                        t->setZValue(20);
                        QRectF br = t->boundingRect();
                        t->setPos(x + (cellSize - br.width())/2, y + (cellSize - br.height())/2);
                    }

                    if (eduOverlay) {
                        QString tt;
                        if (cp.type == CompType::AND) {
                            tt = "<b>AND Gate (Conjunction ∧)</b><br>"
                                 "Logic: A ∧ B = 1 if both A=1 AND B=1<br>"
                                 "Truth table: 0∧0=0, 0∧1=0, 1∧0=0, 1∧1=1<br>"
                                 "<i>Boolean algebra: Intersection of sets</i>";
                        } else if (cp.type == CompType::OR) {
                            tt = "<b>OR Gate (Disjunction ∨)</b><br>"
                                 "Logic: A ∨ B = 1 if A=1 OR B=1 (or both)<br>"
                                 "Truth table: 0∨0=0, 0∨1=1, 1∨0=1, 1∨1=1<br>"
                                 "<i>Boolean algebra: Union of sets</i>";
                        } else if (cp.type == CompType::NOT) {
                            tt = "<b>NOT Gate (Negation ¬)</b><br>"
                                 "Logic: ¬A inverts the input<br>"
                                 "Truth table: ¬0=1, ¬1=0<br>"
                                 "<i>Boolean algebra: Complement</i>";
                        } else if (cp.type == CompType::XOR) {
                            tt = "<b>XOR Gate (Exclusive OR ⊕)</b><br>"
                                 "Logic: A ⊕ B = 1 if inputs differ<br>"
                                 "Truth table: 0⊕0=0, 0⊕1=1, 1⊕0=1, 1⊕1=0<br>"
                                 "<i>Boolean algebra: Symmetric difference</i>";
                        } else if (cp.type == CompType::Input) {
                            tt = "<b>Input Signal</b><br>"
                                 "Right-click to toggle 0/1<br>"
                                 "<i>Represents boolean variables</i>";
                        } else if (cp.type == CompType::Output) {
                            tt = "<b>Output Target</b><br>"
                                 "Must match target value (T:0 or T:1)<br>"
                                 "<i>Goal of your logic circuit</i>";
                        }
                        if (!tt.isEmpty()) {
                            pixItem->setToolTip(tt);
                        }
                    }
                }
                
                // Wire gets its own tooltip handling
                if (cp.type == CompType::Wire && eduOverlay) {
                    QString tt = "<b>Wire (Identity)</b><br>"
                                 "Carries signal unchanged<br>"
                                 "<i>Connects components in your circuit</i>";
                    rect->setToolTip(tt);
                }
            }
        }
    }

    // Keep tutorial overlay positioned relative to the view.
    if (tutorialActive) {
        ensureTutorialOverlay();
        if (tutorialOverlay && view && view->viewport()) {
            const int w = 360;
            const int h = 140;
            const int margin = 12;
            tutorialOverlay->setGeometry(margin, view->viewport()->height() - h - margin, w, h);
            tutorialOverlay->raise();
        }
    }
}


bool MainWindow::eventFilter(QObject *obj, QEvent *event) {
    // Level button hover -> update hint label
    if (auto btn = qobject_cast<QPushButton*>(obj)) {
        if (btn->property("levelIndex").isValid() && levelHintLabel) {
            int idx = btn->property("levelIndex").toInt();
            if (event->type() == QEvent::Enter) {
                QString desc = levelDescriptions.value(idx, "Build the logic to reach the target");
                QString tag = difficultyTag(idx);
                levelHintLabel->setText(QString("Level %1 (%2): %3").arg(idx + 1).arg(tag).arg(desc));
            } else if (event->type() == QEvent::Leave) {
                levelHintLabel->setText("Select a level");
            }
        }
        return false;
    }

    if (obj == view->viewport() && event->type() == QEvent::MouseButtonPress) {
        if (animating) return true; // block interactions during wave animation
        QMouseEvent *me = static_cast<QMouseEvent*>(event);
        QPointF pos = view->mapToScene(me->pos());

        int c = int(pos.x()) / cellSize;
        int r = int(pos.y()) / cellSize;

        if (r < 0 || r >= board.rows() || c < 0 || c >= board.cols()) return false;

        if (me->button() == Qt::LeftButton) {
            placeAtScenePos(pos, selectedType);
            statusBar()->showMessage(QString("Moves: %1").arg(moveCount));
            return true;
        }

        if (me->button() == Qt::RightButton) {
            Comp &cp = board.at(r,c);
            if (cp.type == CompType::Input && !cp.locked) {
                cp.value = !cp.value;
            } else if (!cp.locked) {
                cp.rotation = (cp.rotation + 1) % 4;
            }
            drawBoard();
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void MainWindow::placeAtScenePos(const QPointF &p, CompType type) {
    int c = int(p.x()) / cellSize;
    int r = int(p.y()) / cellSize;

    if (!board.inBounds(r, c))
        return;

    Comp &cp = board.at(r, c);

    if (cp.locked)
        return;

    Action act{r, c, cp, Comp(type)};
    cp = act.after;
    undoStack.append(act);
    moveCount++;
    drawBoard();

    placeSound.play();

}

void MainWindow::onEvaluateClicked() {
    lastEval = evaluateBoard(board);
    animStep = 0;
    animating = true;
    animTimer->start(150); // Start animation

    drawBoard();

    // Constraints check (challenge mode)
    int gateCount = 0;
    for (int r=0; r<board.rows(); ++r) for (int c=0; c<board.cols(); ++c) {
        const Comp &cp = board.at(r,c);
        if (cp.type != CompType::Empty && cp.type != CompType::Wire && cp.type != CompType::Input) gateCount++;
    }
    if (currentMaxGates >= 0 && gateCount > currentMaxGates) {
        QMessageBox::information(this, "Constraint", QString("Use at most %1 gates (you used %2)").arg(currentMaxGates).arg(gateCount));
        animating = false;
        return;
    }
    if (currentMaxMoves >= 0 && moveCount > currentMaxMoves) {
        QMessageBox::information(this, "Constraint", QString("Use at most %1 moves (you used %2)").arg(currentMaxMoves).arg(moveCount));
        animating = false;
        return;
    }
    if (!currentBanned.isEmpty()) {
        for (int r=0; r<board.rows(); ++r) for (int c=0; c<board.cols(); ++c) {
            const Comp &cp = board.at(r,c);
            QString t = compTypeToString(cp.type);
            if (currentBanned.contains(t, Qt::CaseInsensitive)) {
                QMessageBox::information(this, "Constraint", QString("Banned component used: %1").arg(t));
                animating = false;
                return;
            }
        }
    }

    if (lastEval.outputs.empty()) {
        QMessageBox::information(this, "No Output",
                                 "Place at least one Output cell.");
        return;
    }

    bool win = true;
    incorrectOutputs.clear();
    for (auto &kv : lastEval.outputs) {
        auto pos = kv.first;
        const Comp &cp = board.at(pos.first, pos.second);
        if (kv.second != cp.targetValue) {
            win = false;
            incorrectOutputs.append(QPoint(pos.first, pos.second));
        }
    }

    if (win) {
        // Simple scoring / stars
        int stars = 3;
        if (currentMaxMoves > 0 && moveCount > currentMaxMoves) stars = 1;
        else if (moveCount > currentMaxMoves && currentMaxMoves > 0) stars = 2;
        else if (moveCount > 20) stars = 1;
        else if (moveCount > 12) stars = 2;

        // Update stats
        totalStars += stars;
        consecutiveWins++;
        if (stars == 3) perfectSolutions++;
        updateStatsDisplay();

        QString starText(stars, QChar(0x2605)); // ★
        QString achievement = getAchievementMessage(stars);
        
        winSound.play();
        showWinParticles();
        
        statusBar()->showMessage(QString("Solved! %1 moves, %2 gates. %3").arg(moveCount).arg(gateCount).arg(starText));

        QString msg = QString("<center><h2>\u2728 Level Complete! \u2728</h2></center>"
                              "<p><b>Performance:</b></p>"
                              "<p>\u2022 Moves: %1<br>\u2022 Gates: %2<br>\u2022 Rating: %3</p>")
                      .arg(moveCount).arg(gateCount).arg(starText);
        
        if (!achievement.isEmpty()) {
            msg += QString("<p style='color: #00C896; font-weight: bold;'>\u2694 %1</p>").arg(achievement);
        }
        
        if (consecutiveWins >= 3) {
            msg += QString("<p style='color: #ff6b6b;'>🔥 %1x Win Streak!</p>").arg(consecutiveWins);
        }

        QMessageBox msgBox(this);
        msgBox.setWindowTitle("Success");
        msgBox.setTextFormat(Qt::RichText);
        msgBox.setText(msg);
        msgBox.exec();

        if (currentLevel + 1 < levelFiles.size()) {
            startGame(currentLevel + 1);
        } else {
            QString finalMsg = QString("<h2>🎉 Congratulations! 🎉</h2>"
                                       "<p>You've completed all levels!</p>"
                                       "<p><b>Final Stats:</b><br>"
                                       "\u2b50 Total Stars: %1<br>"
                                       "🌟 Perfect Solutions: %2</p>")
                               .arg(totalStars).arg(perfectSolutions);
            QMessageBox::information(this, "Game Complete", finalMsg);
            showMainMenu();
        }

    } else {
        consecutiveWins = 0; // Reset streak on failure
        updateStatsDisplay();
        
        QStringList bad;
        for (const QPoint &p : incorrectOutputs) {
            bad << QString("\u274c Output at (%1, %2) mismatch").arg(p.x()).arg(p.y());
        }
        QMessageBox::information(this, "Not Quite Right", 
                                 QString("<p>Some outputs don't match:</p><p>%1</p>"
                                         "<p><i>Hint: Check the signal flow visualization</i></p>")
                                 .arg(bad.join("<br>")));
    }
}

void MainWindow::onLoadClicked() {
    QString f = QFileDialog::getOpenFileName(this, "Load Level", "", "JSON Files (*.json)");
    if (f.isEmpty()) return;

    QString text;
    QString err;
    if (!readTextFileQt(f, text, err)) {
        QMessageBox::warning(this, "Error", QString("Failed to load level.\n%1\n%2").arg(f, err));
        return;
    }

    if (board.loadFromJsonString(text.toStdString())) drawBoard();
    else QMessageBox::warning(this, "Error", "Failed to parse level JSON.");
}

void MainWindow::onSaveClicked() {
    QString suggested = editorMode ? absoluteLevelPath("levels/custom_level.json") : QString();
    QString f = QFileDialog::getSaveFileName(this, "Save Level", suggested, "JSON Files (*.json)");
    if (f.isEmpty()) return;

    std::ofstream ofs(f.toStdString());
    // Include objective if set
    QJsonObject obj;
    QJsonDocument doc = QJsonDocument::fromJson(QString::fromStdString(board.toJsonString()).toUtf8());
    if (doc.isObject()) obj = doc.object();
    if (!currentObjective.isEmpty()) obj["objective"] = currentObjective;
    if (currentMaxGates >= 0) obj["maxGates"] = currentMaxGates;
    if (currentMaxMoves >= 0) obj["maxMoves"] = currentMaxMoves;
    if (!currentBanned.isEmpty()) {
        QJsonArray arr; for (const auto &b : currentBanned) arr.append(b); obj["banned"] = arr;
    }
    QJsonDocument out(obj);
    ofs << out.toJson().toStdString();

    QMessageBox::information(this, "Saved", "Level saved.");
}

void MainWindow::loadLevel(int index) {
    moveCount = 0;
    if (index < 0 || index >= levelFiles.size())
        return;

    const QString requested = levelFiles[index];
    const QString filePath = isQtResourcePath(requested) ? requested : absoluteLevelPath(requested);

    QString jsonText;
    QString err;
    if (!readTextFileQt(filePath, jsonText, err)) {
        QString errMsg = QString("Failed to load level file.\nAttempted path: %1\n\nApp dir: %2\nCurrent dir: %3\n\nError: %4")
            .arg(filePath)
            .arg(QCoreApplication::applicationDirPath())
            .arg(QDir::currentPath())
            .arg(err);
        QMessageBox::warning(this, "Error", errMsg);
        return;
    }

    // Try to parse objective + tutorial steps if present
    QString qjson = jsonText;
    QJsonParseError jerr;
    QJsonDocument jdoc = QJsonDocument::fromJson(qjson.toUtf8(), &jerr);
    QJsonObject levelObj;
    bool hasLevelObj = false;
    if (jerr.error == QJsonParseError::NoError && jdoc.isObject()) {
        QJsonObject obj = jdoc.object();
        levelObj = obj;
        hasLevelObj = true;
        currentObjective = obj.value("objective").toString();
        currentMaxGates = obj.value("maxGates").toInt(-1);
        currentMaxMoves = obj.value("maxMoves").toInt(-1);
        currentBanned.clear();
        if (obj.contains("banned") && obj.value("banned").isArray()) {
            for (auto v : obj.value("banned").toArray()) currentBanned << v.toString();
        }
    }
    if (currentObjective.isEmpty()) {
        currentObjective = (index < levelDescriptions.size()) ? levelDescriptions[index] : QString("Match the outputs");
    }
    if (objectiveLabel) {
        QString tag = difficultyTag(index);
        objectiveLabel->setText(QString("Level %1 (%2): %3").arg(index + 1).arg(tag).arg(currentObjective));
    }

    board.loadFromJsonString(jsonText.toStdString());
    currentLevel = index;
    lastEval = EvalResult(); // clear old evaluation
    incorrectOutputs.clear();
    undoStack.clear();
    moveCount = 0;
    drawBoard();

    if (hasLevelObj) startTutorialFromJson(levelObj);
    else stopTutorial();

    statusBar()->showMessage(
        QString("Level %1").arg(index + 1)
    );
}

void MainWindow::animateIn(QWidget *w) {
    if (!w) return;
    auto *effect = new QGraphicsOpacityEffect(w);
    w->setGraphicsEffect(effect);
    effect->setOpacity(0.0);

    QPropertyAnimation *anim = new QPropertyAnimation(effect, "opacity", w);
    anim->setDuration(220);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(anim, &QPropertyAnimation::finished, effect, [effect]() {
        effect->deleteLater();
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::setupHelpScreen() {
    helpWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(helpWidget);
    layout->setAlignment(Qt::AlignTop | Qt::AlignHCenter);
    layout->setSpacing(12);

    QLabel *title = new QLabel("HOW TO PLAY", helpWidget);
    title->setStyleSheet("font-size: 28px; font-weight: bold; color: #00C896; margin-bottom: 8px;");
    layout->addWidget(title, 0, Qt::AlignCenter);

    QLabel *body = new QLabel(
        "• Left-click to place the selected component.\n"
        "• Right-click to rotate gates or toggle Inputs.\n"
        "• Use Evaluate to see signal flow; green = on, red = off.\n"
        "• Undo reverts your last placement; Restart clears the current level.\n"
        "• Output cells must match their target value (T:1 or T:0).\n"
        "• Level objectives are shown at the top of the game screen.\n"
        "• Hint gives gentle guidance without the full solution.\n",
        helpWidget);
    body->setWordWrap(true);
    body->setAlignment(Qt::AlignLeft);
    body->setStyleSheet("font-size: 14px; line-height: 1.4;");
    layout->addWidget(body);

    QPushButton *back = new QPushButton("BACK", helpWidget);
    back->setProperty("ghost", true);
    back->setFixedSize(200, 48);
    connect(back, &QPushButton::clicked, this, &MainWindow::showMainMenu);
    layout->addWidget(back, 0, Qt::AlignCenter);

    stackedWidget->addWidget(helpWidget);
}

QString MainWindow::difficultyTag(int idx) const {
    if (idx < 0) return "";
    if (idx < 2) return "Easy";
    if (idx < 4) return "Medium";
    return "Hard";
}

QString MainWindow::absoluteLevelPath(const QString &p) const {
    QFileInfo fi(p);
    if (fi.isAbsolute() && fi.exists()) return fi.absoluteFilePath();

    QString appDir = QCoreApplication::applicationDirPath();
    QString cwd = QDir::currentPath();
    
    // Build candidates in order of priority
    QStringList candidates;
    candidates << QDir(cwd).filePath(p);                    // Current working directory
    candidates << QDir(appDir).filePath(p);                 // Executable directory
    candidates << QDir(appDir + "/..").filePath(p);        // Parent of executable
    candidates << QDir(appDir + "/../..").filePath(p);     // Two levels up
    candidates << QDir(appDir + "/../../..").filePath(p);  // Three levels up (for build dirs)
    
    for (const QString &c : candidates) {
        QFileInfo f(c);
        if (f.exists()) {
            return f.absoluteFilePath();
        }
    }
    
    // Return cwd-relative as fallback
    return QDir(cwd).filePath(p);
}

void MainWindow::onUndoClicked() {
    if (undoStack.isEmpty()) return;
    Action act = undoStack.takeLast();
    if (board.inBounds(act.r, act.c)) {
        board.at(act.r, act.c) = act.before;
        drawBoard();
    }
    if (moveCount > 0) moveCount--;
}

void MainWindow::onRestartClicked() {
    if (currentLevel >= 0) {
        loadLevel(currentLevel);
    }
}

void MainWindow::showWinParticles() {
    // Create animated celebration particles using graphics effects
    for (int i = 0; i < 8; ++i) {
        QLabel *particle = new QLabel("\u2b50", view);
        particle->setStyleSheet("font-size: 24px; background: transparent;");
        particle->setAttribute(Qt::WA_TransparentForMouseEvents);
        
        // Random position around center of view
        int startX = view->width() / 2 + (QRandomGenerator::global()->bounded(200) - 100);
        int startY = view->height() / 2 + (QRandomGenerator::global()->bounded(200) - 100);
        particle->move(startX, startY);
        particle->show();
        
        // Fade out and move animation
        auto *effect = new QGraphicsOpacityEffect(particle);
        particle->setGraphicsEffect(effect);
        
        QPropertyAnimation *fadeAnim = new QPropertyAnimation(effect, "opacity");
        fadeAnim->setDuration(1500);
        fadeAnim->setStartValue(1.0);
        fadeAnim->setEndValue(0.0);
        fadeAnim->setEasingCurve(QEasingCurve::InQuad);
        
        QPropertyAnimation *moveAnim = new QPropertyAnimation(particle, "pos");
        moveAnim->setDuration(1500);
        moveAnim->setStartValue(particle->pos());
        moveAnim->setEndValue(QPoint(startX + (QRandomGenerator::global()->bounded(100) - 50), 
                                       startY - 100 - QRandomGenerator::global()->bounded(100)));
        moveAnim->setEasingCurve(QEasingCurve::OutQuad);
        
        QParallelAnimationGroup *group = new QParallelAnimationGroup(particle);
        group->addAnimation(fadeAnim);
        group->addAnimation(moveAnim);
        
        connect(group, &QParallelAnimationGroup::finished, particle, &QLabel::deleteLater);
        group->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void MainWindow::updateStatsDisplay() {
    if (statsLabel) {
        statsLabel->setText(QString("\u2b50 Stars: %1 | 🌟 Perfect: %2")
                            .arg(totalStars).arg(perfectSolutions));
    }
    if (comboLabel) {
        if (consecutiveWins >= 3) {
            comboLabel->setText(QString("🔥 %1x Streak!").arg(consecutiveWins));
        } else if (consecutiveWins > 0) {
            comboLabel->setText(QString("\u2714 %1 Win%2").arg(consecutiveWins).arg(consecutiveWins > 1 ? "s" : ""));
        } else {
            comboLabel->setText("");
        }
    }
}

QString MainWindow::getAchievementMessage(int stars) {
    if (stars == 3) {
        QStringList perfect = {
            "Flawless Logic!",
            "Master Engineer!",
            "Perfect Circuit!",
            "Boolean Genius!",
            "Logic Wizard!"
        };
        return perfect[QRandomGenerator::global()->bounded(static_cast<int>(perfect.size()))];
    } else if (stars == 2) {
        return "Great Work!";
    } else if (stars == 1) {
        return "Mission Complete!";
    }
    return "";
}

void MainWindow::ensureTutorialOverlay() {
    if (tutorialOverlay) return;
    if (!view || !view->viewport()) return;

    tutorialOverlay = new QWidget(view->viewport());
    tutorialOverlay->setProperty("panel", true);
    tutorialOverlay->setAutoFillBackground(true);

    auto *vl = new QVBoxLayout(tutorialOverlay);
    vl->setContentsMargins(12, 10, 12, 10);
    vl->setSpacing(8);

    tutorialTextLabel = new QLabel(tutorialOverlay);
    tutorialTextLabel->setWordWrap(true);
    tutorialTextLabel->setStyleSheet("font-size: 13px; font-weight: 600;");
    vl->addWidget(tutorialTextLabel);

    auto *hl = new QHBoxLayout();
    hl->setSpacing(8);

    tutorialPrevBtn = new QPushButton("Back", tutorialOverlay);
    tutorialPrevBtn->setProperty("ghost", true);
    connect(tutorialPrevBtn, &QPushButton::clicked, this, [this]() {
        if (!tutorialActive) return;
        tutorialStepIndex = std::max(0, tutorialStepIndex - 1);
        renderTutorialStep();
    });

    tutorialNextBtn = new QPushButton("Next", tutorialOverlay);
    tutorialNextBtn->setProperty("accent", true);
    connect(tutorialNextBtn, &QPushButton::clicked, this, [this]() {
        if (!tutorialActive) return;
        if (tutorialStepIndex + 1 >= tutorialSteps.size()) {
            stopTutorial();
            return;
        }
        tutorialStepIndex++;
        renderTutorialStep();
    });

    tutorialSkipBtn = new QPushButton("Skip", tutorialOverlay);
    tutorialSkipBtn->setProperty("ghost", true);
    connect(tutorialSkipBtn, &QPushButton::clicked, this, [this]() {
        stopTutorial();
    });

    hl->addWidget(tutorialPrevBtn);
    hl->addWidget(tutorialNextBtn);
    hl->addStretch(1);
    hl->addWidget(tutorialSkipBtn);
    vl->addLayout(hl);

    tutorialPulseTimer = new QTimer(tutorialOverlay);
    tutorialPulseTimer->setInterval(350);
    connect(tutorialPulseTimer, &QTimer::timeout, this, [this]() {
        tutorialPulseOn = !tutorialPulseOn;
        if (tutorialHighlight) {
            tutorialHighlight->setOpacity(tutorialPulseOn ? 0.95 : 0.35);
            QPen p = tutorialHighlight->pen();
            p.setWidth(tutorialPulseOn ? 5 : 3);
            tutorialHighlight->setPen(p);
        }
    });
}

void MainWindow::startTutorialFromJson(const QJsonObject &obj) {
    if (!obj.contains("tutorialSteps") || !obj.value("tutorialSteps").isArray()) {
        stopTutorial();
        return;
    }

    tutorialSteps.clear();
    const QJsonArray steps = obj.value("tutorialSteps").toArray();
    for (const auto &v : steps) {
        if (!v.isObject()) continue;
        const QJsonObject s = v.toObject();
        TutorialStep step;
        step.text = s.value("text").toString();

        if (s.contains("r") && s.contains("c")) {
            step.hasCell = true;
            step.r = s.value("r").toInt(-1);
            step.c = s.value("c").toInt(-1);
        } else if (s.contains("cell") && s.value("cell").isObject()) {
            const QJsonObject cell = s.value("cell").toObject();
            step.hasCell = true;
            step.r = cell.value("r").toInt(-1);
            step.c = cell.value("c").toInt(-1);
        }

        if (!step.text.isEmpty()) tutorialSteps.push_back(step);
    }

    if (tutorialSteps.isEmpty()) {
        stopTutorial();
        return;
    }

    tutorialActive = true;
    tutorialStepIndex = 0;
    ensureTutorialOverlay();
    if (tutorialPulseTimer) tutorialPulseTimer->start();
    renderTutorialStep();
}

void MainWindow::stopTutorial() {
    tutorialActive = false;
    tutorialSteps.clear();
    tutorialStepIndex = 0;
    if (tutorialPulseTimer) tutorialPulseTimer->stop();
    if (tutorialOverlay) {
        tutorialOverlay->hide();
    }
    tutorialHighlight = nullptr;
}

void MainWindow::renderTutorialStep() {
    if (!tutorialActive || tutorialSteps.isEmpty()) return;
    ensureTutorialOverlay();
    if (!tutorialOverlay || !tutorialTextLabel) return;

    tutorialOverlay->show();
    const TutorialStep &step = tutorialSteps[tutorialStepIndex];
    tutorialTextLabel->setText(QString("Tutorial (%1/%2): %3")
                                 .arg(tutorialStepIndex + 1)
                                 .arg(tutorialSteps.size())
                                 .arg(step.text));
    if (tutorialPrevBtn) tutorialPrevBtn->setEnabled(tutorialStepIndex > 0);
    if (tutorialNextBtn) tutorialNextBtn->setText((tutorialStepIndex + 1 >= tutorialSteps.size()) ? "Done" : "Next");

    drawBoard();

    if (step.hasCell && board.inBounds(step.r, step.c)) {
        const int x = step.c * cellSize;
        const int y = step.r * cellSize;
        QPen pen(palette.wave, 4);
        pen.setCapStyle(Qt::RoundCap);
        tutorialHighlight = scene->addRect(x + 2, y + 2, cellSize - 4, cellSize - 4, pen, QBrush(Qt::transparent));
        tutorialHighlight->setZValue(999);
        tutorialHighlight->setOpacity(0.9);
    } else {
        tutorialHighlight = nullptr;
    }
}