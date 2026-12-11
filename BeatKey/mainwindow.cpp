#include "mainwindow.h"
#include "mainmenuwidget.h"
#include "settingswidget.h"
#include "songselectwidget.h"
#include "editorhubwidget.h"
#include "beatmapeditorwidget.h"
#include "gameplaywidget.h"
#include "resultswidget.h"
#include "exitdialog.h"
#include "settingsmanager.h"
#include "audiomanager.h"
#include "theme.h"
#include "covermanager.h"

#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QCloseEvent>
#include <QIcon>
#include <QFile>
#include <QPainter>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QResizeEvent>
#include <QLayout>
#include <QGuiApplication>
#include <QScreen>

/**
 * @brief Transparent overlay widget that animates screen transitions inside QStackedWidget
 * without installing QGraphicsEffect instances on child screens.
 */
class ScreenTransitionOverlay : public QWidget
{
public:
    enum Mode {
        Mode_Forward,
        Mode_Return,
        Mode_Dismiss
    };

    explicit ScreenTransitionOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
        , m_anim(new QVariantAnimation(this))
        , m_mode(Mode_Forward)
        , m_progress(0.0)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        hide();

        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);

        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            m_progress = value.toReal();
            update();
        });
        connect(m_anim, &QVariantAnimation::finished, this, [this]() {
            m_oldShot = QPixmap();
            m_newShot = QPixmap();
            hide();
        });
    }

    void startForward(const QPixmap &oldShot, const QPixmap &newShot, int durationMs = 210)
    {
        if (oldShot.isNull() || newShot.isNull()) {
            stop();
            return;
        }
        m_anim->stop();
        m_mode = Mode_Forward;
        m_oldShot = oldShot;
        m_newShot = newShot;
        m_expectedSize = size();
        m_progress = 0.0;
        m_anim->setDuration(durationMs);
        show();
        raise();
        m_anim->start();
    }

    void startReturn(const QPixmap &oldShot, int durationMs = 140)
    {
        if (oldShot.isNull()) {
            stop();
            return;
        }
        m_anim->stop();
        m_mode = Mode_Return;
        m_oldShot = oldShot;
        m_newShot = QPixmap();
        m_expectedSize = size();
        m_progress = 0.0;
        m_anim->setDuration(durationMs);
        show();
        raise();
        m_anim->start();
    }

    void startDismiss(const QPixmap &oldShot, int durationMs = 190)
    {
        if (oldShot.isNull()) {
            stop();
            return;
        }
        m_anim->stop();
        m_mode = Mode_Dismiss;
        m_oldShot = oldShot;
        m_newShot = QPixmap();
        m_expectedSize = size();
        m_progress = 0.0;
        m_anim->setDuration(durationMs);
        show();
        raise();
        m_anim->start();
    }

    void stop()
    {
        m_anim->stop();
        m_oldShot = QPixmap();
        m_newShot = QPixmap();
        hide();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (!isVisible() || size() != m_expectedSize) {
            return;
        }

        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

        const qreal t = qBound(0.0, m_progress, 1.0);
        const qreal cx = width() * 0.5;
        const qreal cy = height() * 0.5;

        if (m_mode == Mode_Forward) {
            Theme::paintWindowBackground(&painter, rect());

            if (!m_oldShot.isNull()) {
                const qreal oldScale = 1.0 - 0.015 * t;
                const qreal oldDx = -28.0 * t;
                painter.save();
                painter.setOpacity(1.0 - t);
                painter.translate(cx + oldDx, cy);
                painter.scale(oldScale, oldScale);
                painter.translate(-cx, -cy);
                painter.drawPixmap(QPointF(0.0, 0.0), m_oldShot);
                painter.restore();
            }

            if (!m_newShot.isNull()) {
                const qreal newScale = 0.985 + 0.015 * t;
                const qreal newDx = 28.0 * (1.0 - t);
                painter.save();
                painter.setOpacity(t);
                painter.translate(cx + newDx, cy);
                painter.scale(newScale, newScale);
                painter.translate(-cx, -cy);
                painter.drawPixmap(QPointF(0.0, 0.0), m_newShot);
                painter.restore();
            }
        } else if (m_mode == Mode_Return) {
            if (!m_oldShot.isNull()) {
                const qreal oldScale = 1.0 - 0.015 * t;
                const qreal oldDx = 24.0 * t;
                painter.save();
                painter.setOpacity(1.0 - t);
                painter.translate(cx + oldDx, cy);
                painter.scale(oldScale, oldScale);
                painter.translate(-cx, -cy);
                painter.drawPixmap(QPointF(0.0, 0.0), m_oldShot);
                painter.restore();
            }
        } else {
            if (!m_oldShot.isNull()) {
                const qreal oldScale = 1.0 - 0.025 * t;
                const qreal oldDx = -30.0 * t;
                painter.save();
                painter.setOpacity(1.0 - t);
                painter.translate(cx + oldDx, cy);
                painter.scale(oldScale, oldScale);
                painter.translate(-cx, -cy);
                painter.drawPixmap(QPointF(0.0, 0.0), m_oldShot);
                painter.restore();
            }
        }
    }

    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (isVisible() && event->size() != m_expectedSize) {
            stop();
        }
    }

private:
    QVariantAnimation *m_anim;
    Mode m_mode;
    QPixmap m_oldShot;
    QPixmap m_newShot;
    QSize m_expectedSize;
    qreal m_progress;
};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_stackedWidget(new QStackedWidget(this))
    , m_mainMenuWidget(nullptr)
    , m_settingsWidget(nullptr)
    , m_songSelectWidget(nullptr)
    , m_editorHubWidget(nullptr)
    , m_editorWidget(nullptr)
    , m_gameplayWidget(nullptr)
    , m_resultsWidget(nullptr)
    , m_transitionOverlay(nullptr)
{
    setWindowTitle(QStringLiteral("BeatKey - Rhythm Game & Beatmap Studio"));

    if (QFile::exists(QStringLiteral(":/assets/images/icon_bk.png"))) {
        setWindowIcon(QIcon(QStringLiteral(":/assets/images/icon_bk.png")));
    }

    resize(1280, 720);
    setMinimumSize(960, 540);

    setupUi();

    // Check initial fullscreen setting
    updateFullscreenMode(SettingsManager::instance().isFullscreen());
    connect(&SettingsManager::instance(), &SettingsManager::fullscreenChanged,
            this, &MainWindow::updateFullscreenMode);
}

void MainWindow::setupUi()
{
    setCentralWidget(m_stackedWidget);

    m_mainMenuWidget = new MainMenuWidget(this);
    m_settingsWidget = new SettingsWidget(this);
    m_songSelectWidget = new SongSelectWidget(this);
    m_editorHubWidget = new EditorHubWidget(this);
    m_editorWidget = new BeatmapEditorWidget(this);
    m_gameplayWidget = new GameplayWidget(this);
    m_resultsWidget = new ResultsWidget(this);

    m_stackedWidget->addWidget(m_mainMenuWidget);       // Index 0: Screen_MainMenu
    m_stackedWidget->addWidget(m_settingsWidget);       // Index 1: Screen_Settings
    m_stackedWidget->addWidget(m_songSelectWidget);     // Index 2: Screen_SongSelect
    m_stackedWidget->addWidget(m_editorHubWidget);      // Index 3: Screen_EditorHub
    m_stackedWidget->addWidget(m_editorWidget);         // Index 4: Screen_Editor
    m_stackedWidget->addWidget(m_gameplayWidget);       // Index 5: Screen_Gameplay
    m_stackedWidget->addWidget(m_resultsWidget);        // Index 6: Screen_Results

    // Main menu navigation
    connect(m_mainMenuWidget, &MainMenuWidget::playRequested, this, [this]() {
        switchToScreen(Screen_SongSelect);
    });
    connect(m_mainMenuWidget, &MainMenuWidget::editorRequested, this, [this]() {
        switchToScreen(Screen_EditorHub);
    });
    connect(m_mainMenuWidget, &MainMenuWidget::settingsRequested, this, [this]() {
        m_settingsWidget->loadFromSettingsManager();
        switchToScreen(Screen_Settings);
    });
    connect(m_mainMenuWidget, &MainMenuWidget::exitSequenceStarted, this, [this]() {
        m_isExiting = true;
        if (m_transitionOverlay) {
            m_transitionOverlay->stop();
        }
    });
    connect(m_mainMenuWidget, &MainMenuWidget::exitRequested, this, &MainWindow::handleExitRequest);

    // Settings back navigation
    connect(m_settingsWidget, &SettingsWidget::backRequested, this, [this]() {
        switchToScreen(Screen_MainMenu);
    });

    // Song select navigation
    connect(m_songSelectWidget, &SongSelectWidget::backRequested, this, [this]() {
        switchToScreen(Screen_MainMenu);
    });
    connect(m_songSelectWidget, &SongSelectWidget::playMapRequested, this, [this](const Beatmap &map) {
        if (map.notes.isEmpty() || map.totalNotes() == 0) {
            CoverManager::showMediaErrorDialog(
                this,
                QStringLiteral("Карта пуста"),
                QStringLiteral("В этой карте нет нот для игры.\nДобавьте ноты в редакторе карт перед началом игры.")
            );
            return;
        }
        m_gameplayWidget->startMap(map);
        switchToScreen(Screen_Gameplay);
    });

    // Gameplay navigation
    connect(m_gameplayWidget, &GameplayWidget::gameplayFinished, this, [this](const GameResult &result) {
        m_resultsWidget->displayResult(result);
        switchToScreen(Screen_Results);
    });
    connect(m_gameplayWidget, &GameplayWidget::exitRequested, this, [this]() {
        switchToScreen(Screen_SongSelect);
    });

    // Results navigation
    connect(m_resultsWidget, &ResultsWidget::retryRequested, this, [this](const Beatmap &map) {
        if (map.notes.isEmpty() || map.totalNotes() == 0) {
            CoverManager::showMediaErrorDialog(
                this,
                QStringLiteral("Карта пуста"),
                QStringLiteral("В этой карте нет нот для игры.\nДобавьте ноты в редакторе карт перед началом игры.")
            );
            switchToScreen(Screen_SongSelect);
            return;
        }
        m_gameplayWidget->startMap(map);
        switchToScreen(Screen_Gameplay);
    });
    connect(m_resultsWidget, &ResultsWidget::exitRequested, this, [this]() {
        switchToScreen(Screen_SongSelect);
    });




    // Editor hub navigation
    connect(m_editorHubWidget, &EditorHubWidget::backRequested, this, [this]() {
        switchToScreen(Screen_MainMenu);
    });
    connect(m_editorHubWidget, &EditorHubWidget::createMapRequested, this, [this](const Beatmap &map, const QString &audioPath, const QString &coverPath) {
        m_editorWidget->loadBeatmap(map, audioPath, coverPath);
        switchToScreen(Screen_Editor);
    });
    connect(m_editorHubWidget, &EditorHubWidget::editMapRequested, this, [this](const Beatmap &map) {
        qDebug() << "[MainWindow] editMapRequested for:" << map.meta.title << "audioPath:" << map.extractedAudioPath;
        m_editorWidget->loadBeatmap(map, map.extractedAudioPath, QString());
        qDebug() << "[MainWindow] loadBeatmap completed, switching screen";
        switchToScreen(Screen_Editor);
        qDebug() << "[MainWindow] switchToScreen completed";
    });

    // Editor canvas navigation
    connect(m_editorWidget, &BeatmapEditorWidget::backRequested, this, [this]() {
        m_editorWidget->stopPlayback();
        switchToScreen(Screen_EditorHub);
        m_editorHubWidget->refreshMapList();
    });

    m_stackedWidget->setCurrentIndex(Screen_MainMenu);

    m_transitionOverlay = new ScreenTransitionOverlay(m_stackedWidget);
    m_transitionOverlay->setGeometry(m_stackedWidget->rect());

    scheduleHubWarmup();
}

QWidget* MainWindow::createPlaceholderScreen(const QString &title, const QString &description)
{
    auto *widget = new QWidget(this);
    widget->setStyleSheet(QStringLiteral(
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #120c22, stop:1 #1c1034);"
    ));

    auto *layout = new QVBoxLayout(widget);
    layout->setContentsMargins(40, 40, 40, 40);
    layout->setAlignment(Qt::AlignCenter);
    layout->setSpacing(20);

    auto *backBtn = new QPushButton(QStringLiteral("← Главное меню"), widget);
    backBtn->setCursor(Qt::PointingHandCursor);
    backBtn->setStyleSheet(Theme::secondaryButtonStyle());
    connect(backBtn, &QPushButton::clicked, this, [this]() {
        switchToScreen(Screen_MainMenu);
    });

    auto *titleLabel = new QLabel(title, widget);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet(QStringLiteral(
        "font-family: 'Segoe UI', sans-serif;"
        "font-size: 28px;"
        "font-weight: bold;"
        "color: #ffffff;"
    ));

    auto *descLabel = new QLabel(description, widget);
    descLabel->setAlignment(Qt::AlignCenter);
    descLabel->setStyleSheet(QStringLiteral(
        "font-family: 'Segoe UI', sans-serif;"
        "font-size: 15px;"
        "color: #a09cb0;"
        "line-height: 1.5;"
    ));

    layout->addWidget(backBtn, 0, Qt::AlignLeft);
    layout->addStretch(1);
    layout->addWidget(titleLabel);
    layout->addWidget(descLabel);
    layout->addStretch(2);

    return widget;
}

void MainWindow::switchToScreen(ScreenIndex index)
{
    if (m_isExiting) {
        return;
    }

    const int prevIndex = m_stackedWidget->currentIndex();
    const bool animateForward = (prevIndex == Screen_MainMenu) &&
        (index == Screen_SongSelect || index == Screen_EditorHub || index == Screen_Settings);
    const bool animateDismiss = ((prevIndex == Screen_SongSelect || prevIndex == Screen_Results) && index == Screen_Gameplay) ||
        (prevIndex == Screen_EditorHub && index == Screen_Editor) ||
        (prevIndex == Screen_Gameplay && index == Screen_Results);
    const bool animateReturn = (prevIndex != Screen_MainMenu && index == Screen_MainMenu) ||
        ((prevIndex == Screen_Gameplay || prevIndex == Screen_Results) && index == Screen_SongSelect) ||
        (prevIndex == Screen_Editor && index == Screen_EditorHub);

    if (m_transitionOverlay) {
        m_transitionOverlay->stop();
    }

    QPixmap oldShot;
    if ((animateForward || animateDismiss || animateReturn) && prevIndex != static_cast<int>(index)) {
        if (QWidget *prevWidget = m_stackedWidget->currentWidget()) {
            oldShot = prevWidget->grab();
        }
    }

    if (index == Screen_Editor || index == Screen_Gameplay) {
        AudioManager::instance().stopMusic();
    } else if (prevIndex == Screen_Editor) {
        m_editorWidget->stopPlayback();
        if (index == Screen_MainMenu) {
            AudioManager::instance().playMenuMusic();
        }
    } else if (prevIndex == Screen_Gameplay) {
        m_gameplayWidget->stopGame();
        if (index == Screen_SongSelect) {
            m_songSelectWidget->refreshSongList();
        } else if (index == Screen_MainMenu) {
            AudioManager::instance().playMenuMusic();
        }
    } else if (prevIndex == Screen_Results) {
        AudioManager::instance().stopClearSound();
        if (index == Screen_SongSelect) {
            m_songSelectWidget->refreshSongList();
        } else if (index == Screen_MainMenu) {
            AudioManager::instance().playMenuMusic();
        }
    } else if (index == Screen_MainMenu) {
        AudioManager::instance().playMenuMusic();
    }

    m_stackedWidget->setCurrentIndex(static_cast<int>(index));

    if (index == Screen_Editor) {
        m_editorWidget->setFocus();
        m_editorWidget->update();
    } else if (index == Screen_Gameplay) {
        m_gameplayWidget->setFocus();
        m_gameplayWidget->update();
    } else if (index == Screen_Results) {
        m_resultsWidget->setFocus();
        m_resultsWidget->update();
    }

    if (m_transitionOverlay && !oldShot.isNull()) {
        m_transitionOverlay->setGeometry(m_stackedWidget->rect());
        if (animateForward) {
            QWidget *nextWidget = m_stackedWidget->widget(static_cast<int>(index));
            if (nextWidget) {
                nextWidget->ensurePolished();
                if (nextWidget->layout()) {
                    nextWidget->layout()->activate();
                }
                const QPixmap newShot = nextWidget->grab();
                m_transitionOverlay->startForward(oldShot, newShot, 210);
            }
        } else if (animateDismiss) {
            m_transitionOverlay->startDismiss(oldShot, (index == Screen_Results) ? 160 : 190);
        } else if (animateReturn) {
            m_transitionOverlay->startReturn(oldShot, (index == Screen_MainMenu) ? 140 : 170);
        }
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_transitionOverlay && m_stackedWidget) {
        m_transitionOverlay->setGeometry(m_stackedWidget->rect());
    }
}




















void MainWindow::warmUpScreen(QWidget *widget)
{
    if (!widget || !m_stackedWidget || m_stackedWidget->currentWidget() == widget) {
        return;
    }

    QSize targetSize = m_stackedWidget->size();
    if (SettingsManager::instance().isFullscreen()) {
        if (QScreen *scr = QGuiApplication::primaryScreen()) {
            targetSize = scr->geometry().size();
        }
    } else if (targetSize.isEmpty()) {
        targetSize = QSize(1280, 720);
    }

    widget->resize(targetSize);
    widget->ensurePolished();
    const QList<QWidget*> children = widget->findChildren<QWidget*>();
    for (QWidget *child : children) {
        child->ensurePolished();
    }
    if (widget->layout()) {
        widget->layout()->activate();
    }
    const QPixmap warmShot = widget->grab();
    Q_UNUSED(warmShot);
}

void MainWindow::scheduleHubWarmup()
{
    if (m_hubsWarmed || m_isExiting) {
        return;
    }
    m_hubsWarmed = true;

    if (m_settingsWidget) {
        m_settingsWidget->loadFromSettingsManager();
        warmUpScreen(m_settingsWidget);
    }
    if (m_songSelectWidget) {
        m_songSelectWidget->preloadSongs();
        warmUpScreen(m_songSelectWidget);
    }
    if (m_editorHubWidget) {
        m_editorHubWidget->preloadMaps();
        warmUpScreen(m_editorHubWidget);
    }
    if (m_resultsWidget) {
        warmUpScreen(m_resultsWidget);
    }
}

void MainWindow::updateFullscreenMode(bool fullscreen)
{
    if (fullscreen) {
        showFullScreen();
    } else {
        showNormal();
        resize(1280, 720);
    }
}

void MainWindow::handleExitRequest()
{
    m_skipExitDialog = true;
    close();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (m_skipExitDialog || m_isExiting) {
        SettingsManager::instance().saveSettings();
        if (m_editorWidget) {
            m_editorWidget->stopPlayback();
        }
        AudioManager::instance().cleanup();
        event->accept();
        return;
    }

    ExitDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        SettingsManager::instance().saveSettings();
        if (m_editorWidget) {
            m_editorWidget->stopPlayback();
        }
        AudioManager::instance().cleanup();
        event->accept();
    } else {
        event->ignore();
    }
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (m_isExiting) {
        event->ignore();
        return;
    }

    const bool isIntroSkipKey = (event->key() == Qt::Key_Space
        || event->key() == Qt::Key_Escape
        || event->key() == Qt::Key_Return
        || event->key() == Qt::Key_Enter
        || event->key() == Qt::Key_Tab
        || event->key() == Qt::Key_Backspace);
    if (isIntroSkipKey && !event->isAutoRepeat()
        && m_stackedWidget->currentIndex() == Screen_MainMenu
        && m_mainMenuWidget && m_mainMenuWidget->isIntroFlybyRunning()) {
        m_mainMenuWidget->skipIntroAnimation();
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Escape) {
        if (m_stackedWidget->currentIndex() == Screen_Gameplay) {
            // GameplayWidget обрабатывает Escape самостоятельно для вызова паузы
            QMainWindow::keyPressEvent(event);
            return;
        }

        if (m_stackedWidget->currentIndex() == Screen_Results) {
            switchToScreen(Screen_SongSelect);
            event->accept();
            return;
        }
        if (m_stackedWidget->currentIndex() == Screen_Editor) {
            m_editorWidget->maybeSaveAndExit();
            event->accept();
            return;
        }

        if (m_stackedWidget->currentIndex() != Screen_MainMenu) {
            if (m_stackedWidget->currentIndex() == Screen_SongSelect ||
                m_stackedWidget->currentIndex() == Screen_EditorHub) {
                AudioManager::instance().playMenuMusic();
            }
            switchToScreen(Screen_MainMenu);
            event->accept();
            return;
        } else {
            if (m_mainMenuWidget) {
                m_mainMenuWidget->toggleExitPrompt();
            }
            event->accept();
            return;
        }
    }

    QMainWindow::keyPressEvent(event);
}
