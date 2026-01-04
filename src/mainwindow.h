#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGraphicsView>
#include <QSoundEffect>
#include <QGroupBox>
#include <QStackedWidget>
#include <QLabel>
#include <QPropertyAnimation>
#include <QParallelAnimationGroup>
#include <QGridLayout>
#include <QGraphicsOpacityEffect>
#include <QColor>
#include <QVector>
#include <QPoint>
#include <QJsonObject>
#include <QToolButton>
#include <QSettings>
#include "core.h"
#include "profile.h"

// Forward declarations
class MainWindow : public QMainWindow {
    Q_OBJECT
// Public members
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

// Protected members
protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    bool darkMode = true;
    bool animationsEnabled = true;
    bool soundsEnabled = true;
    bool eduOverlay = true;  // Educational tooltips always on
    QString accentColor = "#00c896";  // Fixed accent color

    PlayerProfile profile;
    QWidget *lastScreenBeforeHelp = nullptr;

    struct UiPalette {
        QColor bg;
        QColor panel;
        QColor gridBg;
        QColor gridBorder;
        QColor inputOn;
        QColor inputOff;
        QColor gateOn;
        QColor gateOff;
        QColor wireOn;
        QColor wireOff;
        QColor wave;
        QColor text;
    } palette;

// Private members
private:
    // UI Management
    QStackedWidget *stackedWidget;
    QWidget *loadingWidget = nullptr;
    QWidget *storyWidget = nullptr;
    QWidget *startScreenWidget;
    QWidget *levelSelectWidget;
    QWidget *gameScreenWidget;
    QWidget *settingsWidget;
    QWidget *shopWidget = nullptr;
    QWidget *creditsWidget = nullptr;

    // Start Screen Elements
    QLabel *titleLabel;
    QPushButton *playButton;
    QPushButton *settingsButton; // New
    QPushButton *quitButton;

    // Level Select Elements
    QWidget *levelGridWidget;
    QGridLayout *levelGridLayout = nullptr;
    QWidget *timelineContainer = nullptr;
    QHBoxLayout *timelineLayout = nullptr;
    QScrollArea *timelineScroll = nullptr;
    QLabel *levelHintLabel = nullptr;
    QWidget *helpWidget = nullptr;

    // Game Screen Elements (Existing)
    QGraphicsView *view = nullptr;
    QGraphicsScene *scene = nullptr;
    QSoundEffect placeSound;
    QSoundEffect winSound;
    QSoundEffect uiClickSound;

    // In-level top bar icons
    QToolButton *topMenuBtn = nullptr;
    QToolButton *topHelpBtn = nullptr;
    QToolButton *topBackBtn = nullptr;
    QToolButton *topUndoBtn = nullptr;
    QToolButton *topRedoBtn = nullptr;
    QToolButton *evalFabBtn = nullptr;

    // Collapsible sidebar
    QWidget *sidebarWidget = nullptr;
    bool sidebarCollapsed = false;
    int sidebarExpandedWidth = 250;
    int sidebarCollapsedWidth = 72;
    QPropertyAnimation *sidebarWidthAnim = nullptr;
    QLabel *paletteTitleLabel = nullptr;
    QLabel *paletteHintLabel = nullptr;
    QGroupBox *componentsBox = nullptr;
    QGroupBox *actionsBox = nullptr;
    QGroupBox *evalBox = nullptr;
    QVector<QPushButton*> componentButtons;
    QVector<QPushButton*> actionButtons;
    
    // Game UI
    QPushButton *inputBtn;
    QPushButton *wireBtn;
    QPushButton *andBtn;
    QPushButton *orBtn;
    QPushButton *notBtn;
    QPushButton *outputBtn;
    QPushButton *evalBtn;
    QPushButton *backBtn; // New
    QPushButton *undoBtn = nullptr;
    QPushButton *redoBtn = nullptr;
    QPushButton *restartBtn = nullptr;
    QLabel *objectiveLabel = nullptr;

    QStringList levelFiles;
    QStringList levelDescriptions;
    int currentLevel = -1;
    QString currentObjective;
    int currentMaxGates = -1;
    int currentMaxMoves = -1;
    QStringList currentBanned;
    bool editorMode = false;

    struct TutorialStep {
        QString text;
        bool hasCell = false;
        int r = -1;
        int c = -1;
    };

    QVector<TutorialStep> tutorialSteps;
    int tutorialStepIndex = 0;
    bool tutorialActive = false;
    QWidget *tutorialOverlay = nullptr;
    QLabel *tutorialTextLabel = nullptr;
    QPushButton *tutorialPrevBtn = nullptr;
    QPushButton *tutorialNextBtn = nullptr;
    QPushButton *tutorialSkipBtn = nullptr;
    QGraphicsRectItem *tutorialHighlight = nullptr;
    QTimer *tutorialPulseTimer = nullptr;
    bool tutorialPulseOn = false;

    // Gameplay features
    int consecutiveWins = 0;
    QLabel *comboLabel = nullptr;
    QLabel *statsLabel = nullptr;

    QTimer *animTimer = nullptr;
    int animStep = 0;
    bool animating = false;

    struct Action {
        int r;
        int c;
        Comp before;
        Comp after;
    };
    QVector<Action> undoStack;
    QVector<Action> redoStack;
    QVector<QPoint> incorrectOutputs;

    // Data
    Board board;
    EvalResult lastEval;
    CompType selectedType = CompType::Wire;
    int cellSize = 60;
    int moveCount = 0;

    // Methods
    void setupLoadingScreen();
    void setupStoryScreen();
    void setupStartScreen();
    void setupLevelSelectScreen();
    void setupGameScreen();
    void setupSettingsScreen();
    void setupHelpScreen();
    void setupCreditsScreen();
    void applyTheme();
    void loadPreferences();
    void savePreferences();
    void loadProfile();
    void saveProfile();
    void applySidebarState(bool animate);
    void toggleSidebarCollapsed();
    void openInGameMenu();
    QString levelIdForIndex(int idx) const;
    bool isTutorialLevel(int idx) const;
    int nonTutorialOrdinal(int idx) const;
    int prerequisiteLevelIndex(int idx) const;
    bool isLevelCompleted(int idx) const;
    bool isLevelUnlocked(int idx) const;
    int countPlacedGates() const;
    void animateIn(QWidget *w);
    void loadAvailableLevels();
    void rebuildLevelGrid();
    UiPalette currentPalette() const;
    
    void drawBoard();
    void placeAtScenePos(const QPointF &pos, CompType type);
    void showLevelSelect();
    void showSettings(); // New
    void showHelp();
    void showHelpFrom(QWidget *returnTo);
    void startGame(int levelIndex);
    void showStoryIntro();
    void showMainMenu();
    void showCredits();
    void showShop();
    void updateCoinsUi();
    void showCoinPop(int coinsEarned);
    void setupShopScreen();
    QString compTypeToString(CompType type);
    QString difficultyTag(int idx) const;
    QString absoluteLevelPath(const QString &p) const;
    void showWinParticles();
    void updateStatsDisplay();
    QString getAchievementMessage();

    // Story / intro
    QLabel *storyTextLabel = nullptr;
    QPushButton *storyNextBtn = nullptr;
    QPushButton *storySkipBtn = nullptr;
    QTimer *storyTypeTimer = nullptr;
    QString storyFullText;
    int storyTypePos = 0;
    QStringList storyUnlocks;

    void ensureTutorialOverlay();
    void startTutorialFromJson(const QJsonObject &obj);
    void stopTutorial();
    void renderTutorialStep();

private slots:
    void onEvaluateClicked();
    void onLoadClicked();
    void onSaveClicked();
    void onUndoClicked();
    void onRedoClicked();
    void onRestartClicked();
    void loadLevel(int index);
};

#endif
