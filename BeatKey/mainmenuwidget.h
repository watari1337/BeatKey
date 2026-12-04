#ifndef MAINMENUWIDGET_H
#define MAINMENUWIDGET_H

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QPixmap>
#include <QVector>

class QVariantAnimation;
class QResizeEvent;
class MainMenuLogoWidget;
class MainMenuButton;
class AnimatedSubtitleWidget;
class MenuScreenVeilOverlay;

/**
 * @brief MainMenuWidget is the primary navigation hub of BeatKey.
 *
 * Implements the 4 core menu options defined in the TZ:
 * 1. Играть (Play / Song Selection)
 * 2. Редактор (Beatmap Editor)
 * 3. Настройки (Settings)
 * 4. Выход (Exit game)
 */
class MainMenuWidget : public QWidget
{
    Q_OBJECT

public:
    explicit MainMenuWidget(QWidget *parent = nullptr);
    ~MainMenuWidget() override = default;

    bool isIntroFlybyRunning() const;

public slots:
    void refreshProfileInfo();
    void playIntroAnimation();
    void skipIntroAnimation();
    void playReturnAnimation();
    void toggleExitPrompt();
    void closeExitPromptImmediate();

signals:
    void playRequested();
    void editorRequested();
    void settingsRequested();
    void introAnimationFinished();
    void exitSequenceStarted();
    void exitRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void setupUi();
    void applyEntranceProgress(qreal progress, bool isInitialIntro);
    void openExitPrompt();
    void cancelExitPrompt();
    void beginExitSequence();
    void applyExitDrawerProgress(qreal progress);

    QLabel *m_playerLabel;
    QPixmap m_backgroundPixmap;
    QPixmap m_scaledBackground;
    QSize m_scaledBgSize;
    qreal m_scaledBgDpr = 0.0;
    QPixmap m_logoPixmap;
    MainMenuLogoWidget *m_logoWidget;
    AnimatedSubtitleWidget *m_subtitleWidget;
    QVector<MainMenuButton*> m_menuButtons;
    MainMenuButton *m_exitBtn;
    QWidget *m_exitDrawer;
    MainMenuButton *m_confirmExitBtn;
    MainMenuButton *m_cancelExitBtn;
    MenuScreenVeilOverlay *m_veilOverlay;
    QVariantAnimation *m_entranceAnim;
    QVariantAnimation *m_exitDrawerAnim;
    QVariantAnimation *m_exitFadeAnim;
    bool m_hasPlayedIntro = false;
    bool m_playingInitialIntro = false;
    bool m_menuMusicStartedInIntro = false;
    qreal m_entranceProgress = 0.0;
    bool m_exitPromptOpen = false;
    bool m_isExiting = false;
    qreal m_exitDrawerProgress = 0.0;
};

#endif // MAINMENUWIDGET_H
