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
#include "core.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    bool darkMode = true;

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

private:
    // UI Management
    QStackedWidget *stackedWidget;
    QWidget *startScreenWidget;
    QWidget *levelSelectWidget;
    QWidget *gameScreenWidget;
    QWidget *settingsWidget; // New

    // Start Screen Elements
    QLabel *titleLabel;
    QPushButton *playButton;
    QPushButton *settingsButton; // New
    QPushButton *quitButton;

    // Level Select Elements
    QWidget *levelGridWidget;
    QGridLayout *levelGridLayout = nullptr;
    QLabel *levelHintLabel = nullptr;
    QWidget *helpWidget = nullptr;

    // Game Screen Elements (Existing)
    QGraphicsView *view;
    QGraphicsScene *scene;
    QSoundEffect placeSound;
    QSoundEffect winSound;
    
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
    bool eduOverlay = true;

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

    // Fun gameplay features
    int consecutiveWins = 0;
    int totalStars = 0;
    int perfectSolutions = 0; // 3-star solutions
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
    QVector<QPoint> incorrectOutputs;

    // Data
    Board board;
    EvalResult lastEval;
    CompType selectedType = CompType::Wire;
    int cellSize = 60;
    int moveCount = 0;

    // Methods
    void setupStartScreen();
    void setupLevelSelectScreen();
    void setupGameScreen();
    void setupSettingsScreen(); // New
    void setupHelpScreen();
    void applyTheme();
    void animateIn(QWidget *w);
    void loadAvailableLevels();
    void rebuildLevelGrid();
    UiPalette currentPalette() const;
    
    void drawBoard();
    void placeAtScenePos(const QPointF &pos, CompType type);
    void showLevelSelect();
    void showSettings(); // New
    void showHelp();
    void startGame(int levelIndex);
    void showMainMenu();
    QString compTypeToString(CompType type);
    QString difficultyTag(int idx) const;
    QString absoluteLevelPath(const QString &p) const;
    void showWinParticles();
    void updateStatsDisplay();
    QString getAchievementMessage(int stars);

    void ensureTutorialOverlay();
    void startTutorialFromJson(const QJsonObject &obj);
    void stopTutorial();
    void renderTutorialStep();

private slots:
    void onEvaluateClicked();
    void onLoadClicked();
    void onSaveClicked();
    void onUndoClicked();
    void onRestartClicked();
    void loadLevel(int index);
};

#endif
