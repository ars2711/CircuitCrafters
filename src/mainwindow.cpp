#include "mainwindow.h"
#include <QTimer>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QKeySequence>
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
#include <QFormLayout>
#include <QProgressBar>
#include <QScrollArea>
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
#include <QDesktopServices>
#include <QUrl>
#include <QHash>
#include <algorithm>
#include <QSvgRenderer>
#include <QGraphicsDropShadowEffect>
#include <QRegularExpression>

#include <functional>

using namespace std;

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

static QString tweakColor(const QString &hex, int deltaLightness) {
    QColor c(hex);
    if (!c.isValid()) return hex;
    int h = 0, s = 0, l = 0, a = 0;
    c.getHsl(&h, &s, &l, &a);
    l = clamp(l + deltaLightness, 0, 255);
    c.setHsl(h, s, l, a);
    return c.name(QColor::HexRgb);
}

static QString buildTheme(bool dark, const QString &accentIn, QString &bgOut) {
    const QString bg          = dark ? "#0f1115" : "#f7f9fc";
    const QString panel       = dark ? "#151a20" : "#eef2f8";
    const QString btn         = dark ? "#1f252d" : "#ffffff";
    const QString btnBorder   = dark ? "#2c333d" : "#d4d9e1";
    const QString btnHover    = dark ? "#29323d" : "#e9eef5";
    const QString btnPressed  = dark ? "#1a2028" : "#dbe2ec";
    const QString disabledBg  = dark ? "#1a1f27" : "#e5e8ed";
    const QString disabledTxt = dark ? "#5f6877" : "#8a93a0";
    const QString text        = dark ? "#e6edf3" : "#1e2430";
    const QString mutedText   = dark ? "#a9b4c3" : "#4b5563";
    const QString accent      = accentIn.isEmpty() ? "#00c896" : accentIn;
    const QString accentHover = tweakColor(accent, dark ? +22 : -10);
    const QString accentPress = tweakColor(accent, dark ? -22 : -28);
    const QString textOnAccent= dark ? "#0b1014" : "#0b1014";

    bgOut = bg;

    return QString(R"(
QWidget { background-color:%1; color:%2; font-family:'Segoe UI'; }
QLabel { color:%2; }
QLabel[muted="true"] { color:%14; }

QToolButton {
    background-color:%3;
    border:1px solid %4;
    border-radius:10px;
    padding:6px 10px;
    color:%2;
    font-weight:800;
}
QToolButton:hover { background-color:%5; border-color:%5; }
QToolButton:pressed { background-color:%6; }

QGroupBox {
    border:1px solid %4;
    border-radius:14px;
    margin-top:16px;
    padding:10px;
    background-color:%13;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 12px;
    padding: 0 6px;
    color:%9;
    font-weight:900;
}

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

QPushButton[iconOnly="true"] {
    padding:10px;
    text-align:center;
}

QWidget[panel="true"] { background-color:%13; }
QGraphicsView { background:%1; border:none; }
QScrollArea { background-color:%1; border:none; }
QScrollArea > QWidget > QWidget { background-color:%1; }
QFrame { background-color:%1; }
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
        .arg(panel)
        .arg(mutedText);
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

    loadPreferences();
    loadProfile();

    // Main container
    stackedWidget = new QStackedWidget(this);
    setCentralWidget(stackedWidget);

    loadAvailableLevels();

    // Setup screens
    setupLoadingScreen();
    setupStoryScreen();
    setupStartScreen();
    setupLevelSelectScreen();
    setupShopScreen();
    setupGameScreen();
    setupSettingsScreen(); // New
    setupHelpScreen();
    setupCreditsScreen();
    applyTheme();

    // Keyboard shortcuts
    auto isGameActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == gameScreenWidget;
    };

    auto isHelpActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == helpWidget;
    };

    auto isSettingsActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == settingsWidget;
    };

    auto isLevelSelectActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == levelSelectWidget;
    };

    auto isStartActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == startScreenWidget;
    };

    auto isShopActive = [this]() {
        return stackedWidget && stackedWidget->currentWidget() == shopWidget;
    };

    auto makeAction = [this](const QString &name, const QKeySequence &seq, const function<void()> &fn) {
        QAction *a = new QAction(name, this);
        a->setShortcut(seq);
        a->setShortcutContext(Qt::ApplicationShortcut);
        connect(a, &QAction::triggered, this, fn);
        addAction(a);
    };

    makeAction("Undo", QKeySequence::Undo, [this, isGameActive]() {
        if (!isGameActive()) return;
        onUndoClicked();
    });

    makeAction("Redo", QKeySequence::Redo, [this, isGameActive]() {
        if (!isGameActive()) return;
        onRedoClicked();
    });

    makeAction("Save", QKeySequence::Save, [this, isGameActive]() {
        if (!isGameActive()) return;
        onSaveClicked();
    });

    makeAction("Open", QKeySequence::Open, [this, isGameActive]() {
        if (!isGameActive()) return;
        onLoadClicked();
    });

    makeAction("Restart", QKeySequence(QStringLiteral("Ctrl+R")), [this, isGameActive]() {
        if (!isGameActive()) return;
        onRestartClicked();
    });

    makeAction("Evaluate", QKeySequence(Qt::Key_Space), [this, isGameActive]() {
        if (!isGameActive()) return;
        onEvaluateClicked();
    });

    makeAction("Help", QKeySequence::HelpContents, [this]() {
        showHelpFrom(stackedWidget ? stackedWidget->currentWidget() : nullptr);
    });

    makeAction("Toggle Palette", QKeySequence(Qt::Key_Tab), [this, isGameActive]() {
        if (!isGameActive()) return;
        toggleSidebarCollapsed();
    });

    makeAction("Back", QKeySequence(Qt::Key_Escape), [this, isHelpActive, isSettingsActive, isGameActive, isLevelSelectActive, isStartActive, isShopActive]() {
        if (isHelpActive()) {
            QWidget *ret = lastScreenBeforeHelp;
            lastScreenBeforeHelp = nullptr;
            if (ret) {
                stackedWidget->setCurrentWidget(ret);
                if (animationsEnabled) animateIn(ret);
            } else {
                showMainMenu();
            }
            return;
        }
        if (isSettingsActive()) {
            showMainMenu();
            return;
        }
        if (isGameActive()) {
            showMainMenu();
            return;
        }
        if (isLevelSelectActive()) {
            showMainMenu();
            return;
        }
        if (isShopActive()) {
            showMainMenu();
            return;
        }
        if (isStartActive()) {
            return;
        }
        showMainMenu();
    });

    // Audio setup
    placeSound.setSource(QUrl("qrc:/sounds/place.wav"));
    winSound.setSource(QUrl("qrc:/sounds/win.wav"));
    uiClickSound.setSource(QUrl("qrc:/sounds/place.wav"));
    placeSound.setVolume(0.5f);
    winSound.setVolume(0.7f);
    uiClickSound.setVolume(0.35f);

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

    // Show loading screen
    stackedWidget->setCurrentWidget(loadingWidget);
    if (animationsEnabled) animateIn(loadingWidget);
    QTimer::singleShot(900, this, [this]() {
        showStoryIntro();
    });
}

MainWindow::~MainWindow() {}

void MainWindow::setupLoadingScreen() {
    loadingWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(loadingWidget);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(14);

    QLabel *title = new QLabel("CIRCUIT CRAFTERS", loadingWidget);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 44px; font-weight: 950;");
    layout->addWidget(title);

    QLabel *tag = new QLabel("Booting station systems…", loadingWidget);
    tag->setAlignment(Qt::AlignCenter);
    tag->setProperty("muted", true);
    tag->setStyleSheet("font-size: 14px;");
    layout->addWidget(tag);

    QProgressBar *bar = new QProgressBar(loadingWidget);
    bar->setRange(0, 0); // indeterminate
    bar->setFixedWidth(360);
    bar->setTextVisible(false);
    layout->addWidget(bar, 0, Qt::AlignCenter);

    QLabel *hint = new QLabel("Tip: Press F1 anytime for controls.", loadingWidget);
    hint->setAlignment(Qt::AlignCenter);
    hint->setProperty("muted", true);
    hint->setStyleSheet("font-size: 12px; margin-top: 8px;");
    layout->addWidget(hint);

    stackedWidget->addWidget(loadingWidget);
}

void MainWindow::setupStoryScreen() {
    storyWidget = new QWidget(this);
    QVBoxLayout *root = new QVBoxLayout(storyWidget);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(12);

    QLabel *title = new QLabel("PROLOGUE", storyWidget);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: 950; letter-spacing: 2px;");
    root->addWidget(title);

    QLabel *subtitle = new QLabel("A station. A signal. A choice.", storyWidget);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setProperty("muted", true);
    subtitle->setStyleSheet("font-size: 13px;");
    root->addWidget(subtitle);

    QFrame *card = new QFrame(storyWidget);
    card->setProperty("panel", true);
    QVBoxLayout *cardLay = new QVBoxLayout(card);
    cardLay->setContentsMargins(16, 16, 16, 16);
    cardLay->setSpacing(10);

    storyTextLabel = new QLabel(card);
    storyTextLabel->setWordWrap(true);
    storyTextLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    storyTextLabel->setStyleSheet("font-size: 16px; font-weight: 650; line-height: 1.35;");
    cardLay->addWidget(storyTextLabel, 1);

    root->addWidget(card, 1);

    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->setSpacing(10);

    storySkipBtn = new QPushButton("SKIP", storyWidget);
    storySkipBtn->setProperty("ghost", true);
    connect(storySkipBtn, &QPushButton::clicked, this, [this]() { showMainMenu(); });
    btnRow->addWidget(storySkipBtn);

    btnRow->addStretch();

    storyNextBtn = new QPushButton("CONTINUE", storyWidget);
    storyNextBtn->setProperty("accent", true);
    connect(storyNextBtn, &QPushButton::clicked, this, [this]() { showMainMenu(); });
    btnRow->addWidget(storyNextBtn);

    root->addLayout(btnRow);

    storyTypeTimer = new QTimer(this);
    storyTypeTimer->setInterval(14);
    connect(storyTypeTimer, &QTimer::timeout, this, [this]() {
        if (!storyTextLabel) return;
        if (storyTypePos >= storyFullText.size()) {
            storyTypeTimer->stop();
            if (storyNextBtn) storyNextBtn->setEnabled(true);
            return;
        }
        storyTypePos++;
        storyTextLabel->setText(storyFullText.left(storyTypePos));
    });

    // Story logs
    storyUnlocks.clear();
    storyUnlocks << "Log 0: Station Lumen boots. The lights flicker. The grid awaits your touch.";
    storyUnlocks << "Log 1: Ayan's signature found in the wiring: A.R.S. — 'Always Rewire Safely'.";
    storyUnlocks << "Log 2: A hidden channel hums with Musavir's call sign: Echo-7.";
    storyUnlocks << "Log 3: Two operators whisper across the bus: Ayan and Musavir coordinated the grid.";
    storyUnlocks << "Log 4: Sir Jaudat's stern note in the margin: 'Logic is law. Chaos is execution failure.'";
    storyUnlocks << "Log 5: The timeline map redraws itself. Old routes return — scarred but usable.";
    storyUnlocks << "Log 6: A maintenance drone left by Ayan repeats: 'Truth is a circuit. Lies short it.'";
    storyUnlocks << "Log 7: Musavir's coolant routing stutters. Something is timing the failures.";
    storyUnlocks << "Log 8: A door opens on an empty hallway. Sir Jaudat's lights refuse to follow you.";
    storyUnlocks << "Log 9: A forgotten terminal pings. The sender ID is… yours. But when?";
    storyUnlocks << "Log 10: The core speaks in boolean. It only knows 0, 1, and fear.";
    storyUnlocks << "Log 11: A second signal mirrors your inputs. Ayan warned: 'Trust no shadow.'";
    storyUnlocks << "Log 12: Sir Jaudat's final rule: perfection buys time; mistakes compound.";
    storyUnlocks << "Log 13: The emergency archive: 'LUMEN / BLACKOUT'. All three names are redacted.";
    storyUnlocks << "Log 14: Crew manifest restored: Ayan (Engineer), Musavir (Operator), Sir Jaudat (?)";
    storyUnlocks << "Log 15: The grid stabilizes. Musavir's ghost message: 'It wasn't enough.'";
    storyUnlocks << "Log 16: A checksum fails. The system asks: 'Do you want the truth about them?'";
    storyUnlocks << "Log 17: You find Ayan's blueprint: 'Circuit Crafters — Prototype v0'.";
    storyUnlocks << "Log 18: Shadow routes light up. Sir Jaudat's hidden paths reveal themselves.";
    storyUnlocks << "Log 19: A voice note plays. Musavir's last words: 'Solve it. Then forget us.'";  
    storyUnlocks << "Log 20: The map extends beyond the station. The game isn't done with you.";

    stackedWidget->addWidget(storyWidget);
}

void MainWindow::showStoryIntro() {
    if (!storyWidget) {
        showMainMenu();
        return;
    }

    storyFullText =
        "[SYSTEM] Boot sequence complete.\n\n"
        "You are the last circuit-crafter aboard Station Lumen.\n"
        "The station's logic core is corrupted — outputs lie, inputs contradict, and the map has been erased.\n\n"
        "Rebuild the truth. One level at a time.\n"
        "Each solved circuit restores a piece of the station — and a secret it tried to hide.";

    storyTypePos = 0;
    if (storyTextLabel) storyTextLabel->clear();
    if (storyNextBtn) storyNextBtn->setEnabled(false);

    stackedWidget->setCurrentWidget(storyWidget);
    if (animationsEnabled) animateIn(storyWidget);
    if (soundsEnabled) uiClickSound.play();
    if (storyTypeTimer) storyTypeTimer->start();
}

void MainWindow::setupStartScreen() {
    startScreenWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(startScreenWidget);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(16);

    // Title
    titleLabel = new QLabel("CIRCUIT CRAFTERS", startScreenWidget);
    titleLabel->setStyleSheet(QString("font-size: 52px; font-weight: 900; color: %1; margin-bottom: 14px;").arg(accentColor));
    titleLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(titleLabel);

    // Subtitle
    QLabel *subtitle = new QLabel("Build Logic, Master Circuits", startScreenWidget);
    subtitle->setProperty("muted", true);
    subtitle->setStyleSheet("font-size: 16px; margin-bottom: 30px;");
    subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(subtitle);

    playButton = new QPushButton("START", startScreenWidget);
    playButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    playButton->setIconSize(QSize(32, 32));
    playButton->setFixedSize(240, 70);
    playButton->setProperty("accent", true);
    playButton->setStyleSheet("font-size: 26px; border-radius: 16px; font-weight: 900;");
    playButton->setToolTip("Begin your journey on Station Lumen’s timeline map");
    connect(playButton, &QPushButton::clicked, this, &MainWindow::showLevelSelect);
    layout->addWidget(playButton, 0, Qt::AlignCenter);

    // Secondary buttons in horizontal layout
    QHBoxLayout *secondaryLayout = new QHBoxLayout();
    secondaryLayout->setSpacing(12);

    QPushButton *editorBtn = new QPushButton("Editor", startScreenWidget);
    editorBtn->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
    editorBtn->setFixedSize(110, 48);
    editorBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    editorBtn->setToolTip("Create and test your own custom circuits (no constraints)");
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

    QPushButton *helpBtn = new QPushButton("Help / Story", startScreenWidget);
    helpBtn->setIcon(style()->standardIcon(QStyle::SP_DialogHelpButton));
    helpBtn->setFixedSize(110, 48);
    helpBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    helpBtn->setToolTip("Learn the controls, progression, and Station Lumen’s story");
    connect(helpBtn, &QPushButton::clicked, this, &MainWindow::showHelp);
    secondaryLayout->addWidget(helpBtn);

    QPushButton *creditsBtn = new QPushButton("Credits", startScreenWidget);
    creditsBtn->setIcon(style()->standardIcon(QStyle::SP_MessageBoxInformation));
    creditsBtn->setFixedSize(110, 48);
    creditsBtn->setStyleSheet("font-size: 15px; border-radius: 10px;");
    connect(creditsBtn, &QPushButton::clicked, this, &MainWindow::showCredits);
    secondaryLayout->addWidget(creditsBtn);

    settingsButton = new QPushButton("Settings", startScreenWidget);
    settingsButton->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon)); // Placeholder for settings
    settingsButton->setFixedSize(110, 48);
    settingsButton->setStyleSheet("font-size: 15px; border-radius: 10px;");
    settingsButton->setToolTip("Configure theme, sounds, animations, and player name");
    connect(settingsButton, &QPushButton::clicked, this, &MainWindow::showSettings);
    secondaryLayout->addWidget(settingsButton);

    layout->addLayout(secondaryLayout);

    stackedWidget->addWidget(startScreenWidget);
}

void MainWindow::setupSettingsScreen() {
    settingsWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(settingsWidget);
    layout->setAlignment(Qt::AlignTop);
    layout->setSpacing(18);
    layout->setContentsMargins(20, 20, 20, 20);

    QLabel *title = new QLabel("SETTINGS", settingsWidget);
    title->setStyleSheet("font-size: 32px; font-weight: bold; color: #00C896;");
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title, 0, Qt::AlignCenter);

    QLabel *subtitle = new QLabel("Adjust your preferences", settingsWidget);
    subtitle->setProperty("muted", true);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet("font-size: 13px; margin-bottom: 10px;");
    layout->addWidget(subtitle, 0, Qt::AlignCenter);

    // Scrollable content
    QScrollArea *scroll = new QScrollArea(settingsWidget);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QWidget *scrollContent = new QWidget(scroll);
    QVBoxLayout *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setSpacing(16);

    QGroupBox *prefs = new QGroupBox("Display Settings", scrollContent);
    prefs->setProperty("panel", true);
    QFormLayout *form = new QFormLayout(prefs);

    // Theme
    QComboBox *themeCombo = new QComboBox(prefs);
    themeCombo->addItem("Dark", true);
    themeCombo->addItem("Light", false);
    themeCombo->setCurrentIndex(darkMode ? 0 : 1);
    connect(themeCombo, &QComboBox::currentIndexChanged, this, [this, themeCombo]() {
        darkMode = themeCombo->currentData().toBool();
        applyTheme();
        savePreferences();
    });
    form->addRow("Theme", themeCombo);

    // Toggles
    QCheckBox *soundCheck = new QCheckBox("Enable sounds", prefs);
    soundCheck->setChecked(soundsEnabled);
    connect(soundCheck, &QCheckBox::toggled, this, [this](bool v) {
        soundsEnabled = v;
        savePreferences();
    });
    form->addRow("", soundCheck);

    QCheckBox *animCheck = new QCheckBox("Enable animations", prefs);
    animCheck->setChecked(animationsEnabled);
    connect(animCheck, &QCheckBox::toggled, this, [this](bool v) {
        animationsEnabled = v;
        savePreferences();
    });
    form->addRow("", animCheck);

    prefs->setLayout(form);
    scrollLayout->addWidget(prefs);

    scrollLayout->addStretch();
    scroll->setWidget(scrollContent);
    layout->addWidget(scroll, 1);

    // Back Button
    QPushButton *backBtn = new QPushButton("BACK", settingsWidget);
    backBtn->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    backBtn->setFixedSize(200, 50);
    backBtn->setProperty("ghost", true);
    backBtn->setStyleSheet("font-size: 16px; border-radius: 10px; margin-top: 10px;");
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
    mainLayout->setContentsMargins(14, 14, 14, 14);

    // Top row: back + title + coins + shop
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(10);

    QPushButton *backTop = new QPushButton("Back", levelSelectWidget);
    backTop->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    backTop->setProperty("ghost", true);
    connect(backTop, &QPushButton::clicked, this, &MainWindow::showMainMenu);
    topRow->addWidget(backTop);

    QLabel *title = new QLabel("LEVEL SELECT", levelSelectWidget);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet("font-size: 22px; font-weight: 950; letter-spacing: 1px;");
    topRow->addWidget(title, 1);

    mainLayout->addLayout(topRow);

    // Timeline container (single scrolling path with nodes)
    timelineContainer = new QWidget(levelSelectWidget);
    timelineLayout = new QHBoxLayout(timelineContainer);
    timelineLayout->setContentsMargins(12, 10, 12, 10);
    timelineLayout->setSpacing(10);
    timelineLayout->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // Grid layout (unused)
    levelGridLayout = nullptr;

    timelineScroll = new QScrollArea(levelSelectWidget);
    timelineScroll->setWidgetResizable(true);
    timelineScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    timelineScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    timelineScroll->setFrameShape(QFrame::NoFrame);
    timelineScroll->setWidget(timelineContainer);
    timelineScroll->setMinimumHeight(220);
    mainLayout->addWidget(timelineScroll, 1);

    levelHintLabel = new QLabel("Select a level");
    levelHintLabel->setAlignment(Qt::AlignCenter);
    levelHintLabel->setProperty("muted", true);
    levelHintLabel->setStyleSheet("font-size: 14px; margin-top: 8px;");
    mainLayout->addWidget(levelHintLabel, 0, Qt::AlignCenter);

    rebuildLevelGrid();
    stackedWidget->addWidget(levelSelectWidget);
}

void MainWindow::setupShopScreen() {
    // Shop has been removed - this is just a placeholder
    shopWidget = new QWidget(this);
    stackedWidget->addWidget(shopWidget);
}

void MainWindow::setupGameScreen() {
    gameScreenWidget = new QWidget(this);
    gameScreenWidget->installEventFilter(this);
    QHBoxLayout *mainLayout = new QHBoxLayout(gameScreenWidget);
    mainLayout->setContentsMargins(12, 12, 12, 12);
    mainLayout->setSpacing(12);

    // Sidebar
    sidebarWidget = new QWidget(gameScreenWidget);
    sidebarWidget->setProperty("panel", true);
    sidebarWidget->setMinimumWidth(sidebarExpandedWidth);
    sidebarWidget->setMaximumWidth(sidebarExpandedWidth);
    QVBoxLayout *sidebarOuter = new QVBoxLayout(sidebarWidget);
    sidebarOuter->setContentsMargins(10, 10, 10, 10);
    sidebarOuter->setSpacing(0);

    // Scrollable sidebar
    QScrollArea *sideScroll = new QScrollArea(sidebarWidget);
    sideScroll->setWidgetResizable(true);
    sideScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    sideScroll->setFrameShape(QFrame::NoFrame);

    QWidget *sideContent = new QWidget(sideScroll);
    sideContent->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    QVBoxLayout *sideLayout = new QVBoxLayout(sideContent);
    sideLayout->setContentsMargins(2, 2, 2, 2);
    sideLayout->setSpacing(10);
    sideLayout->setAlignment(Qt::AlignTop);

    paletteTitleLabel = new QLabel("PALETTE", sideContent);
    paletteTitleLabel->setStyleSheet("font-size: 16px; font-weight: 900; margin-bottom: 2px;");
    sideLayout->addWidget(paletteTitleLabel);

    paletteHintLabel = new QLabel("Toggle palette: Tab", sideContent);
    paletteHintLabel->setProperty("muted", true);
    paletteHintLabel->setStyleSheet("font-size: 11px; margin-bottom: 6px;");
    sideLayout->addWidget(paletteHintLabel);

    auto makeToolBtn = [&](const QString &text, const QIcon &icon, bool accentBtn) {
        auto *btn = new QPushButton(text, sideContent);
        btn->setProperty("fullText", text);
        btn->setIcon(icon);
        btn->setIconSize(QSize(22, 22));
        btn->setProperty("accent", accentBtn);
        return btn;
    };

    auto compIcon = [&](CompType t) {
        const QString res = spritePathForType(t);
        if (res.isEmpty()) return QIcon();
        return QIcon(renderSvgSprite(res, 28));
    };

    auto addComponent = [&](const QString &name, CompType type) {
        QPushButton *btn = makeToolBtn(name, compIcon(type), false);
        connect(btn, &QPushButton::clicked, [this, type]() {
            selectedType = type;
            statusBar()->showMessage("Selected: " + compTypeToString(type));
            if (soundsEnabled) uiClickSound.play();
        });
        componentButtons.append(btn);
        return btn;
    };

    auto addAction = [&](const QString &name, const QIcon &icon, const function<void()> &fn) {
        QPushButton *btn = makeToolBtn(name, icon, false);
        btn->setProperty("ghost", true);
        connect(btn, &QPushButton::clicked, this, [this, fn]() {
            if (soundsEnabled) uiClickSound.play();
            fn();
        });
        actionButtons.append(btn);
        return btn;
    };

    componentsBox = new QGroupBox("Components", sideContent);
    QVBoxLayout *componentsLayout = new QVBoxLayout(componentsBox);

    auto addCollapsibleSection = [&](const QString &title) -> QVBoxLayout* {
        QToolButton *hdr = new QToolButton(componentsBox);
        hdr->setText(title);
        hdr->setCheckable(true);
        hdr->setChecked(true);
        hdr->setArrowType(Qt::DownArrow);
        hdr->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        hdr->setAutoRaise(true);

        QWidget *content = new QWidget(componentsBox);
        QVBoxLayout *vl = new QVBoxLayout(content);
        vl->setContentsMargins(14, 2, 0, 8);
        vl->setSpacing(8);

        connect(hdr, &QToolButton::toggled, this, [hdr, content](bool on) {
            content->setVisible(on);
            hdr->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
        });

        componentsLayout->addWidget(hdr);
        componentsLayout->addWidget(content);
        return vl;
    };

    QVBoxLayout *basics = addCollapsibleSection("Basics");
    basics->addWidget(addComponent("Wire", CompType::Wire));
    basics->addWidget(addComponent("Input", CompType::Input));
    basics->addWidget(addComponent("Output", CompType::Output));

    QVBoxLayout *gates = addCollapsibleSection("Gates");
    gates->addWidget(addComponent("AND Gate", CompType::AND));
    gates->addWidget(addComponent("OR Gate", CompType::OR));
    gates->addWidget(addComponent("NOT Gate", CompType::NOT));
    gates->addWidget(addComponent("XOR Gate", CompType::XOR));

    QVBoxLayout *tools = addCollapsibleSection("Tools");
    tools->addWidget(addComponent("Delete", CompType::Empty));

    sideLayout->addWidget(componentsBox);

    actionsBox = new QGroupBox("Actions", sideContent);
    QVBoxLayout *actionsLayout = new QVBoxLayout(actionsBox);
    restartBtn = addAction("Restart (Ctrl+R)", style()->standardIcon(QStyle::SP_BrowserReload), [this]() { onRestartClicked(); });
    actionsLayout->addWidget(restartBtn);
    actionsLayout->addWidget(addAction("Load (Ctrl+O)", style()->standardIcon(QStyle::SP_DialogOpenButton), [this]() { onLoadClicked(); }));
    actionsLayout->addWidget(addAction("Save (Ctrl+S)", style()->standardIcon(QStyle::SP_DialogSaveButton), [this]() { onSaveClicked(); }));
    sideLayout->addWidget(actionsBox);

    evalBox = new QGroupBox("Evaluate", sideContent);
    QVBoxLayout *evalLayout = new QVBoxLayout(evalBox);

    QLabel *evalHint = new QLabel("Evaluate: Space", evalBox);
    evalHint->setProperty("muted", true);
    evalHint->setStyleSheet("font-size: 12px; font-weight: 650;");
    evalLayout->addWidget(evalHint);

    // Sidebar Evaluate button
    QPushButton *evalBtnSide = makeToolBtn("RUN CIRCUIT", style()->standardIcon(QStyle::SP_MediaPlay), true);
    evalBtnSide->setStyleSheet("text-align: left; font-weight: 900; color: #ffffff; background-color: #00c896; border: 1px solid #00a075;");
    connect(evalBtnSide, &QPushButton::clicked, this, [this]() {
        if (soundsEnabled) uiClickSound.play();
        onEvaluateClicked();
    });
    actionButtons.append(evalBtnSide);
    evalLayout->addWidget(evalBtnSide);

    QPushButton *hintBtn = makeToolBtn("Hint", style()->standardIcon(QStyle::SP_MessageBoxInformation), false);
    hintBtn->setProperty("ghost", true);
    connect(hintBtn, &QPushButton::clicked, this, [this]() {
        if (soundsEnabled) uiClickSound.play();

        // Show hint for current level
        QString hint;
        QString desc = (currentLevel >= 0 && currentLevel < levelDescriptions.size()) ? levelDescriptions[currentLevel] : QString();
        if (!desc.isEmpty()) {
            hint = desc;
        } else {
            hint = "Focus on matching outputs; check gate orientation.";
        }
        QMessageBox::information(this, "Hint", hint);
    });
    actionButtons.append(hintBtn);
    evalLayout->addWidget(hintBtn);

    QPushButton *helpBtn = makeToolBtn("Help / Controls (F1)", style()->standardIcon(QStyle::SP_DialogHelpButton), false);
    helpBtn->setProperty("ghost", true);
    connect(helpBtn, &QPushButton::clicked, this, [this]() { showHelpFrom(gameScreenWidget); });
    actionButtons.append(helpBtn);
    evalLayout->addWidget(helpBtn);

    sideLayout->addWidget(evalBox);

    sideScroll->setWidget(sideContent);
    sidebarOuter->addWidget(sideScroll);

    mainLayout->addWidget(sidebarWidget);

    // Game View
    scene = new QGraphicsScene(this);
    view = new QGraphicsView(scene);
    view->setRenderHint(QPainter::Antialiasing);
    view->setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    view->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    view->viewport()->installEventFilter(this);
    
    // Right side: objective + board
    QVBoxLayout *boardLayout = new QVBoxLayout();
    boardLayout->setContentsMargins(0, 0, 0, 0);
    boardLayout->setSpacing(8);
    QHBoxLayout *topBar = new QHBoxLayout();

    topBackBtn = new QToolButton(gameScreenWidget);
    topBackBtn->setAutoRaise(true);
    topBackBtn->setText("\u2190");
    topBackBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    topBackBtn->setToolTip("Back to Levels (Esc)");
    connect(topBackBtn, &QToolButton::clicked, this, [this]() {
        if (soundsEnabled) uiClickSound.play();
        showLevelSelect();
    });

    topUndoBtn = new QToolButton(gameScreenWidget);
    topUndoBtn->setAutoRaise(true);
    topUndoBtn->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    topUndoBtn->setToolTip("Undo (Ctrl+Z)");
    connect(topUndoBtn, &QToolButton::clicked, this, [this]() { onUndoClicked(); });

    topRedoBtn = new QToolButton(gameScreenWidget);
    topRedoBtn->setAutoRaise(true);
    topRedoBtn->setIcon(style()->standardIcon(QStyle::SP_ArrowForward));
    topRedoBtn->setToolTip("Redo (Ctrl+Y)");
    connect(topRedoBtn, &QToolButton::clicked, this, [this]() { onRedoClicked(); });

    objectiveLabel = new QLabel("Objective will appear here.");
    objectiveLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    objectiveLabel->setStyleSheet("font-size: 13px; font-weight: 650; margin: 0;");

    topHelpBtn = new QToolButton(gameScreenWidget);
    topHelpBtn->setAutoRaise(true);
    topHelpBtn->setText("?");
    topHelpBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    topHelpBtn->setToolTip("Help / Controls (F1)");
    connect(topHelpBtn, &QToolButton::clicked, this, [this]() { showHelpFrom(gameScreenWidget); });

    topMenuBtn = new QToolButton(gameScreenWidget);
    topMenuBtn->setAutoRaise(true);
    topMenuBtn->setText("\u2261");
    topMenuBtn->setToolButtonStyle(Qt::ToolButtonTextOnly);
    topMenuBtn->setToolTip("Menu (more options)");
    connect(topMenuBtn, &QToolButton::clicked, this, &MainWindow::openInGameMenu);

    topBar->addWidget(topBackBtn);
    topBar->addWidget(topUndoBtn);
    topBar->addWidget(topRedoBtn);
    topBar->addSpacing(6);
    topBar->addWidget(objectiveLabel, 1);
    topBar->addWidget(topHelpBtn);
    topBar->addWidget(topMenuBtn);
    boardLayout->addLayout(topBar);

    // Stats and combo display
    QHBoxLayout *statsLayout = new QHBoxLayout();
    statsLabel = new QLabel("Stars: 0 | Perfect: 0");
    statsLabel->setProperty("muted", true);
    statsLabel->setStyleSheet("font-size: 12px;");
    statsLayout->addWidget(statsLabel);
    
    comboLabel = new QLabel("");
    comboLabel->setStyleSheet("font-size: 12px; font-weight: bold; color: #00C896;");
    comboLabel->setAlignment(Qt::AlignRight);
    statsLayout->addWidget(comboLabel);
    boardLayout->addLayout(statsLayout);

    boardLayout->addWidget(view);

    mainLayout->addLayout(boardLayout, 1);

    stackedWidget->addWidget(gameScreenWidget);

    // Floating Evaluate button
    evalFabBtn = new QToolButton(gameScreenWidget);
    evalFabBtn->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    evalFabBtn->setIconSize(QSize(28, 28));
    evalFabBtn->setToolTip("Evaluate (Space)");
    evalFabBtn->setProperty("accent", true);
    evalFabBtn->setAutoRaise(false);
    evalFabBtn->setFixedSize(56, 56);
    evalFabBtn->setStyleSheet("border-radius: 28px; font-weight: 900;");
    evalFabBtn->raise();
    connect(evalFabBtn, &QToolButton::clicked, this, [this]() {
        if (soundsEnabled) uiClickSound.play();
        onEvaluateClicked();
    });

    // Initial FAB placement
    {
        const int margin = 18;
        const int x = gameScreenWidget->width() - evalFabBtn->width() - margin;
        const int y = gameScreenWidget->height() - evalFabBtn->height() - margin;
        evalFabBtn->move(qMax(margin, x), qMax(margin, y));
        evalFabBtn->raise();
    }

    // Initialize sidebar state
    sidebarCollapsed = false;
    applySidebarState(false);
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

void MainWindow::showShop() {
    // Shop removed - just go to main menu
    showMainMenu();
}

void MainWindow::updateCoinsUi() {
    // Coins/shop system removed - nothing to update
}

void MainWindow::showHelp() {
    showHelpFrom(stackedWidget ? stackedWidget->currentWidget() : nullptr);
}

void MainWindow::showHelpFrom(QWidget *returnTo) {
    lastScreenBeforeHelp = returnTo;
    stackedWidget->setCurrentWidget(helpWidget);
    if (animationsEnabled) animateIn(helpWidget);
    if (soundsEnabled) uiClickSound.play();
}

void MainWindow::loadPreferences() {
    QSettings s;
    darkMode = s.value("ui/darkMode", true).toBool();
    animationsEnabled = s.value("ui/animations", true).toBool();
    soundsEnabled = s.value("ui/sounds", true).toBool();
}

void MainWindow::savePreferences() {
    QSettings s;
    s.setValue("ui/darkMode", darkMode);
    s.setValue("ui/animations", animationsEnabled);
    s.setValue("ui/sounds", soundsEnabled);
}

void MainWindow::loadProfile() {
    QString err;
    PlayerProfile p;
    if (!ProfileStore::load(p, &err)) {
        statusBar()->showMessage(QString("Profile load failed: %1").arg(err));
        return;
    }
    profile = p;
}

void MainWindow::saveProfile() {
    QString err;
    if (!ProfileStore::save(profile, &err)) {
        statusBar()->showMessage(QString("Profile save failed: %1").arg(err));
    }
}

QString MainWindow::levelIdForIndex(int idx) const {
    if (idx < 0 || idx >= levelFiles.size()) return QString();
    return QFileInfo(levelFiles[idx]).baseName();
}

int MainWindow::countPlacedGates() const {
    int gateCount = 0;
    for (int r=0; r<board.rows(); ++r) for (int c=0; c<board.cols(); ++c) {
        const Comp &cp = board.at(r,c);
        if (cp.type == CompType::AND || cp.type == CompType::OR || cp.type == CompType::NOT || cp.type == CompType::XOR) gateCount++;
    }
    return gateCount;
}

void MainWindow::applySidebarState(bool animate) {
    if (!sidebarWidget) return;

    const int w = sidebarCollapsed ? sidebarCollapsedWidth : sidebarExpandedWidth;

    auto applyButtonState = [&](QPushButton *btn) {
        if (!btn) return;
        const QString full = btn->property("fullText").toString();
        if (!full.isEmpty()) {
            btn->setText(sidebarCollapsed ? QString() : full);
            btn->setToolTip(full);
        }
        btn->setIconSize(QSize(22, 22));
        btn->setMinimumHeight(sidebarCollapsed ? 44 : 0);

        btn->setProperty("iconOnly", sidebarCollapsed);
        btn->style()->unpolish(btn);
        btn->style()->polish(btn);
        btn->update();
    };

    for (auto *b : componentButtons) applyButtonState(b);
    for (auto *b : actionButtons) applyButtonState(b);

    if (paletteTitleLabel) paletteTitleLabel->setVisible(!sidebarCollapsed);
    if (paletteHintLabel) paletteHintLabel->setVisible(!sidebarCollapsed);

    if (componentsBox) componentsBox->setTitle(sidebarCollapsed ? QString() : QString("Components"));
    if (actionsBox) actionsBox->setTitle(sidebarCollapsed ? QString() : QString("Actions"));
    if (evalBox) evalBox->setTitle(sidebarCollapsed ? QString() : QString("Evaluate"));

    if (!animate || !animationsEnabled) {
        sidebarWidget->setMinimumWidth(w);
        sidebarWidget->setMaximumWidth(w);
        sidebarWidget->updateGeometry();
        return;
    }

    auto *group = new QParallelAnimationGroup(this);
    auto *a1 = new QPropertyAnimation(sidebarWidget, "minimumWidth", group);
    auto *a2 = new QPropertyAnimation(sidebarWidget, "maximumWidth", group);
    a1->setDuration(180);
    a2->setDuration(180);
    a1->setEasingCurve(QEasingCurve::OutCubic);
    a2->setEasingCurve(QEasingCurve::OutCubic);
    a1->setStartValue(sidebarWidget->minimumWidth());
    a2->setStartValue(sidebarWidget->maximumWidth());
    a1->setEndValue(w);
    a2->setEndValue(w);
    group->addAnimation(a1);
    group->addAnimation(a2);
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::toggleSidebarCollapsed() {
    sidebarCollapsed = !sidebarCollapsed;
    applySidebarState(true);
    if (soundsEnabled) uiClickSound.play();
}

void MainWindow::openInGameMenu() {
    if (!topMenuBtn) return;
    if (soundsEnabled) uiClickSound.play();

    QMenu menu;
    menu.addAction("Back to Levels (Esc)", this, [this]() { showLevelSelect(); });
    menu.addAction("Main Menu", this, [this]() { showMainMenu(); });
    menu.addAction("Settings", this, [this]() { showSettings(); });
    menu.addSeparator();
    menu.addAction(sidebarCollapsed ? "Expand Palette (Tab)" : "Collapse Palette (Tab)", this, [this]() { toggleSidebarCollapsed(); });

    const QPoint p = topMenuBtn->mapToGlobal(QPoint(0, topMenuBtn->height()));
    menu.exec(p);
}

void MainWindow::startGame(int levelIndex) {
    if (levelIndex < 0 || levelIndex >= levelFiles.size()) {
        QMessageBox::warning(this, "Level", "Level not available.");
        return;
    }

    editorMode = false;

    if (!isLevelUnlocked(levelIndex)) {
        QMessageBox::information(this, "Locked", "Complete the previous level first to unlock this one.");
        if (soundsEnabled) QApplication::beep();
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
    const QString qss = buildTheme(darkMode, accentColor, bg);
    palette = currentPalette();
    this->setStyleSheet(qss);

    if (view) {
        view->setBackgroundBrush(QColor(palette.bg));
    }

    if (titleLabel) {
        titleLabel->setStyleSheet(QString("font-size: 52px; font-weight: 900; color: %1; margin-bottom: 14px;").arg(accentColor));
    }
}

MainWindow::UiPalette MainWindow::currentPalette() const {
    UiPalette p;
    const QColor accent(accentColor);
    if (darkMode) {
        p.bg = QColor("#0f1115");
        p.panel = QColor("#151a20");
        p.gridBg = QColor("#1b2028");
        p.gridBorder = QColor("#3a4350");
        p.inputOn = accent.isValid() ? accent : QColor(0, 190, 120);
        p.inputOff = QColor(170, 60, 60);
        p.gateOn = QColor(0, 140, 90);
        p.gateOff = QColor(90, 40, 40);
        p.wireOn = QColor(0, 255, 170);
        p.wireOff = QColor(120, 60, 60);
        p.wave = accent.isValid() ? accent : QColor(0, 200, 150);
        p.text = QColor("#e6edf3");
    } else {
        p.bg = QColor("#f7f9fc");
        p.panel = QColor("#eef2f8");
        p.gridBg = QColor("#ffffff");
        p.gridBorder = QColor("#b9c2cf");
        p.inputOn = accent.isValid() ? accent : QColor(0, 170, 100);
        p.inputOff = QColor(190, 80, 80);
        p.gateOn = QColor(0, 150, 100);
        p.gateOff = QColor(170, 90, 90);
        p.wireOn = QColor(0, 200, 150);
        p.wireOff = QColor(160, 90, 90);
        p.wave = accent.isValid() ? accent : QColor("#00c896");
        p.text = QColor("#1e2430");
    }
    return p;
}

void MainWindow::loadAvailableLevels() {
    levelFiles.clear();
    levelDescriptions.clear();

    auto extractLevelNumber = [](const QString &baseName) -> int {
        // baseName examples: "level7", "level0_tutorial", "level12"
        static const QRegularExpression re(QStringLiteral("^level(\\d+)") , QRegularExpression::CaseInsensitiveOption);
        const auto m = re.match(baseName);
        if (!m.hasMatch()) return 1000000;
        bool ok = false;
        const int n = m.captured(1).toInt(&ok);
        return ok ? n : 1000000;
    };

    auto isTutorialBase = [](const QString &baseName) -> bool {
        return baseName.contains(QStringLiteral("tutorial"), Qt::CaseInsensitive);
    };

    auto sortLevelPaths = [&](QStringList &paths) {
        std::sort(paths.begin(), paths.end(), [&](const QString &a, const QString &b) {
            const QString ba = QFileInfo(a).baseName();
            const QString bb = QFileInfo(b).baseName();

            const bool ta = isTutorialBase(ba);
            const bool tb = isTutorialBase(bb);
            if (ta != tb) return ta; // tutorial first

            const int na = extractLevelNumber(ba);
            const int nb = extractLevelNumber(bb);
            if (na != nb) return na < nb;
            return ba.toLower() < bb.toLower();
        });
    };

    // Load from resources
    {
        QDir resDir(":/levels");
        if (resDir.exists()) {
            const QStringList files = resDir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
            for (const QString &f : files) {
                levelFiles << (":/levels/" + f);
            }
            sortLevelPaths(levelFiles);
        }
    }

    // Fallback: Load from disk
    if (levelFiles.isEmpty()) {
        QString levelsPath = absoluteLevelPath("levels");
        QDir dir(levelsPath);
        if (dir.exists()) {
            const QStringList files = dir.entryList(QStringList() << "*.json", QDir::Files, QDir::Name);
            for (const QString &f : files) {
                levelFiles << ("levels/" + f);
            }
            sortLevelPaths(levelFiles);
        }
    }

    // Fallback: Default list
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
        "XOR tip: keep the two inputs separate and feed the gate from two sides",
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
    if (!timelineLayout && !levelGridLayout) return;

    loadAvailableLevels();

    if (timelineLayout) {
        while (QLayoutItem *item = timelineLayout->takeAt(0)) {
            if (QWidget *w = item->widget()) w->deleteLater();
            delete item;
        }
    }
    if (levelGridLayout) {
        while (QLayoutItem *item = levelGridLayout->takeAt(0)) {
            if (QWidget *w = item->widget()) {
                w->deleteLater();
            }
            delete item;
        }
    }

    if (levelFiles.isEmpty()) {
        QLabel *empty = new QLabel("No level files found in /levels.");
        empty->setAlignment(Qt::AlignCenter);
        if (timelineLayout) timelineLayout->addWidget(empty);
        else levelGridLayout->addWidget(empty, 0, 0);
        return;
    }

    // Timeline path-with-nodes
    if (timelineLayout) {
        // Find the next incomplete level to focus on
        int targetIdx = 0;
        bool found = false;
        for (int i = 0; i < levelFiles.size(); ++i) {
            if (isLevelUnlocked(i) && !isLevelCompleted(i)) {
                targetIdx = i;
                found = true;
                break;
            }
        }
        if (!found) {
            for (int i = 0; i < levelFiles.size(); ++i) {
                if (!isLevelUnlocked(i)) {
                    targetIdx = i;
                    found = true;
                    break;
                }
            }
        }
        if (!found && !levelFiles.isEmpty()) targetIdx = levelFiles.size() - 1;

        QPushButton *targetBtn = nullptr;

        auto rgbaCss = [](const QColor &c, int a) {
            return QString("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(a);
        };

        auto addSection = [&](const QString &title) {
            QFrame *chip = new QFrame(timelineContainer);
            chip->setProperty("panel", true);
            chip->setFixedSize(136, 72);

            QVBoxLayout *v = new QVBoxLayout(chip);
            v->setContentsMargins(10, 8, 10, 8);
            v->setSpacing(2);

            QLabel *hdr = new QLabel(title, chip);
            hdr->setAlignment(Qt::AlignCenter);
            hdr->setStyleSheet("font-size: 16px; font-weight: 950; letter-spacing: 1px;");
            v->addWidget(hdr);

            QLabel *sub = new QLabel(chip);
            sub->setAlignment(Qt::AlignCenter);
            sub->setProperty("muted", true);
            sub->setStyleSheet("font-size: 11px; font-weight: 650;");
            if (title == "EASY") sub->setText("Boot sector");
            else if (title == "MEDIUM") sub->setText("Signal storms");
            else sub->setText("Core breach");
            v->addWidget(sub);

            timelineLayout->addWidget(chip);
        };

        auto addConnector = [&](bool unlockedSegment) {
            QFrame *line = new QFrame(timelineContainer);
            line->setFixedSize(52, 6);
            const QColor acc(accentColor);
            const QString col = unlockedSegment && acc.isValid() ? rgbaCss(acc, 120) : QString("rgba(255,255,255,0.12)");
            line->setStyleSheet(QString("background-color: %1; border-radius: 3px;").arg(col));
            timelineLayout->addWidget(line, 0, Qt::AlignVCenter);
        };

        auto addNode = [&](int idx) {
            const QString base = QFileInfo(levelFiles[idx]).baseName();
            const bool tutorial = isTutorialLevel(idx);
            const QString desc = (idx < levelDescriptions.size()) ? levelDescriptions[idx] : QString("Build the logic");
            const QString tag = difficultyTag(idx);

            const QString label = tutorial ? QString("Tutorial") : QString("Level %1").arg(nonTutorialOrdinal(idx));
            const bool completed = isLevelCompleted(idx);
            const bool unlocked = isLevelUnlocked(idx);

            QString statusLine = completed ? "Completed" : "Not Completed";
            if (!unlocked) statusLine = "Locked";

            QString btnText = QString("%1\n%2").arg(label, statusLine);

            QWidget *slot = new QWidget(timelineContainer);
            slot->setFixedSize(240, 164);
            QVBoxLayout *v = new QVBoxLayout(slot);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(6);

            QPushButton *btn = new QPushButton(btnText, slot);
            btn->setMinimumSize(220, 86);
            btn->setProperty("accent", unlocked);
            btn->setProperty("ghost", !unlocked);
            btn->setProperty("locked", !unlocked);
            btn->setProperty("levelIndex", idx);
            QString btnStyle = "font-size: 15px; font-weight: 950; line-height: 1.15; padding: 10px;";
            if (idx == targetIdx) {
                btnStyle += QString(" border: 2px solid %1;").arg(accentColor);
                targetBtn = btn;
            }
            btn->setStyleSheet(btnStyle);

            QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(btn);
            shadow->setBlurRadius(15);
            shadow->setColor(QColor(0, 0, 0, 80));
            shadow->setOffset(0, 4);
            btn->setGraphicsEffect(shadow);

            // Simple icons based on status
            if (!unlocked) {
                btn->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
            } else if (completed) {
                btn->setIcon(style()->standardIcon(QStyle::SP_DialogApplyButton));
            }

            QString lockTip;
            if (!unlocked) {
                lockTip = QString("\n\nLocked: complete previous level first.");
            }
            btn->setToolTip(QString("%1 (%2)\n%3%4").arg(base, tag, desc, lockTip));

            connect(btn, &QPushButton::clicked, [this, idx]() { startGame(idx); });
            btn->installEventFilter(this);

            v->addStretch();
            v->addWidget(btn, 0, Qt::AlignHCenter);
            v->addStretch();

            timelineLayout->addWidget(slot);
        };

        QVector<int> easyIdx, medIdx, hardIdx;
        for (int i = 0; i < levelFiles.size(); ++i) {
            const QString t = difficultyTag(i);
            if (t == "Easy") easyIdx.append(i);
            else if (t == "Medium") medIdx.append(i);
            else hardIdx.append(i);
        }

        auto addGroup = [&](const QString &title, const QVector<int> &idxs) {
            if (idxs.isEmpty()) return;
            addSection(title);
            for (int j = 0; j < idxs.size(); ++j) {
                addNode(idxs[j]);
                if (j != idxs.size() - 1) {
                    // Connector
                    addConnector(isLevelUnlocked(idxs[j + 1]));
                }
            }
        };

        addGroup("EASY", easyIdx);
        if (!easyIdx.isEmpty() && !medIdx.isEmpty()) addConnector(isLevelUnlocked(medIdx.first()));
        addGroup("MEDIUM", medIdx);
        if (!medIdx.isEmpty() && !hardIdx.isEmpty()) addConnector(isLevelUnlocked(hardIdx.first()));
        addGroup("HARD", hardIdx);

        // Auto-scroll to the target node
        if (timelineScroll && targetBtn) {
            timelineScroll->ensureWidgetVisible(targetBtn, 180, 0);
        }
        return;
    }

    // Grid fallback (unused with timeline map)
    const int columns = 4;

    auto addSectionHeader = [&](int &row, const QString &title) {
        QLabel *hdr = new QLabel(title);
        hdr->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        hdr->setStyleSheet("font-size: 18px; font-weight: 900; margin: 10px 0 2px 0;");
        levelGridLayout->addWidget(hdr, row, 0, 1, columns);
        row++;
    };

    auto addLevelButton = [&](int idx, int &row, int &col) {
        const QString base = QFileInfo(levelFiles[idx]).baseName();
        const bool tutorial = isTutorialLevel(idx);
        const QString desc = (idx < levelDescriptions.size()) ? levelDescriptions[idx] : QString("Build the logic");
        const QString tag = difficultyTag(idx);

        const QString label = tutorial ? QString("Tutorial") : QString("Level %1").arg(nonTutorialOrdinal(idx));

        const bool completed = isLevelCompleted(idx);
        const bool unlocked = isLevelUnlocked(idx);

        QString statusLine = completed ? "Done" : "";
        QString lockLine;
        if (!unlocked) {
            lockLine = "Locked";
        }

        QString btnText = label;
        if (!statusLine.isEmpty()) btnText += "\n" + statusLine;
        if (!lockLine.isEmpty()) btnText += "\n" + lockLine;

        QPushButton *lvlBtn = new QPushButton(btnText);
        lvlBtn->setMinimumSize(150, 110);
        lvlBtn->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
        lvlBtn->setProperty("accent", unlocked);
        lvlBtn->setProperty("ghost", !unlocked);
        lvlBtn->setProperty("locked", !unlocked);
        lvlBtn->setProperty("levelIndex", idx);

        if (!unlocked) {
            lvlBtn->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
        }

        QString lockTip;
        if (!unlocked) {
            lockTip = QString("\n\nLocked: complete previous level first.");
        }

        lvlBtn->setToolTip(QString("%1 (%2)\n%3%4").arg(base, tag, desc, lockTip));
        lvlBtn->setStyleSheet("font-size: 14px; font-weight: 800; line-height: 1.15; text-align: center; padding: 8px;");

        connect(lvlBtn, &QPushButton::clicked, [this, idx]() { startGame(idx); });
        lvlBtn->installEventFilter(this);

        levelGridLayout->addWidget(lvlBtn, row, col);
        col++;
        if (col >= columns) {
            col = 0;
            row++;
        }
    };

    QVector<int> easyIdx, medIdx, hardIdx;
    for (int i = 0; i < levelFiles.size(); ++i) {
        const QString t = difficultyTag(i);
        if (t == "Easy") easyIdx.append(i);
        else if (t == "Medium") medIdx.append(i);
        else hardIdx.append(i);
    }

    int row = 0;
    int col = 0;

    if (!easyIdx.isEmpty()) {
        addSectionHeader(row, "EASY");
        col = 0;
        for (int idx : easyIdx) addLevelButton(idx, row, col);
        if (col != 0) { col = 0; row++; }
    }
    if (!medIdx.isEmpty()) {
        addSectionHeader(row, "MEDIUM");
        col = 0;
        for (int idx : medIdx) addLevelButton(idx, row, col);
        if (col != 0) { col = 0; row++; }
    }
    if (!hardIdx.isEmpty()) {
        addSectionHeader(row, "HARD");
        col = 0;
        for (int idx : hardIdx) addLevelButton(idx, row, col);
    }
}

bool MainWindow::isTutorialLevel(int idx) const {
    if (idx < 0 || idx >= levelFiles.size()) return false;
    return QFileInfo(levelFiles[idx]).baseName().toLower().contains("tutorial");
}

int MainWindow::nonTutorialOrdinal(int idx) const {
    if (idx < 0 || idx >= levelFiles.size()) return 0;
    if (isTutorialLevel(idx)) return 0;
    int n = 0;
    for (int i = 0; i <= idx; ++i) {
        if (isTutorialLevel(i)) continue;
        n++;
    }
    return n;
}

int MainWindow::prerequisiteLevelIndex(int idx) const {
    if (idx <= 0 || idx >= levelFiles.size()) return -1;
    return idx - 1;
}

bool MainWindow::isLevelCompleted(int idx) const {
    const QString id = levelIdForIndex(idx);
    if (id.isEmpty()) return false;
    if (!profile.bestByLevelId.contains(id)) return false;
    return profile.bestByLevelId.value(id).completed;
}

bool MainWindow::isLevelUnlocked(int idx) const {
    if (idx < 0 || idx >= levelFiles.size()) return false;
    if (idx == 0) return true;
    if (isTutorialLevel(idx)) return true;

    // A level is unlocked if the previous one is completed
    const int prereq = prerequisiteLevelIndex(idx);
    if (prereq < 0) return true;
    return isLevelCompleted(prereq);
}


void MainWindow::drawBoard() {
    scene->clear();
    tutorialHighlight = nullptr;

    int R = board.rows();
    int C = board.cols();
    
    // Board dimensions
    int boardWidth = C * cellSize;
    int boardHeight = R * cellSize;
    scene->setSceneRect(0, 0, boardWidth, boardHeight);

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
                     auto key = make_pair(r, c);
                     if (lastEval.cellValues.count(key)) {
                         bool val = lastEval.cellValues.at(key);
                         fillColor = val ? palette.gateOn : palette.gateOff;
                     } else {
                         fillColor = palette.gateOff;
                     }
                } else if (cp.type == CompType::Wire) {
                    auto key = make_pair(r, c);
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
                // Error highlight
                for (const QPoint &p : incorrectOutputs) {
                    if (p.x() == r && p.y() == c) {
                        borderPen.setColor(QColor(220, 80, 80));
                        borderPen.setWidth(3);
                        break;
                    }
                }
            }

            // Signal flow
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
                // Wire rendering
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
                    // Background
                    auto *inner = scene->addRect(x+4, y+4, cellSize-8, cellSize-8, Qt::NoPen, QBrush(fillColor));
                    inner->setZValue(5);

                    const QString spriteRes = spritePathForType(cp.type);
                    const QPixmap pm = renderSvgSprite(spriteRes, spriteSize);
                    auto *pixItem = scene->addPixmap(pm);
                    pixItem->setPos(x + 6, y + 6);
                    pixItem->setZValue(10);
                    pixItem->setTransformOriginPoint(spriteSize / 2.0, spriteSize / 2.0);
                    pixItem->setRotation(90.0 * cp.rotation);

                    // IO labels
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
                
                // Wire tooltip
                if (cp.type == CompType::Wire && eduOverlay) {
                    QString tt = "<b>Wire (Identity)</b><br>"
                                 "Carries signal unchanged<br>"
                                 "<i>Connects components in your circuit</i>";
                    rect->setToolTip(tt);
                }
            }
        }
    }

    // Tutorial overlay positioning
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
    if (obj == gameScreenWidget && event->type() == QEvent::Resize) {
        if (evalFabBtn && gameScreenWidget) {
            const int margin = 18;
            const int x = gameScreenWidget->width() - evalFabBtn->width() - margin;
            const int y = gameScreenWidget->height() - evalFabBtn->height() - margin;
            evalFabBtn->move(qMax(margin, x), qMax(margin, y));
            evalFabBtn->raise();
        }
    }

    // Level button hover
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

    if (view && view->viewport() && obj == view->viewport() && event->type() == QEvent::MouseButtonPress) {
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
    redoStack.clear();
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

    // Check constraints
    int gateCount = 0;
    for (int r=0; r<board.rows(); ++r) for (int c=0; c<board.cols(); ++c) {
        const Comp &cp = board.at(r,c);
        // Count only *logic gates* for maxGates constraint and scoring.
        // Outputs are part of the puzzle definition and should not consume the gate budget.
        if (cp.type == CompType::AND || cp.type == CompType::OR || cp.type == CompType::NOT || cp.type == CompType::XOR) gateCount++;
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
        // Update win stats
        consecutiveWins++;
        updateStatsDisplay();

        // Save progress
        if (!editorMode && currentLevel >= 0) {
            const QString levelId = levelIdForIndex(currentLevel);
            ProfileStore::recordLevelResult(profile, levelId, moveCount, gateCount);
            saveProfile();
        }

        QString achievement = getAchievementMessage();
        
        winSound.play();
        showWinParticles();
        
        statusBar()->showMessage(QString("Solved! %1 moves, %2 gates.").arg(moveCount).arg(gateCount));

        QString msg = QString("<center><h2>Level Complete!</h2></center>"
                              "<p><b>Stats:</b></p>"
                              "<p>Moves: %1<br>Gates: %2</p>")
                      .arg(moveCount).arg(gateCount);

        const int storyIdx = qMax(0, nonTutorialOrdinal(currentLevel));
        if (storyIdx >= 0 && storyIdx < storyUnlocks.size()) {
            msg += QString("<hr><p><b>Story:</b><br>%1</p>").arg(storyUnlocks[storyIdx].toHtmlEscaped());
        }
        
        if (!achievement.isEmpty()) {
            msg += QString("<p style='color: #00C896; font-weight: bold;'>%1</p>").arg(achievement);
        }
        
        if (consecutiveWins >= 3) {
            msg += QString("<p style='color: #ff6b6b;'>%1x Win Streak!</p>").arg(consecutiveWins);
        }
        }
        
        if (consecutiveWins >= 3) {
            msg += QString("<p style='color: #ff6b6b;'>%1x Win Streak!</p>").arg(consecutiveWins);
        }

        QMessageBox msgBox(this);
        msgBox.setWindowTitle("Success");
        msgBox.setTextFormat(Qt::RichText);
        msgBox.setText(msg);
        msgBox.exec();

        stopTutorial();
        loadProfile();

        if (currentLevel + 1 < levelFiles.size() && isLevelUnlocked(currentLevel + 1)) {
            startGame(currentLevel + 1);
        } else if (currentLevel + 1 < levelFiles.size()) {
            QMessageBox::information(this, "Next Level", "Complete this level to unlock the next one.");
            showLevelSelect();
        } else {
            QMessageBox::information(this, "Game Complete", "Congratulations! You have completed all levels!");
            showMainMenu();
        }

    } else {
        consecutiveWins = 0;
        updateStatsDisplay();
        
        QStringList bad;
        for (const QPoint &p : incorrectOutputs) {
            bad << QString("Output at (%1, %2) mismatch").arg(p.x()).arg(p.y());
        }
        QMessageBox::information(this, "Not Quite Right", 
                     QString("<p>Some outputs don't match:</p><p>%1</p>"
                         "<p><i>Hint: Check the signal flow</i></p>")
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

    ofstream ofs(f.toStdString());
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

    // Loading a campaign level should always exit editor mode.
    editorMode = false;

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

    // Parse level data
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
    redoStack.clear();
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
    QVBoxLayout *root = new QVBoxLayout(helpWidget);
    root->setSpacing(10);
    root->setContentsMargins(14, 14, 14, 14);

    // Top bar
    QHBoxLayout *top = new QHBoxLayout();
    QPushButton *backBtnLocal = new QPushButton("Back (Esc)", helpWidget);
    backBtnLocal->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    backBtnLocal->setFixedSize(140, 40);
    backBtnLocal->setProperty("ghost", true);
    connect(backBtnLocal, &QPushButton::clicked, this, [this]() {
        if (soundsEnabled) uiClickSound.play();
        QWidget *ret = lastScreenBeforeHelp;
        lastScreenBeforeHelp = nullptr;
        if (ret) {
            stackedWidget->setCurrentWidget(ret);
            if (animationsEnabled) animateIn(ret);
        } else {
            showMainMenu();
        }
    });
    top->addWidget(backBtnLocal);

    QLabel *title = new QLabel("📡 Operator's Manual", helpWidget);
    title->setStyleSheet("font-size: 26px; font-weight: 900;");
    top->addWidget(title);
    top->addStretch();
    root->addLayout(top);

    QLabel *subtitle = new QLabel("\"Truth flows through circuits. Lies short them.\" — Ayan's field notes", helpWidget);
    subtitle->setProperty("muted", true);
    subtitle->setStyleSheet("font-size: 12px; font-style: italic;");
    root->addWidget(subtitle);

    // Scrollable content
    QScrollArea *scroll = new QScrollArea(helpWidget);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget *content = new QWidget(scroll);
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setSpacing(12);
    layout->setContentsMargins(2, 2, 2, 2);

    // Help sections
    QGroupBox *quick = new QGroupBox("🚀 Boot Sequence (Quick Start)", content);
    QVBoxLayout *qLay = new QVBoxLayout(quick);
    QLabel *qText = new QLabel(
        "<b>Step 1:</b> Select a level node from the Timeline Map<br>"
        "<b>Step 2:</b> Place components (wires, gates) from the left palette<br>"
        "<b>Step 3:</b> Press <b>Space</b> or the <b>▶ RUN CIRCUIT</b> button<br>"
        "<b>Victory:</b> All Output cells must match their targets (T0 or T1)<br><br>"
        "<i>Remember: Every placement counts as a move. Plan your circuit carefully.</i>",
        quick);
    qText->setTextFormat(Qt::RichText);
    qText->setWordWrap(true);
    qLay->addWidget(qText);
    layout->addWidget(quick);

    QGroupBox *controls = new QGroupBox("⌨ Control Deck (Keyboard & Mouse)", content);
    QVBoxLayout *cLay = new QVBoxLayout(controls);
    QLabel *cText = new QLabel(
        "<b>🖱 Mouse:</b><br>"
        "• <b>Left-click:</b> Place selected component on grid<br>"
        "• <b>Right-click:</b> Rotate gates OR toggle Input signal (0 ↔ 1)<br><br>"
        "<b>⌨ Keyboard Shortcuts:</b><br>"
        "• <b>Space:</b> Evaluate circuit (run simulation)<br>"
        "• <b>Ctrl+Z / Ctrl+Y:</b> Undo / Redo your last move<br>"
        "• <b>Ctrl+R:</b> Restart current level (clear your work)<br>"
        "• <b>Ctrl+S / Ctrl+O:</b> Save / Load circuit designs<br>"
        "• <b>Tab:</b> Toggle component palette (expand/collapse)<br>"
        "• <b>F1:</b> Open this help screen (you're here!)<br>"
        "• <b>Esc:</b> Back to previous screen / Main Menu<br><br>"
        "<i style='color:#888;'>Sir Jaudat's rule: Efficiency is measured in keystrokes.</i>",
        controls);
    cText->setTextFormat(Qt::RichText);
    cText->setWordWrap(true);
    cLay->addWidget(cText);

    QLabel *uiTip = new QLabel(
        "<b>UI Tips</b><br>"
        "• Undo/Redo are in the top-left of the level<br>"
        "• Evaluate is the floating <b>▶</b> button (bottom-right)",
        controls);
    uiTip->setTextFormat(Qt::RichText);
    uiTip->setWordWrap(true);
    uiTip->setProperty("muted", true);
    cLay->addWidget(uiTip);
    layout->addWidget(controls);

    QGroupBox *progress = new QGroupBox("⭐ Progression • Timeline • Coolant Reserve", content);
    QVBoxLayout *prLay = new QVBoxLayout(progress);
    QLabel *prText = new QLabel(
        "<b>Stars ⭐:</b> Complete circuits earn up to <b>3★</b> per level. Some nodes on the map "
        "require stars from prerequisite levels to unlock.<br><br>"
        "<b>Timeline 🗺:</b> The mission map shows your next objective and displays unlock requirements "
        "for locked nodes. Follow the glowing path to progress.<br><br>"
        "<b>Coolant Reserve (Coins) 🪙:</b> Each successful circuit repair earns coolant credits. "
        "Spend them in the <b>Shop</b> for upgrades and emergency tools.<br>"
        "<i style='color:#888;'>\"Coolant keeps the signal clean. Don't waste it.\" — Musavir</i>",
        progress);
    prText->setTextFormat(Qt::RichText);
    prText->setWordWrap(true);
    prLay->addWidget(prText);

    QLabel *shopText = new QLabel(
        "<b>Shop Inventory</b><br>"
        "• 💡 <b>Hint Credits:</b> Spend 1 to activate analysis mode in any level<br>"
        "• 🪙 <b>Coin Booster:</b> Doubles coolant rewards for several missions<br>"
        "• 🛡 <b>Streak Shield:</b> Protects your win streak from a single failed evaluation",
        progress);
    shopText->setTextFormat(Qt::RichText);
    shopText->setWordWrap(true);
    shopText->setProperty("muted", true);
    prLay->addWidget(shopText);
    layout->addWidget(progress);

    QGroupBox *story = new QGroupBox("📜 Station Lumen Archives", content);
    QVBoxLayout *sLay = new QVBoxLayout(story);
    QLabel *sText = new QLabel(
        "<b>Mission Brief:</b> Station Lumen's logic grid is compromised. Outputs report falsehoods, "
        "inputs contradict themselves, and the navigation map is corrupted.<br><br>"
        "You are the signal operator tasked with rebuilding truth, one circuit at a time. Along the way, "
        "you'll uncover logs from the crew who came before:<br>"
        "• <b>Ayan (Lead Engineer):</b> \"Truth flows through circuits. Lies short them.\"<br>"
        "• <b>Musavir (Signal Operator, Echo-7):</b> \"Coolant keeps the signal clean.\"<br>"
        "• <b>Sir Jaudat (Systems Chief):</b> \"Perfection is the only acceptable margin.\"<br><br>"
        "<i style='color:#888;'>Complete all 16 missions to restore Station Lumen's systems.</i>",
        story);
    sText->setTextFormat(Qt::RichText);
    sText->setWordWrap(true);
    sLay->addWidget(sText);
    layout->addWidget(story);

    QGroupBox *faq = new QGroupBox("FAQ", content);
    QVBoxLayout *fLay = new QVBoxLayout(faq);
    QLabel *fText = new QLabel(
        "<b>Why did I fail even though something is green?</b><br>"
        "Outputs must match their target (T0/T1). Check each Output cell.<br><br>"
        "<b>What do locked cells mean?</b><br>"
        "They’re fixed for that level (can’t be moved/edited).<br><br>"
        "<b>Where are my saves?</b><br>"
        "Profile and best scores are stored in your AppData folder (profile.json).",
        faq);
    fText->setTextFormat(Qt::RichText);
    fText->setWordWrap(true);
    fLay->addWidget(fText);
    layout->addWidget(faq);

    QGroupBox *credits = new QGroupBox("⚙ Credits", content);
    QVBoxLayout *crLay = new QVBoxLayout(credits);
    QLabel *cr = new QLabel(
        "<b>Station Engineer:</b> Arsal (ars2711)<br>"
        "<b>GitHub:</b> <a href='https://github.com/ars2711/'>https://github.com/ars2711/</a><br><br>"
        "<i style='color:#888;'>Built with Qt 6 • Station Lumen awaits restoration</i>",
        credits);
    cr->setTextFormat(Qt::RichText);
    cr->setTextInteractionFlags(Qt::TextBrowserInteraction);
    cr->setOpenExternalLinks(true);
    crLay->addWidget(cr);
    layout->addWidget(credits);
    layout->addStretch();

    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    stackedWidget->addWidget(helpWidget);
}

QString MainWindow::difficultyTag(int idx) const {
    if (idx < 0) return "";
    if (isTutorialLevel(idx)) return "Easy";

    int totalPlayable = 0;
    for (int i = 0; i < levelFiles.size(); ++i) {
        if (!isTutorialLevel(i)) totalPlayable++;
    }
    if (totalPlayable <= 0) return "Easy";

    const int ordinal = nonTutorialOrdinal(idx); // 1-based
    const int easyCount = qMax(3, totalPlayable / 3);
    const int medCount = qMax(3, (totalPlayable - easyCount) / 2);
    const int easyEnd = easyCount;
    const int medEnd = easyCount + medCount;

    if (ordinal <= easyEnd) return "Easy";
    if (ordinal <= medEnd) return "Medium";
    return "Hard";
}

QString MainWindow::absoluteLevelPath(const QString &p) const {
    QFileInfo fi(p);
    if (fi.isAbsolute() && fi.exists()) return fi.absoluteFilePath();

    QString appDir = QCoreApplication::applicationDirPath();
    QString cwd = QDir::currentPath();
    
    // Search paths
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
    
    // Fallback
    return QDir(cwd).filePath(p);
}

void MainWindow::onUndoClicked() {
    if (undoStack.isEmpty()) return;
    Action act = undoStack.takeLast();
    redoStack.append(act);
    if (board.inBounds(act.r, act.c)) {
        board.at(act.r, act.c) = act.before;
        drawBoard();
    }
    if (moveCount > 0) moveCount--;
}

void MainWindow::onRedoClicked() {
    if (redoStack.isEmpty()) return;
    Action act = redoStack.takeLast();
    if (board.inBounds(act.r, act.c)) {
        board.at(act.r, act.c) = act.after;
        undoStack.append(act);
        moveCount++;
        drawBoard();
    }
}

void MainWindow::onRestartClicked() {
    if (currentLevel >= 0) {
        loadLevel(currentLevel);
    }
}

void MainWindow::showWinParticles() {
    // Particle effects
    for (int i = 0; i < 8; ++i) {
        QLabel *particle = new QLabel("\u2b50", view);
        particle->setStyleSheet("font-size: 24px; background: transparent;");
        particle->setAttribute(Qt::WA_TransparentForMouseEvents);
        
        // Random position
        int startX = view->width() / 2 + (QRandomGenerator::global()->bounded(200) - 100);
        int startY = view->height() / 2 + (QRandomGenerator::global()->bounded(200) - 100);
        particle->move(startX, startY);
        particle->show();
        
        // Animation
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
        statsLabel->setText(QString("Moves: %1").arg(moveCount));
    }
    if (comboLabel) {
        if (consecutiveWins >= 3) {
            comboLabel->setText(QString("%1x Streak!").arg(consecutiveWins));
        } else if (consecutiveWins > 0) {
            comboLabel->setText(QString("%1 Win%2").arg(consecutiveWins).arg(consecutiveWins > 1 ? "s" : ""));
        } else {
            comboLabel->setText("");
        }
    }
}

QString MainWindow::getAchievementMessage() {
    QStringList messages = {
        "Nice work!",
        "Well done!",
        "Great job!",
        "Excellent!",
        "Perfect!"
    };
    return messages[QRandomGenerator::global()->bounded(static_cast<int>(messages.size()))];
}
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
        tutorialStepIndex = max(0, tutorialStepIndex - 1);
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

void MainWindow::setupCreditsScreen() {
    creditsWidget = new QWidget(this);
    QVBoxLayout *root = new QVBoxLayout(creditsWidget);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(10);

    QHBoxLayout *top = new QHBoxLayout();
    QPushButton *back = new QPushButton("Back (Esc)", creditsWidget);
    back->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    back->setFixedSize(140, 40);
    back->setProperty("ghost", true);
    connect(back, &QPushButton::clicked, this, [this]() { showMainMenu(); });
    top->addWidget(back);

    QLabel *title = new QLabel("⚙ Station Lumen • Final Transmission", creditsWidget);
    title->setStyleSheet("font-size: 26px; font-weight: 900;");
    top->addWidget(title);
    top->addStretch();
    root->addLayout(top);

    QScrollArea *scroll = new QScrollArea(creditsWidget);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget *content = new QWidget(scroll);
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setSpacing(12);
    layout->setContentsMargins(2, 2, 2, 2);

    QGroupBox *author = new QGroupBox("👷 Station Engineer", content);
    QVBoxLayout *aLay = new QVBoxLayout(author);
    QLabel *aText = new QLabel(
        "<b>Arsal</b> (ars2711)<br>"
        "GitHub: <a href='https://github.com/ars2711/'>https://github.com/ars2711/</a><br><br>"
        "<i style='color:#888;'>Operator designation: Echo-Actual. Mission status: Complete.</i>",
        author);
    aText->setTextFormat(Qt::RichText);
    aText->setTextInteractionFlags(Qt::TextBrowserInteraction);
    aText->setOpenExternalLinks(true);
    aText->setWordWrap(true);
    aLay->addWidget(aText);
    layout->addWidget(author);

    QGroupBox *crew = new QGroupBox("👥 Crew Manifest", content);
    QVBoxLayout *crewLay = new QVBoxLayout(crew);
    QLabel *crewText = new QLabel(
        "<b>Ayan</b> (Lead Engineer): <i>\"Truth flows through circuits. Lies short them.\"</i><br>"
        "<b>Musavir</b> (Signal Operator, Echo-7): <i>\"Coolant keeps the signal clean. Don't waste it.\"</i><br>"
        "<b>Sir Jaudat</b> (Systems Chief): <i>\"Perfection is the only acceptable margin. Efficiency is law.\"</i><br><br>"
        "<i style='color:#888;'>All stations restored. All signals verified. Mission complete.</i>",
        crew);
    crewText->setTextFormat(Qt::RichText);
    crewText->setWordWrap(true);
    crewLay->addWidget(crewText);
    layout->addWidget(crew);

    QGroupBox *thanks = new QGroupBox("✨ Acknowledgments", content);
    QVBoxLayout *tLay = new QVBoxLayout(thanks);
    QLabel *tText = new QLabel(
        "Built with <b>Qt 6</b> framework.<br>"
        "Special thanks to everyone who plays, tests, debugs, and shares feedback.<br><br>"
        "<i style='color:#888;'>Your signal is strong. Keep building truth.</i>",
        thanks);
    tText->setTextFormat(Qt::RichText);
    tText->setWordWrap(true);
    tLay->addWidget(tText);
    layout->addWidget(thanks);

    QGroupBox *story = new QGroupBox("📜 Mission Epilogue", content);
    QVBoxLayout *sLay = new QVBoxLayout(story);
    QLabel *sText = new QLabel(
        "<b>Station Lumen Status: Operational</b><br><br>"
        "What was broken is now whole. What was dark now glows.<br>"
        "The circuits hum with truth, the outputs no longer lie.<br>"
        "The map is clear, the path is lit, and the station breathes again.<br><br>"
        "You came aboard a drifting hulk with corrupted logic and failing relays. "
        "You leave behind a beacon of perfect signal integrity.<br><br>"
        "<i style='color:#888;'>\"Logic is the last language that never lies.\" — Ayan</i><br>"
        "<i style='color:#888;'>The station remembers. The crew salutes you.</i>",
        story);
    sText->setTextFormat(Qt::RichText);
    sText->setWordWrap(true);
    sLay->addWidget(sText);
    layout->addWidget(story);

    layout->addStretch();
    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    stackedWidget->addWidget(creditsWidget);
}

void MainWindow::showCredits() {
    if (!creditsWidget) return;
    stackedWidget->setCurrentWidget(creditsWidget);
    if (animationsEnabled) animateIn(creditsWidget);
}

void MainWindow::showCoinPop(int coinsEarned) {
    // Coins system removed - this function is no longer needed
    Q_UNUSED(coinsEarned);
}