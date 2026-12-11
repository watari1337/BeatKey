#include "gameplaywidget.h"
#include "settingsmanager.h"
#include "audiomanager.h"
#include "covermanager.h"
#include "theme.h"

#include <QPainter>
#include <QPaintEvent>
#include <QKeyEvent>
#include <QResizeEvent>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QGraphicsDropShadowEffect>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QDir>
#include <QFile>
#include <QCoreApplication>
#include <cmath>
#include <algorithm>

// ============================================================================
// AnimatedGameplayOverlay: единый базовый оверлей с плавной анимацией и затемнением
// ============================================================================
class AnimatedGameplayOverlay : public QWidget
{
public:
    enum Mode { Mode_Opening, Mode_ClosingResume, Mode_ClosingRestart };

    explicit AnimatedGameplayOverlay(GameplayWidget *gameplay)
        : QWidget(gameplay)
        , m_gameplay(gameplay)
        , m_mode(Mode_Opening)
        , m_isClosing(false)
        , m_suppressBackdrop(false)
        , m_suppressBackdropPaint(false)
        , m_animProgress(0.0)
        , m_anim(new QVariantAnimation(this))
    {
        setFocusPolicy(Qt::StrongFocus);
        setAttribute(Qt::WA_NoSystemBackground, true);
        hide();

        m_anim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_animProgress = qBound(0.0, v.toReal(), 1.0);
            update();
        });
        connect(m_anim, &QVariantAnimation::finished, this, [this]() {
            m_cardsLayerShot = QPixmap();
            if (m_mode == Mode_Opening) {
                setCardsVisible(true);
                setFocus();
                update();
            } else {
                onClosingFinished(m_mode);
            }
        });
    }

    void openAnimated(int durationMs = 180)
    {
        if (!m_gameplay) return;
        m_isClosing = false;
        m_mode = Mode_Opening;
        setGeometry(m_gameplay->rect());
        updatePositions();
        show();
        raise();
        setFocus();

        captureCardsSnapshot();
        setCardsVisible(false);

        m_anim->stop();
        m_animProgress = 0.0;
        m_anim->setDuration(durationMs);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->start();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        updatePositions();
        if (m_anim->state() == QAbstractAnimation::Running) {
            m_cardsLayerShot = QPixmap();
        }
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_suppressBackdrop) {
            return;
        }

        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        const qreal t = qBound(0.0, m_animProgress, 1.0);

        if (!m_suppressBackdropPaint) {
            if (m_mode == Mode_ClosingRestart) {
                // Плавно переходим от затемнения паузы/поражения к стартовому затемнению игры (10,6,20,110)
                const int r = qRound(10.0 + (Theme::Colors::PauseOverlayDim.red()   - 10.0) * t);
                const int g = qRound(6.0  + (Theme::Colors::PauseOverlayDim.green() - 6.0)  * t);
                const int b = qRound(20.0 + (Theme::Colors::PauseOverlayDim.blue()  - 20.0) * t);
                const int a = qRound(110.0 + (Theme::Colors::PauseOverlayDim.alpha() - 110.0) * t);
                p.fillRect(rect(), QColor(r, g, b, a));
            } else if (m_mode == Mode_ClosingResume) {
                // Плавно переходим к уровню затемнения обратного отсчета CountdownOverlayDim
                const QColor &from = Theme::Colors::PauseOverlayDim;
                const QColor &to   = Theme::Colors::CountdownOverlayDim;
                const int r = qRound(to.red()   + (from.red()   - to.red())   * t);
                const int g = qRound(to.green() + (from.green() - to.green()) * t);
                const int b = qRound(to.blue()  + (from.blue()  - to.blue())  * t);
                const int a = qRound(to.alpha() + (from.alpha() - to.alpha()) * t);
                p.fillRect(rect(), QColor(r, g, b, a));
            } else {
                QColor dim = Theme::Colors::PauseOverlayDim;
                dim.setAlpha(qRound(dim.alpha() * t));
                p.fillRect(rect(), dim);
            }
        }

        if (!m_cardsLayerShot.isNull()) {
            const qreal slideY = 18.0 * (1.0 - t);
            p.setOpacity(t);
            p.drawPixmap(QPointF(0.0, slideY), m_cardsLayerShot);
        }
    }

    void beginClose(Mode mode, int durationMs)
    {
        if (m_isClosing) {
            return;
        }
        m_isClosing = true;
        m_mode = mode;

        if (m_cardsLayerShot.isNull()) {
            captureCardsSnapshot();
        }
        setCardsVisible(false);

        m_anim->stop();
        m_anim->setDuration(durationMs);
        m_anim->setStartValue(m_animProgress);
        m_anim->setEndValue(0.0);
        m_anim->start();
    }

    void captureCardsSnapshot()
    {
        setCardsVisible(true);
        updatePositions();

        const qreal dpr = devicePixelRatioF();
        QPixmap shot(QSize(qRound(width() * dpr), qRound(height() * dpr)));
        shot.setDevicePixelRatio(dpr);
        shot.fill(Qt::transparent);

        m_suppressBackdrop = true;
        render(&shot, QPoint(0, 0), QRegion(), QWidget::DrawChildren);
        m_suppressBackdrop = false;

        m_cardsLayerShot = shot;
    }

    virtual void updatePositions() = 0;
    virtual void setCardsVisible(bool visible) = 0;
    virtual void onClosingFinished(Mode mode) = 0;

    GameplayWidget *m_gameplay;
    Mode m_mode;
    bool m_isClosing;
    bool m_suppressBackdrop;
    bool m_suppressBackdropPaint;
    qreal m_animProgress;
    QVariantAnimation *m_anim;
    QPixmap m_cardsLayerShot;
};

// ============================================================================
// InGamePauseOverlay Implementation (встроенный оверлей паузы без отдельного окна)
// ============================================================================
class InGamePauseOverlay : public AnimatedGameplayOverlay
{
public:
    explicit InGamePauseOverlay(GameplayWidget *gameplay)
        : AnimatedGameplayOverlay(gameplay)
        , m_isDraggingBgSlider(false)
        , m_centerCard(nullptr)
        , m_bgCard(nullptr)
        , m_previewTimer(new QTimer(this))
    {
        m_previewTimer->setSingleShot(true);
        connect(m_previewTimer, &QTimer::timeout, this, [this]() {
            setBgPreviewMode(false);
        });

        buildUi();
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            m_previewTimer->stop();
            setBgPreviewMode(false);
            beginClose(Mode_ClosingResume, 155);
            event->accept();
            return;
        }
        AnimatedGameplayOverlay::keyPressEvent(event);
    }

    void updatePositions() override
    {
        if (m_centerCard) {
            int cx = (width() - m_centerCard->width()) / 2;
            int cy = (height() - m_centerCard->height()) / 2;
            m_centerCard->move(cx, cy);
        }
        if (m_bgCard) {
            int bx = 28;
            int by = height() - m_bgCard->height() - 28;
            m_bgCard->move(bx, by);
        }
    }

    void setCardsVisible(bool visible) override
    {
        if (m_centerCard) m_centerCard->setVisible(visible && !m_isDraggingBgSlider);
        if (m_bgCard) m_bgCard->setVisible(visible);
    }

    void onClosingFinished(Mode mode) override
    {
        if (!m_gameplay) {
            hide();
            return;
        }
        if (mode == Mode_ClosingResume) {
            m_gameplay->handlePauseResumeReady();
        } else if (mode == Mode_ClosingRestart) {
            m_gameplay->handlePauseRestartReady();
        }
    }

private:
    void setBgPreviewMode(bool preview)
    {
        if (m_isDraggingBgSlider == preview) return;
        m_isDraggingBgSlider = preview;
        m_suppressBackdropPaint = preview;
        if (m_centerCard) {
            m_centerCard->setVisible(!preview);
        }
        update();
    }

    void buildUi()
    {
        // 1. Центральная карточка: Заголовок "ПАУЗА", 3 кнопки и настройки звука
        m_centerCard = new QWidget(this);
        m_centerCard->setObjectName(QStringLiteral("pauseCenterCard"));
        m_centerCard->setStyleSheet(Theme::pauseCenterCardStyle());
        m_centerCard->setFixedSize(500, 340);

        auto *shadow = new QGraphicsDropShadowEffect(m_centerCard);
        shadow->setBlurRadius(30);
        shadow->setColor(QColor(0, 0, 0, 200));
        shadow->setOffset(0, 8);
        m_centerCard->setGraphicsEffect(shadow);

        auto *centerLayout = new QVBoxLayout(m_centerCard);
        centerLayout->setContentsMargins(28, 22, 28, 24);
        centerLayout->setSpacing(12);

        auto *titleLabel = new QLabel(QStringLiteral("ПАУЗА"), m_centerCard);
        titleLabel->setAlignment(Qt::AlignCenter);
        titleLabel->setStyleSheet(Theme::dialogTitleStyle());
        centerLayout->addWidget(titleLabel);

        auto *buttonsLayout = new QHBoxLayout();
        buttonsLayout->setSpacing(10);

        auto *resumeBtn = new QPushButton(QStringLiteral("Продолжить"), m_centerCard);
        resumeBtn->setCursor(Qt::PointingHandCursor);
        resumeBtn->setStyleSheet(Theme::primaryButtonStyle());
        resumeBtn->setFixedHeight(38);
        connect(resumeBtn, &QPushButton::clicked, this, [this]() {
            m_previewTimer->stop();
            setBgPreviewMode(false);
            beginClose(Mode_ClosingResume, 155);
        });
        buttonsLayout->addWidget(resumeBtn);

        auto *retryBtn = new QPushButton(QStringLiteral("Начать заново"), m_centerCard);
        retryBtn->setCursor(Qt::PointingHandCursor);
        retryBtn->setStyleSheet(Theme::secondaryButtonStyle());
        retryBtn->setFixedHeight(38);
        connect(retryBtn, &QPushButton::clicked, this, [this]() {
            m_previewTimer->stop();
            setBgPreviewMode(false);
            AudioManager::instance().playClickSound();
            beginClose(Mode_ClosingRestart, 175);
        });
        buttonsLayout->addWidget(retryBtn);

        auto *exitBtn = new QPushButton(QStringLiteral("К выбору карт"), m_centerCard);
        exitBtn->setCursor(Qt::PointingHandCursor);
        exitBtn->setStyleSheet(Theme::dangerButtonStyle());
        exitBtn->setFixedHeight(38);
        connect(exitBtn, &QPushButton::clicked, this, [this]() {
            if (m_isClosing) return;
            m_isClosing = true;
            m_previewTimer->stop();
            setBgPreviewMode(false);
            AudioManager::instance().playClickSound();
            // Оставляем оверлей полностью видимым на момент захвата кадра переходом MainWindow
            if (m_gameplay) {
                m_gameplay->handlePauseExitRequested();
            }
        });
        buttonsLayout->addWidget(exitBtn);

        centerLayout->addLayout(buttonsLayout);
        centerLayout->addSpacing(4);

        auto *soundHeader = new QLabel(QStringLiteral("Настройки звука"), m_centerCard);
        soundHeader->setStyleSheet(Theme::accentLabelStyle());
        centerLayout->addWidget(soundHeader);

        auto addSoundSliderRow = [&](const QString &name, int val, int minV, int maxV, auto onChange) {
            auto *lbl = new QLabel(QStringLiteral("%1: %2%").arg(name).arg(val), m_centerCard);
            lbl->setStyleSheet(Theme::secondaryLabelStyle());
            auto *slider = new QSlider(Qt::Horizontal, m_centerCard);
            slider->setRange(minV, maxV);
            slider->setValue(val);
            slider->setStyleSheet(Theme::sliderStyle());
            connect(slider, &QSlider::valueChanged, m_centerCard, [lbl, name, onChange](int v) {
                lbl->setText(QStringLiteral("%1: %2%").arg(name).arg(v));
                onChange(v);
            });
            centerLayout->addWidget(lbl);
            centerLayout->addWidget(slider);
        };

        auto &mgr = SettingsManager::instance();
        addSoundSliderRow(QStringLiteral("Общая громкость"), mgr.masterVolume(), 0, 100, [&mgr](int v) {
            mgr.setMasterVolume(v);
        });
        addSoundSliderRow(QStringLiteral("Музыка"), mgr.musicVolume(), 0, 100, [&mgr](int v) {
            mgr.setMusicVolume(v);
        });
        addSoundSliderRow(QStringLiteral("Эффекты"), mgr.sfxVolume(), 0, 100, [&mgr](int v) {
            mgr.setSfxVolume(v);
        });

        // 2. Карточка в левом нижнем углу: Настройки фона с почти прозрачным фоном
        m_bgCard = new QWidget(this);
        m_bgCard->setObjectName(QStringLiteral("pauseGlassCard"));
        m_bgCard->setStyleSheet(Theme::pauseGlassCardStyle());
        m_bgCard->setFixedSize(320, 240);

        auto *bgShadow = new QGraphicsDropShadowEffect(m_bgCard);
        bgShadow->setBlurRadius(20);
        bgShadow->setColor(QColor(0, 0, 0, 140));
        bgShadow->setOffset(0, 4);
        m_bgCard->setGraphicsEffect(bgShadow);

        auto *bgLayout = new QVBoxLayout(m_bgCard);
        bgLayout->setContentsMargins(16, 12, 16, 14);
        bgLayout->setSpacing(4);

        auto *bgHeader = new QLabel(QStringLiteral("Отображение фона"), m_bgCard);
        bgHeader->setStyleSheet(Theme::accentLabelStyle());
        bgLayout->addWidget(bgHeader);

        auto setupBgSlider = [this](QSlider *slider) {
            connect(slider, &QSlider::sliderPressed, this, [this]() {
                m_previewTimer->stop();
                setBgPreviewMode(true);
            });
            connect(slider, &QSlider::sliderReleased, this, [this]() {
                m_previewTimer->stop();
                setBgPreviewMode(false);
            });
        };

        // Затемнение
        {
            auto *lbl = new QLabel(QStringLiteral("Затемнение: %1%").arg(m_gameplay->bgDimPercent()), m_bgCard);
            lbl->setStyleSheet(Theme::secondaryLabelStyle());
            auto *slider = new QSlider(Qt::Horizontal, m_bgCard);
            slider->setRange(0, 100);
            slider->setValue(m_gameplay->bgDimPercent());
            slider->setStyleSheet(Theme::sliderStyle());
            setupBgSlider(slider);
            connect(slider, &QSlider::valueChanged, m_bgCard, [this, lbl](int v) {
                lbl->setText(QStringLiteral("Затемнение: %1%").arg(v));
                m_gameplay->setBgDimPercent(v);
                SettingsManager::instance().setBgDimPercent(v);
                SettingsManager::instance().saveSettings();
                if (!m_isDraggingBgSlider) {
                    setBgPreviewMode(true);
                }
                m_previewTimer->start(600);
            });
            bgLayout->addWidget(lbl);
            bgLayout->addWidget(slider);
        }

        // Размытие
        {
            auto *lbl = new QLabel(QStringLiteral("Размытие: %1 px").arg(m_gameplay->bgBlurRadius()), m_bgCard);
            lbl->setStyleSheet(Theme::secondaryLabelStyle());
            auto *slider = new QSlider(Qt::Horizontal, m_bgCard);
            slider->setRange(0, 20);
            slider->setValue(m_gameplay->bgBlurRadius());
            slider->setStyleSheet(Theme::sliderStyle());
            setupBgSlider(slider);
            connect(slider, &QSlider::valueChanged, m_bgCard, [this, lbl](int v) {
                lbl->setText(QStringLiteral("Размытие: %1 px").arg(v));
                m_gameplay->setBgBlurRadius(v);
                SettingsManager::instance().setBgBlurRadius(v);
                SettingsManager::instance().saveSettings();
                if (!m_isDraggingBgSlider) {
                    setBgPreviewMode(true);
                }
                m_previewTimer->start(600);
            });
            bgLayout->addWidget(lbl);
            bgLayout->addWidget(slider);
        }

        // Приглушение насыщенности
        {
            auto *lbl = new QLabel(QStringLiteral("Приглушение цвета: %1%").arg(m_gameplay->bgDesatPercent()), m_bgCard);
            lbl->setStyleSheet(Theme::secondaryLabelStyle());
            auto *slider = new QSlider(Qt::Horizontal, m_bgCard);
            slider->setRange(0, 100);
            slider->setValue(m_gameplay->bgDesatPercent());
            slider->setStyleSheet(Theme::sliderStyle());
            setupBgSlider(slider);
            connect(slider, &QSlider::valueChanged, m_bgCard, [this, lbl](int v) {
                lbl->setText(QStringLiteral("Приглушение цвета: %1%").arg(v));
                m_gameplay->setBgDesatPercent(v);
                SettingsManager::instance().setBgDesatPercent(v);
                SettingsManager::instance().saveSettings();
                if (!m_isDraggingBgSlider) {
                    setBgPreviewMode(true);
                }
                m_previewTimer->start(600);
            });
            bgLayout->addWidget(lbl);
            bgLayout->addWidget(slider);
        }

        // Виньетка
        {
            auto *lbl = new QLabel(QStringLiteral("Виньетка: %1%").arg(m_gameplay->bgVignettePercent()), m_bgCard);
            lbl->setStyleSheet(Theme::secondaryLabelStyle());
            auto *slider = new QSlider(Qt::Horizontal, m_bgCard);
            slider->setRange(0, 100);
            slider->setValue(m_gameplay->bgVignettePercent());
            slider->setStyleSheet(Theme::sliderStyle());
            setupBgSlider(slider);
            connect(slider, &QSlider::valueChanged, m_bgCard, [this, lbl](int v) {
                lbl->setText(QStringLiteral("Виньетка: %1%").arg(v));
                m_gameplay->setBgVignettePercent(v);
                SettingsManager::instance().setBgVignettePercent(v);
                SettingsManager::instance().saveSettings();
                if (!m_isDraggingBgSlider) {
                    setBgPreviewMode(true);
                }
                m_previewTimer->start(600);
            });
            bgLayout->addWidget(lbl);
            bgLayout->addWidget(slider);
        }
    }

    bool m_isDraggingBgSlider;
    QWidget *m_centerCard;
    QWidget *m_bgCard;
    QTimer *m_previewTimer;
};

// ============================================================================
// InGameFailOverlay Implementation (TZ 4.7.9)
// Встроенный оверлей поражения при HP <= 0 с плавным появлением и переходом
// ============================================================================
class InGameFailOverlay : public AnimatedGameplayOverlay
{
public:
    InGameFailOverlay(GameplayWidget *gameplay, int score, double accuracy, int maxCombo)
        : AnimatedGameplayOverlay(gameplay)
        , m_card(nullptr)
    {
        buildUi(score, accuracy, maxCombo);
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            if (!m_isClosing) {
                m_isClosing = true;
                AudioManager::instance().playClickSound();
                if (m_gameplay) {
                    m_gameplay->handleFailExitRequested();
                }
            }
            event->accept();
            return;
        }
        AnimatedGameplayOverlay::keyPressEvent(event);
    }

    void updatePositions() override
    {
        if (m_card) {
            const int cx = (width() - m_card->width()) / 2;
            const int cy = (height() - m_card->height()) / 2 + 18;
            m_card->move(cx, cy);
        }
    }

    void setCardsVisible(bool visible) override
    {
        if (m_card) m_card->setVisible(visible);
    }

    void onClosingFinished(Mode mode) override
    {
        if (mode == Mode_ClosingRestart && m_gameplay) {
            m_gameplay->handleFailRestartReady();
        }
    }

private:
    void buildUi(int score, double accuracy, int maxCombo)
    {
        m_card = new QWidget(this);
        m_card->setObjectName(QStringLiteral("failDialogContainer"));
        m_card->setStyleSheet(Theme::failDialogContainerStyle());
        m_card->setFixedSize(500, 310);

        auto *shadow = new QGraphicsDropShadowEffect(m_card);
        shadow->setBlurRadius(35);
        shadow->setColor(QColor(0, 0, 0, 220));
        shadow->setOffset(0, 8);
        m_card->setGraphicsEffect(shadow);

        auto *innerLayout = new QVBoxLayout(m_card);
        innerLayout->setContentsMargins(32, 26, 32, 28);
        innerLayout->setSpacing(16);

        // 1. Заголовок "ПОРАЖЕНИЕ"
        auto *titleLabel = new QLabel(QStringLiteral("ПОРАЖЕНИЕ"), m_card);
        titleLabel->setAlignment(Qt::AlignCenter);
        titleLabel->setStyleSheet(Theme::failDialogTitleStyle());
        innerLayout->addWidget(titleLabel);

        auto *subLabel = new QLabel(QStringLiteral("Уровень здоровья упал до 0 единиц"), m_card);
        subLabel->setAlignment(Qt::AlignCenter);
        subLabel->setStyleSheet(Theme::secondaryLabelStyle());
        innerLayout->addWidget(subLabel);

        // Блок статистики попытки
        auto *statsLayout = new QHBoxLayout();
        statsLayout->setSpacing(12);

        auto createStatBox = [this](const QString &title, const QString &val) {
            auto *box = new QWidget(m_card);
            box->setStyleSheet(Theme::failStatBoxStyle());
            auto *ly = new QVBoxLayout(box);
            ly->setContentsMargins(10, 8, 10, 8);
            ly->setSpacing(2);
            auto *vLbl = new QLabel(val, box);
            vLbl->setAlignment(Qt::AlignCenter);
            vLbl->setStyleSheet(Theme::failStatValueStyle());
            auto *tLbl = new QLabel(title, box);
            tLbl->setAlignment(Qt::AlignCenter);
            tLbl->setStyleSheet(Theme::failStatTitleStyle());
            ly->addWidget(vLbl);
            ly->addWidget(tLbl);
            return box;
        };

        statsLayout->addWidget(createStatBox(QStringLiteral("СЧЕТ"), QString::number(score)));
        statsLayout->addWidget(createStatBox(QStringLiteral("ТОЧНОСТЬ"), QString::asprintf("%.2f%%", accuracy)));
        statsLayout->addWidget(createStatBox(QStringLiteral("МАКС. КОМБО"), QStringLiteral("%1x").arg(maxCombo)));
        innerLayout->addLayout(statsLayout);

        innerLayout->addStretch(1);

        // 2. Кнопки: «Повторить» и «Выход в меню»
        auto *buttonsLayout = new QHBoxLayout();
        buttonsLayout->setSpacing(16);

        auto *retryBtn = new QPushButton(QStringLiteral("Повторить"), m_card);
        retryBtn->setCursor(Qt::PointingHandCursor);
        retryBtn->setStyleSheet(Theme::primaryButtonStyle());
        retryBtn->setFixedHeight(38);
        connect(retryBtn, &QPushButton::clicked, this, [this]() {
            AudioManager::instance().playClickSound();
            beginClose(Mode_ClosingRestart, 175);
        });
        buttonsLayout->addWidget(retryBtn);

        auto *exitBtn = new QPushButton(QStringLiteral("Выход в меню"), m_card);
        exitBtn->setCursor(Qt::PointingHandCursor);
        exitBtn->setStyleSheet(Theme::secondaryButtonStyle());
        exitBtn->setFixedHeight(38);
        connect(exitBtn, &QPushButton::clicked, this, [this]() {
            if (m_isClosing) return;
            m_isClosing = true;
            AudioManager::instance().playClickSound();
            // Оставляем оверлей поражения видимым на момент захвата кадра переходом MainWindow
            if (m_gameplay) {
                m_gameplay->handleFailExitRequested();
            }
        });
        buttonsLayout->addWidget(exitBtn);

        innerLayout->addLayout(buttonsLayout);
    }

    QWidget *m_card;
};

// ============================================================================
// GameplayWidget Implementation
// ============================================================================

GameplayWidget::GameplayWidget(QWidget *parent)
    : QWidget(parent)
    , m_gameLoopTimer(new QTimer(this))
    , m_countdownTimer(new QTimer(this))
{
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, false);

    // Загрузка текстур ноты и рамки зоны нажатия (скины из assets/ с fallback-ресурсами)
    loadNoteTexture();
    loadHitTargetTexture();

    m_gameLoopTimer->setTimerType(Qt::PreciseTimer);
    m_gameLoopTimer->setInterval(1); // 1 ms высокоточный опрос для максимальной плавности под любую герцовку (60/144/240 Гц)

    m_hitAnimationsEnabled = SettingsManager::instance().hitAnimationsEnabled();
    connect(&SettingsManager::instance(), &SettingsManager::hitAnimationsEnabledChanged,
            this, [this](bool enabled) {
        m_hitAnimationsEnabled = enabled;
        if (!enabled) {
            m_hitEffects.clear();
            m_hitTargetPulse = 0.0;
        }
    });
    connect(m_gameLoopTimer, &QTimer::timeout, this, &GameplayWidget::onGameTick);

    connect(m_countdownTimer, &QTimer::timeout, this, &GameplayWidget::onCountdownTick);
}

GameplayWidget::~GameplayWidget()
{
    stopGame();
}

void GameplayWidget::startMap(const Beatmap &beatmap,
                              qint64 startFromMs,
                              bool noFailMode,
                              bool autoPlayMode)
{
    stopGame();

    if (beatmap.notes.isEmpty() || beatmap.totalNotes() == 0) {
        emit exitRequested();
        return;
    }

    m_beatmap = beatmap;
    m_startFromMs = qMax<qint64>(0, startFromMs);
    m_noFailMode = noFailMode;
    m_autoPlayMode = autoPlayMode;
    m_notes.clear();
    m_lastNoteTimeMs = 0;

    qint64 effectiveStartMs = (m_startFromMs > 0) ? qMax<qint64>(0, m_startFromMs - 1500) : 0;
    bool hasRemainingNotes = false;
    for (const auto &noteData : beatmap.notes) {
        if (noteData.timeMs >= effectiveStartMs) {
            hasRemainingNotes = true;
            break;
        }
    }
    if (!hasRemainingNotes) {
        effectiveStartMs = 0;
    }

    m_notes.reserve(beatmap.notes.size());
    for (const auto &noteData : beatmap.notes) {
        GameplayNote gn;
        gn.data = noteData;
        const bool skipBeforeStart = (effectiveStartMs > 0 && noteData.timeMs < effectiveStartMs);
        gn.isHit = skipBeforeStart;
        gn.hitAnimElapsedMs = skipBeforeStart ? 9999.0 : 0.0;
        gn.isMissed = false;
        m_notes.append(gn);
        if (noteData.timeMs > m_lastNoteTimeMs) {
            m_lastNoteTimeMs = noteData.timeMs;
        }
    }

    m_score = 0;
    m_combo = 0;
    m_maxCombo = 0;
    m_hp = 50;
    m_count300 = 0;
    m_count200 = 0;
    m_count100 = 0;
    m_countMiss = 0;

    m_isFailed = false;
    m_isFinished = false;
    m_isPaused = false;
    m_floatingJudgments.clear();
    m_hitEffects.clear();
    m_hitTargetPulse = 0.0;
    m_hitAnimationsEnabled = SettingsManager::instance().hitAnimationsEnabled();

    m_clockBaseMs = 0;
    m_lastMediaPos = -1;
    m_pausedElapsedMs = 0.0;

    m_bgDimPercent = SettingsManager::instance().bgDimPercent();
    m_bgBlurRadius = SettingsManager::instance().bgBlurRadius();
    m_bgDesatPercent = SettingsManager::instance().bgDesatPercent();
    m_bgVignettePercent = SettingsManager::instance().bgVignettePercent();

    loadNoteTexture();
    loadHitTargetTexture();
    updateTrackGeometry();
    updateCachedBackground();

    if (effectiveStartMs > 0) {
        const qint64 offset = SettingsManager::instance().audioOffsetMs();
        const qint64 audioPosMs = qMax<qint64>(0, effectiveStartMs + offset);
        m_isLeadIn = false;
        m_audioStarted = true;
        m_leadInElapsedMs = 0;
        if (!m_beatmap.extractedAudioPath.isEmpty()) {
            AudioManager::instance().stopMusic();
            AudioManager::instance().playTrack(m_beatmap.extractedAudioPath, false);
            AudioManager::instance().setPositionMs(audioPosMs);
        }
        m_clockBaseMs = audioPosMs;
        m_lastMediaPos = -1;
        m_audioClock.restart();
        m_audioElapsedTimer.restart();
        m_lastRenderedTrackTimeMs = static_cast<double>(effectiveStartMs);
    } else {
        // Вступительная задержка в 1 секунду (1000 мс) перед стартом музыки:
        // Ноты уже двигаются с правого края экрана, чтобы игрок успел подготовиться к первым нотам
        m_isLeadIn = true;
        m_audioStarted = false;
        m_leadInElapsedMs = 0;
        m_leadInClock.restart();
        m_lastRenderedTrackTimeMs = -static_cast<double>(LEAD_IN_DURATION_MS);
    }
    m_frameClock.restart();

    m_gameLoopTimer->start();
    setFocus();
    update();
}

void GameplayWidget::pauseGame()
{
    cancelCountdown();
    if (m_isPaused || m_isFinished || m_isFailed) return;

    if (!m_audioStarted) {
        m_leadInElapsedMs += (m_leadInClock.isValid() ? m_leadInClock.elapsed() : 0);
        m_pausedElapsedMs = static_cast<double>(m_leadInElapsedMs - LEAD_IN_DURATION_MS);
    } else {
        m_pausedElapsedMs = currentTrackTimePreciseMs();
        AudioManager::instance().pauseMusic();
    }

    m_isPaused = true;
    m_gameLoopTimer->stop();
    update();
}

void GameplayWidget::resumeGame()
{
    if (!m_isPaused) return;

    m_isPaused = false;
    if (!m_audioStarted) {
        m_leadInClock.restart();
    } else {
        double offset = static_cast<double>(SettingsManager::instance().audioOffsetMs());
        m_audioElapsedTimer.restart();
        m_audioClock.restart();
        m_clockBaseMs = static_cast<qint64>(std::floor(m_pausedElapsedMs + offset));
        m_lastMediaPos = m_clockBaseMs;
        m_lastRenderedTrackTimeMs = m_pausedElapsedMs;
        AudioManager::instance().resumeMusic();
    }
    m_frameClock.restart();
    m_gameLoopTimer->start();
    update();
}

void GameplayWidget::stopGame()
{
    if (m_pauseOverlay) {
        m_pauseOverlay->hide();
        m_pauseOverlay->deleteLater();
        m_pauseOverlay = nullptr;
    }
    if (m_failOverlay) {
        m_failOverlay->hide();
        m_failOverlay->deleteLater();
        m_failOverlay = nullptr;
    }
    cancelCountdown();
    m_gameLoopTimer->stop();
    AudioManager::instance().stopMusic();
    m_notes.clear();
    m_floatingJudgments.clear();
    m_hitEffects.clear();
    m_hitTargetPulse = 0.0;
    m_isFinished = true;
    m_isPaused = false;
    m_isLeadIn = false;
    m_audioStarted = false;
    m_leadInElapsedMs = 0;
    m_lastRenderedTrackTimeMs = -999999.0;
    m_clockBaseMs = 0;
    m_lastMediaPos = -1;
    m_pausedElapsedMs = 0.0;
}

qint64 GameplayWidget::currentTrackTimeMs() const
{
    return static_cast<qint64>(std::floor(currentTrackTimePreciseMs()));
}

double GameplayWidget::currentTrackTimePreciseMs() const
{
    if (m_isPaused) {
        return static_cast<double>(m_pausedElapsedMs);
    }

    if (!m_audioStarted) {
        double elapsed = static_cast<double>(m_leadInElapsedMs) +
            (m_leadInClock.isValid() ? (m_leadInClock.nsecsElapsed() / 1000000.0) : 0.0);
        double cur = elapsed - static_cast<double>(LEAD_IN_DURATION_MS);
        if (cur < m_lastRenderedTrackTimeMs) cur = m_lastRenderedTrackTimeMs;
        m_lastRenderedTrackTimeMs = cur;
        return cur;
    }

    double offset = static_cast<double>(SettingsManager::instance().audioOffsetMs());

    if (AudioManager::instance().isMusicPlaying()) {
        qint64 curPos = AudioManager::instance().currentPositionMs();
        if (curPos != m_lastMediaPos) {
            m_lastMediaPos = curPos;
            double currentEst = static_cast<double>(m_clockBaseMs) +
                (m_audioClock.isValid() ? (m_audioClock.nsecsElapsed() / 1000000.0) : 0.0);
            double diff = static_cast<double>(curPos) - currentEst;
            if (qAbs(diff) > 300.0) {
                m_clockBaseMs = curPos;
                m_audioClock.restart();
            }
        }
        double elapsedSinceMediaUpdate = m_audioClock.isValid() ?
            (m_audioClock.nsecsElapsed() / 1000000.0) : 0.0;
        double curTime = (static_cast<double>(m_clockBaseMs) + elapsedSinceMediaUpdate) - offset;
        if (curTime < m_lastRenderedTrackTimeMs) {
            curTime = m_lastRenderedTrackTimeMs;
        }
        m_lastRenderedTrackTimeMs = curTime;
        return curTime;
    }

    if (m_audioElapsedTimer.isValid()) {
        double curTime = static_cast<double>(m_clockBaseMs + m_audioElapsedTimer.elapsed()) - offset;
        if (curTime < m_lastRenderedTrackTimeMs) curTime = m_lastRenderedTrackTimeMs;
        m_lastRenderedTrackTimeMs = curTime;
        return curTime;
    }
    return 0.0;
}

void GameplayWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateTrackGeometry();
    updateCachedBackground();
    if (m_pauseOverlay && m_pauseOverlay->isVisible()) {
        m_pauseOverlay->setGeometry(rect());
    }
    if (m_failOverlay && m_failOverlay->isVisible()) {
        m_failOverlay->setGeometry(rect());
    }
}

void GameplayWidget::updateTrackGeometry()
{
    const qreal marginX = 60.0;
    const qreal trackHeight = 110.0;
    const qreal centerY = height() * 0.52;

    m_trackRect = QRectF(marginX, centerY - trackHeight / 2.0, width() - marginX * 2.0, trackHeight);
    m_hitLineX = m_trackRect.left() + 160.0;
}

void GameplayWidget::updateCachedBackground()
{
    QPixmap bgPixmap = m_beatmap.coverImage;
    if (bgPixmap.isNull()) {
        bgPixmap = CoverManager::standardCoverPixmap(CoverManager::StandardCover::Standard2);
    }
    if (bgPixmap.isNull() || size().isEmpty() || width() <= 0 || height() <= 0) {
        m_cachedBackgroundPixmap = QPixmap();
        return;
    }

    QPixmap scaled = bgPixmap.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    int cropX = (scaled.width() - width()) / 2;
    int cropY = (scaled.height() - height()) / 2;
    QImage img = scaled.copy(cropX, cropY, width(), height()).toImage();

    // Размытие фона (0 - 20 px)
    if (m_bgBlurRadius > 0) {
        int downFactor = 1 + (m_bgBlurRadius * 2);
        int dw = qMax(16, width() / downFactor);
        int dh = qMax(16, height() / downFactor);
        QImage small = img.scaled(dw, dh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        img = small.scaled(width(), height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    // Приглушение насыщенности (0% - 100%)
    if (m_bgDesatPercent > 0) {
        img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        int desatFactor = qBound(0, m_bgDesatPercent, 100);
        int invFactor = 100 - desatFactor;
        int h = img.height();
        int w = img.width();
        for (int y = 0; y < h; ++y) {
            auto *scanLine = reinterpret_cast<QRgb*>(img.scanLine(y));
            for (int x = 0; x < w; ++x) {
                QRgb p = scanLine[x];
                int r = qRed(p);
                int g = qGreen(p);
                int b = qBlue(p);
                int gray = (r * 77 + g * 150 + b * 29) >> 8;
                int nr = (r * invFactor + gray * desatFactor) / 100;
                int ng = (g * invFactor + gray * desatFactor) / 100;
                int nb = (b * invFactor + gray * desatFactor) / 100;
                scanLine[x] = qRgba(nr, ng, nb, qAlpha(p));
            }
        }
    }

    m_cachedBackgroundPixmap = QPixmap::fromImage(img);
}

NoteRenderObject GameplayWidget::getNoteRenderObject(const NoteData &note,
                                                    double currentTimeMs,
                                                    const QRectF &trackRect,
                                                    qreal hitLineX) const
{
    NoteRenderObject obj;
    double diffMs = static_cast<double>(note.timeMs) - currentTimeMs;

    // Базовая скорость калибрована под стандартную логическую ширину 1280 px (1920x1080 при 150% DPI):
    // (1280 - 220 = 1060 px за 1000 мс = 1.06 px/мс)
    constexpr qreal BASE_PIXELS_PER_MS = 1.06;
    const double scrollMult = (m_beatmap.gameplay.scrollSpeed > 0.0)
        ? m_beatmap.gameplay.scrollSpeed
        : 1.0;
    const qreal pixelsPerMs = BASE_PIXELS_PER_MS * scrollMult;
    const qreal x = hitLineX + (diffMs * pixelsPerMs);

    const QSizeF renderSize = (!m_scaledNotePixmap.isNull() || !m_notePixmap.isNull())
        ? m_noteRenderSize
        : QSizeF(NOTE_WIDTH, NOTE_HEIGHT);
    const qreal halfW = renderSize.width() / 2.0;
    const qreal halfH = renderSize.height() / 2.0;

    // Ноты появляются строго за правым краем и исчезают только после выхода за левый край экрана
    if (x - halfW > width() + 40.0 || x + halfW < -40.0) {
        obj.isVisible = false;
        return obj;
    }

    obj.rect = QRectF(x - halfW,
                      trackRect.center().y() - halfH,
                      renderSize.width(),
                      renderSize.height());
    obj.pixmap = m_scaledNotePixmap.isNull() ? m_notePixmap : m_scaledNotePixmap;
    obj.isVisible = true;
    obj.opacity = 1.0;
    return obj;
}

void GameplayWidget::onGameTick()
{
    if (m_isPaused || m_isFinished || m_isFailed) {
        return;
    }

    if (!m_audioStarted) {
        double elapsed = static_cast<double>(m_leadInElapsedMs) + (m_leadInClock.isValid() ? (m_leadInClock.nsecsElapsed() / 1000000.0) : 0.0);
        double curChartTime = elapsed - static_cast<double>(LEAD_IN_DURATION_MS);
        double offset = static_cast<double>(SettingsManager::instance().audioOffsetMs());

        // Музыка стартует точно тогда, когда chartTime достигает -offset,
        // что устраняет любые скачки и телепортации первых нот
        if (curChartTime >= -offset) {
            m_audioStarted = true;
            m_isLeadIn = false;
            if (!m_beatmap.extractedAudioPath.isEmpty()) {
                AudioManager::instance().stopMusic();
                AudioManager::instance().playTrack(m_beatmap.extractedAudioPath, false);
            }
            m_clockBaseMs = 0;
            m_lastMediaPos = -1;
            m_audioClock.restart();
            m_audioElapsedTimer.restart();
            m_pausedElapsedMs = curChartTime;
        }
    }

    qint64 currentMs = currentTrackTimeMs();

    if (m_autoPlayMode) {
        processAutoPlay(currentMs);
    }
    checkAutoMisses(currentMs);
    checkGameCompletion(currentMs);

    // Расчет дельты времени кадра в миллисекундах для независимой от FPS плавной анимации
    qreal dtMs = 0.0;
    if (m_frameClock.isValid()) {
        dtMs = m_frameClock.nsecsElapsed() / 1000000.0;
        m_frameClock.restart();
    } else {
        m_frameClock.restart();
    }
    if (dtMs > 100.0) {
        dtMs = 100.0;
    }

    // Анимация всплывающих надписей точности (строго фиксированное время 800 мс на любых устройствах)
    constexpr qreal TOTAL_LIFETIME_MS = 800.0;
    constexpr qreal TOTAL_FLOAT_PX = 38.0;

    for (auto it = m_floatingJudgments.begin(); it != m_floatingJudgments.end(); ) {
        it->elapsedMs += dtMs;
        if (it->elapsedMs >= TOTAL_LIFETIME_MS) {
            it = m_floatingJudgments.erase(it);
        } else {
            qreal p = it->elapsedMs / TOTAL_LIFETIME_MS;
            // Плавное замедление подъема (ease-out)
            it->yOffset = TOTAL_FLOAT_PX * (1.0 - (1.0 - p) * (1.0 - p));

            // Первые 35% времени (~280 мс) надпись четкая и полностью непрозрачна, затем плавно угасает
            if (p <= 0.35) {
                it->opacity = 1.0;
            } else {
                it->opacity = qBound(0.0, 1.0 - ((p - 0.35) / 0.65), 1.0);
            }
            ++it;
        }
    }

    if (m_hitTargetPulse > 0.0) {
        m_hitTargetPulse = std::max<qreal>(0.0, m_hitTargetPulse - dtMs / 140.0);
    }

    for (auto it = m_hitEffects.begin(); it != m_hitEffects.end(); ) {
        it->elapsedMs += dtMs;
        if (it->elapsedMs >= it->durationMs) {
            it = m_hitEffects.erase(it);
        } else {
            ++it;
        }
    }

    if (m_hitAnimationsEnabled) {
        constexpr qreal HIT_NOTE_ANIM_MS = 170.0;
        for (auto &note : m_notes) {
            if (note.isHit && note.hitAnimElapsedMs < HIT_NOTE_ANIM_MS) {
                note.hitAnimElapsedMs += dtMs;
            }
        }
    }

    update();
}

void GameplayWidget::spawnHitEffect(const QColor &color)
{
    if (!m_hitAnimationsEnabled) {
        return;
    }

    m_hitTargetPulse = 1.0;
    m_hitPulseColor = color;

    HitEffect fx;
    fx.color = color;
    fx.elapsedMs = 0.0;
    fx.durationMs = 260.0;
    fx.angleOffset = static_cast<qreal>((m_combo % 6)) * 0.35;
    m_hitEffects.append(fx);
}

static QPixmap scaleTextureFitSquare(const QPixmap &src, qreal maxLogicalSide, QSizeF &outRenderSize)
{
    if (src.isNull() || maxLogicalSide <= 0.0) {
        outRenderSize = QSizeF();
        return QPixmap();
    }

    const QSizeF srcSize(src.size());
    const QSizeF fitted = srcSize.scaled(QSizeF(maxLogicalSide, maxLogicalSide), Qt::KeepAspectRatio);
    outRenderSize = fitted;

    // Рендерим текстуру в 4x от логического размера (для стандартных 32x60 это ровно 128x240)
    const int targetW = qMax(1, qRound(fitted.width() * 4.0));
    const int targetH = qMax(1, qRound(fitted.height() * 4.0));
    if (src.width() == targetW && src.height() == targetH) {
        return src;
    }
    return src.scaled(targetW, targetH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void GameplayWidget::loadNoteTexture()
{
    m_notePixmap = QPixmap();
    m_noteRenderSize = QSizeF(NOTE_WIDTH, NOTE_HEIGHT);

    // Поиск пользовательского скина в каталогах assets/
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates = {
        appDir + QStringLiteral("/assets/game_note.png"),
        appDir + QStringLiteral("/assets/note.png"),
        appDir + QStringLiteral("/assets/skins/note.png"),
        appDir + QStringLiteral("/assets/images/game_note.png"),
        QDir::currentPath() + QStringLiteral("/assets/game_note.png"),
        QDir::currentPath() + QStringLiteral("/assets/note.png"),
        QStringLiteral(":/assets/images/game_note.png")
    };

    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            QPixmap pm(path);
            if (!pm.isNull()) {
                m_notePixmap = pm;
                break;
            }
        }
    }

    if (!m_notePixmap.isNull()) {
        m_scaledNotePixmap = scaleTextureFitSquare(m_notePixmap, NOTE_HEIGHT, m_noteRenderSize);
    } else {
        m_scaledNotePixmap = QPixmap();
    }
}

void GameplayWidget::loadHitTargetTexture()
{
    m_hitTargetPixmap = QPixmap();
    m_hitTargetRenderSize = QSizeF(NOTE_WIDTH, NOTE_HEIGHT);

    // Поиск пользовательского скина рамки зоны нажатия в каталогах assets/
    QString appDir = QCoreApplication::applicationDirPath();
    QStringList candidates = {
        appDir + QStringLiteral("/assets/hit_target.png"),
        appDir + QStringLiteral("/assets/target.png"),
        appDir + QStringLiteral("/assets/skins/hit_target.png"),
        appDir + QStringLiteral("/assets/images/hit_target.png"),
        QDir::currentPath() + QStringLiteral("/assets/hit_target.png"),
        QDir::currentPath() + QStringLiteral("/assets/target.png"),
        QStringLiteral(":/assets/images/hit_target.png")
    };

    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            QPixmap pm(path);
            if (!pm.isNull()) {
                m_hitTargetPixmap = pm;
                break;
            }
        }
    }

    if (!m_hitTargetPixmap.isNull()) {
        m_scaledHitTargetPixmap = scaleTextureFitSquare(m_hitTargetPixmap, NOTE_HEIGHT, m_hitTargetRenderSize);
    } else {
        m_scaledHitTargetPixmap = QPixmap();
    }
}

void GameplayWidget::handleHitAction()
{
    if (m_isPaused || m_isFinished || m_isFailed || m_isCountingDown) {
        return;
    }

    qint64 currentMs = currentTrackTimeMs();

    // 4.7.1.2. Вступительный период: за 100 мс до момента первой ноты нажатия игнорируются
    if (!m_notes.isEmpty()) {
        int firstNoteTime = m_notes[0].data.timeMs;
        if (currentMs < firstNoteTime - 100) {
            return;
        }
    }

    int bestIndex = -1;
    qint64 bestDiff = 999999;

    for (int i = 0; i < m_notes.size(); ++i) {
        if (m_notes[i].isHit || m_notes[i].isMissed) continue;
        qint64 diff = std::abs(m_notes[i].data.timeMs - currentMs);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIndex = i;
        }
    }

    // 4.7.3. Окна точности (<= 100 мс)
    if (bestIndex != -1 && bestDiff <= 100) {
        m_notes[bestIndex].isHit = true;
        AudioManager::instance().playHitSound();

        int baseScore = 0;
        int hpDelta = 0;
        QString text;
        QColor color;

        if (bestDiff <= 25) {
            m_count300++;
            baseScore = 300;
            hpDelta = 2; // +2 HP по ТЗ 4.7.3.1
            text = QStringLiteral("ИДЕАЛЬНО");
            color = Theme::Colors::AccentPurpleLight;
        } else if (bestDiff <= 50) {
            m_count200++;
            baseScore = 200;
            hpDelta = 1; // +1 HP по ТЗ 4.7.3.2
            text = QStringLiteral("ХОРОШО");
            color = Theme::Colors::Success;
        } else {
            m_count100++;
            baseScore = 100;
            hpDelta = 0; // 0 HP по ТЗ 4.7.3.3
            text = QStringLiteral("СОЙДЕТ");
            color = Theme::Colors::Warning;
        }

        int comboBeforeHit = m_combo;
        m_combo++;
        if (m_combo > m_maxCombo) m_maxCombo = m_combo;

        // По ТЗ 4.7.6: HitScore = BaseScore * (1 + min(Combo, 100) / 25)
        // Combo - текущее значение серии комбо до фиксации текущего удара (для первого удара combo = 0)
        double comboMultiplier = 1.0 + (std::min(comboBeforeHit, 100) / 25.0);
        int hitScore = static_cast<int>(std::round(baseScore * comboMultiplier));
        m_score += hitScore;

        m_hp = qBound(0, m_hp + hpDelta, 100);
        m_notes[bestIndex].hitAnimElapsedMs = 0.0;
        m_notes[bestIndex].hitTrackTimeMs = currentTrackTimePreciseMs();
        m_notes[bestIndex].hitColor = color;
        spawnFloatingJudgment(text, color);
        spawnHitEffect(color);

        if (!m_noFailMode && m_hp <= 0) {
            finishGame(true);
        }
    } else {
        // 4.7.5. Защита от спама клавиш вне зоны активных нот: списание HP с учетом hpDrainRate
        if (m_combo >= 5) {
            AudioManager::instance().playComboBreakSound();
        }
        m_combo = 0;
        const double drainMult = (m_beatmap.gameplay.hpDrainRate > 0.0)
            ? m_beatmap.gameplay.hpDrainRate
            : 1.0;
        const int missHpLoss = qMax(1, static_cast<int>(std::round(5.0 * drainMult)));
        m_hp = qMax(0, m_hp - missHpLoss);
        spawnFloatingJudgment(QStringLiteral("ПРОМАХ"), Theme::Colors::Danger);
        AudioManager::instance().playMissSound();

        if (!m_noFailMode && m_hp <= 0) {
            finishGame(true);
        }
    }
}

void GameplayWidget::processAutoPlay(qint64 currentMs)
{
    for (int i = 0; i < m_notes.size(); ++i) {
        if (m_notes[i].isHit || m_notes[i].isMissed) {
            continue;
        }
        if (currentMs >= m_notes[i].data.timeMs) {
            m_notes[i].isHit = true;
            m_notes[i].hitAnimElapsedMs = 0.0;
            m_notes[i].hitTrackTimeMs = static_cast<double>(m_notes[i].data.timeMs);
            m_notes[i].hitColor = Theme::Colors::AccentPurpleLight;

            AudioManager::instance().playHitSound();
            m_count300++;

            const int comboBeforeHit = m_combo;
            m_combo++;
            if (m_combo > m_maxCombo) {
                m_maxCombo = m_combo;
            }

            const double comboMultiplier = 1.0 + (std::min(comboBeforeHit, 100) / 25.0);
            m_score += static_cast<int>(std::round(300.0 * comboMultiplier));
            m_hp = qBound(0, m_hp + 2, 100);

            spawnFloatingJudgment(QStringLiteral("ИДЕАЛЬНО"), Theme::Colors::AccentPurpleLight);
            spawnHitEffect(Theme::Colors::AccentPurpleLight);
        }
    }
}

void GameplayWidget::checkAutoMisses(qint64 currentMs)
{
    const double drainMult = (m_beatmap.gameplay.hpDrainRate > 0.0)
        ? m_beatmap.gameplay.hpDrainRate
        : 1.0;
    const int missHpLoss = qMax(1, static_cast<int>(std::round(5.0 * drainMult)));

    for (int i = 0; i < m_notes.size(); ++i) {
        if (!m_notes[i].isHit && !m_notes[i].isMissed) {
            if (currentMs - m_notes[i].data.timeMs > 120) {
                m_notes[i].isMissed = true;
                m_countMiss++;
                if (m_combo >= 5) {
                    AudioManager::instance().playComboBreakSound();
                }
                m_combo = 0;
                m_hp = qMax(0, m_hp - missHpLoss); // Списание 5 HP * hpDrainRate по ТЗ 4.7.3.4
                spawnFloatingJudgment(QStringLiteral("ПРОМАХ"), Theme::Colors::Danger);
                AudioManager::instance().playMissSound();

                if (!m_noFailMode && m_hp <= 0) {
                    finishGame(true);
                    return;
                }
            }
        }
    }
}

void GameplayWidget::checkGameCompletion(qint64 currentMs)
{
    bool allNotesProcessed = !m_notes.isEmpty();
    for (const auto &note : m_notes) {
        if (!note.isHit && !note.isMissed) {
            allNotesProcessed = false;
            break;
        }
    }

    // Все ноты карты отработаны (включая карты из 1 ноты на 0.0с):
    // даем 1.5 секунды на отображение эффектов попадания/промаха перед показом экрана победы
    if (allNotesProcessed && currentMs >= m_lastNoteTimeMs + 1500) {
        finishGame(false);
        return;
    }

    // Завершение раунда по окончании воспроизведения музыки
    if (m_audioStarted && !AudioManager::instance().isMusicPlaying() && currentMs >= m_lastNoteTimeMs) {
        finishGame(false);
        return;
    }
}

void GameplayWidget::spawnFloatingJudgment(const QString &text, const QColor &color)
{
    FloatingJudgment fj;
    fj.text = text;
    fj.color = color;
    fj.yOffset = 0.0;
    fj.opacity = 1.0;
    fj.elapsedMs = 0.0;
    m_floatingJudgments.append(fj);
}

void GameplayWidget::finishGame(bool failed)
{
    m_pausedElapsedMs = currentTrackTimePreciseMs();
    m_isPaused = true;
    m_isFinished = true;
    m_isFailed = failed;
    m_gameLoopTimer->stop();
    AudioManager::instance().stopMusic();

    int totalHits = m_count300 + m_count200 + m_count100 + m_countMiss;
    double accuracy = 0.0;
    if (totalHits > 0) {
        accuracy = ((300.0 * m_count300 + 200.0 * m_count200 + 100.0 * m_count100) / (300.0 * totalHits)) * 100.0;
    }

    if (failed) {
        AudioManager::instance().playFailSound();

        // 4.7.9. Встроенный оверлей поражения при HP <= 0 («Повторить» / «Выход в меню»)
        if (m_failOverlay) {
            m_failOverlay->deleteLater();
            m_failOverlay = nullptr;
        }
        m_failOverlay = new InGameFailOverlay(this, m_score, accuracy, m_maxCombo);
        m_failOverlay->openAnimated(190);
        return;
    }

    // 4.7.9. Успешное завершение раунда (Clear):
    GameResult result;
    result.beatmap = m_beatmap;
    result.score = m_score;
    result.maxCombo = m_maxCombo;
    result.count300 = m_count300;
    result.count200 = m_count200;
    result.count100 = m_count100;
    result.countMiss = m_countMiss;
    result.isClear = true;
    result.accuracy = accuracy;

    // 4.7.10. Градация рангов мастерства
    if (m_count200 == 0 && m_count100 == 0 && m_countMiss == 0 && result.accuracy >= 99.999) {
        result.rank = QStringLiteral("SS");
    } else if (result.accuracy >= 95.0 && m_countMiss == 0) {
        result.rank = QStringLiteral("S");
    } else if (result.accuracy >= 90.0) {
        result.rank = QStringLiteral("A");
    } else if (result.accuracy >= 80.0) {
        result.rank = QStringLiteral("B");
    } else if (result.accuracy >= 70.0) {
        result.rank = QStringLiteral("C");
    } else {
        result.rank = QStringLiteral("D");
    }

    AudioManager::instance().playClearSound();
    emit gameplayFinished(result);
}

void GameplayWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        return;
    }
    if ((m_pauseOverlay && m_pauseOverlay->isVisible()) ||
        (m_failOverlay && m_failOverlay->isVisible())) {
        return;
    }

    if (m_isCountingDown) {
        if (event->key() == Qt::Key_Escape) {
            cancelCountdown();
            showPauseDialog();
        }
        return;
    }

    if (event->key() == Qt::Key_Escape) {
        showPauseDialog();
        return;
    }

    if (m_autoPlayMode) {
        QWidget::keyPressEvent(event);
        return;
    }

    // Проверяем соответствие клавишам из настроек
    Qt::Key primary = SettingsManager::instance().primaryKey();
    Qt::Key secondary = SettingsManager::instance().secondaryKey();

    if (SettingsManager::isKeyMatching(event, primary) || SettingsManager::isKeyMatching(event, secondary)) {
        qint64 curMs = currentTrackTimeMs();
        // Вступительный период (ТЗ 4.2): игнорирование нажатий и защита от штрафов
        if (curMs < -100) {
            return;
        }
        handleHitAction();
        return;
    }

    QWidget::keyPressEvent(event);
}

void GameplayWidget::showPauseDialog()
{
    if ((m_pauseOverlay && m_pauseOverlay->isVisible()) ||
        (m_failOverlay && m_failOverlay->isVisible())) {
        return;
    }
    pauseGame();

    if (m_pauseOverlay) {
        m_pauseOverlay->deleteLater();
        m_pauseOverlay = nullptr;
    }
    m_pauseOverlay = new InGamePauseOverlay(this);
    m_pauseOverlay->openAnimated();
}

void GameplayWidget::handlePauseResumeReady()
{
    InGamePauseOverlay *overlay = m_pauseOverlay;
    m_pauseOverlay = nullptr;
    startResumeCountdown(3);
    if (overlay) {
        overlay->hide();
        overlay->deleteLater();
    }
    repaint();
    setFocus();
}

void GameplayWidget::handlePauseRestartReady()
{
    startMap(m_beatmap, m_startFromMs, m_noFailMode, m_autoPlayMode);
    repaint();
    setFocus();
}

void GameplayWidget::handlePauseExitRequested()
{
    emit exitRequested();
}

void GameplayWidget::handleFailRestartReady()
{
    startMap(m_beatmap, m_startFromMs, m_noFailMode, m_autoPlayMode);
    repaint();
    setFocus();
}

void GameplayWidget::handleFailExitRequested()
{
    emit exitRequested();
}

void GameplayWidget::startResumeCountdown(int count)
{
    m_isCountingDown = true;
    m_countdownNumber = count;
    AudioManager::instance().playClickSound();
    m_countdownTimer->start(800);
    update();
}

void GameplayWidget::cancelCountdown()
{
    if (m_countdownTimer && m_countdownTimer->isActive()) {
        m_countdownTimer->stop();
    }
    m_isCountingDown = false;
    m_countdownNumber = 0;
}

void GameplayWidget::onCountdownTick()
{
    m_countdownNumber--;
    if (m_countdownNumber <= 0) {
        cancelCountdown();
        resumeGame();
    } else {
        AudioManager::instance().playClickSound();
        update();
    }
}

void GameplayWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // 1. Отрисовка фона с кинематографическими настройками (Затемнение, Размытие, Обесцвечивание, Виньетка)
    if (!m_cachedBackgroundPixmap.isNull()) {
        painter.drawPixmap(0, 0, m_cachedBackgroundPixmap);

        int dimAlpha = qBound(0, static_cast<int>(m_bgDimPercent * 2.55), 255);
        if (dimAlpha > 0) {
            painter.fillRect(rect(), QColor(16, 10, 28, dimAlpha));
        }

        if (m_bgVignettePercent > 0) {
            double vigStrength = m_bgVignettePercent / 100.0;
            QRadialGradient radial(rect().center(), qMax(width(), height()) * 0.72);
            radial.setColorAt(0.0, QColor(0, 0, 0, 0));
            radial.setColorAt(0.45, QColor(0, 0, 0, static_cast<int>(35 * vigStrength)));
            radial.setColorAt(1.0, QColor(10, 6, 20, static_cast<int>(230 * vigStrength)));
            painter.fillRect(rect(), radial);
        }
    } else {
        Theme::paintWindowBackground(&painter, rect());
    }

    double currentPreciseMs = currentTrackTimePreciseMs();
    qint64 currentMs = static_cast<qint64>(std::floor(currentPreciseMs));

    // 2. Горизонтальная белая полоска от края до края экрана (вместо фиолетового фона дорожки)
    qreal centerY = m_trackRect.center().y();
    painter.setPen(QPen(Theme::Colors::TrackLineWhite, 1.5, Qt::SolidLine, Qt::FlatCap));
    painter.drawLine(QPointF(0, centerY), QPointF(width(), centerY));

    // 3. Рамка зоны нажатия (полый прямоугольник той же формы, что и нота)
    const qreal pulseEase = (m_hitAnimationsEnabled && m_hitTargetPulse > 0.0)
        ? (1.0 - (1.0 - m_hitTargetPulse) * (1.0 - m_hitTargetPulse))
        : 0.0;
    const QSizeF targetSize = !m_scaledHitTargetPixmap.isNull()
        ? m_hitTargetRenderSize
        : QSizeF(NOTE_WIDTH, NOTE_HEIGHT);
    QRectF hitTargetRect(m_hitLineX - targetSize.width() / 2.0,
                         centerY - targetSize.height() / 2.0,
                         targetSize.width(),
                         targetSize.height());

    if (pulseEase > 0.0) {
        QColor fillGlow = m_hitPulseColor;
        fillGlow.setAlphaF(0.28 * pulseEase);
        painter.save();
        painter.setPen(Qt::NoPen);
        painter.setBrush(fillGlow);
        painter.drawRoundedRect(hitTargetRect, 6, 6);
        painter.restore();
    }

    if (!m_scaledHitTargetPixmap.isNull()) {
        painter.drawPixmap(hitTargetRect, m_scaledHitTargetPixmap, m_scaledHitTargetPixmap.rect());
    } else {
        // Векторный fallback: пустой внутри прямоугольник с закругленными углами
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(Theme::Colors::HitTargetBorder, 2.0));
        painter.drawRoundedRect(hitTargetRect, 6, 6);
    }

    if (m_hitAnimationsEnabled && !m_hitEffects.isEmpty()) {
        painter.save();
        for (const auto &fx : m_hitEffects) {
            const qreal p = qBound(0.0, fx.elapsedMs / fx.durationMs, 1.0);
            const qreal easeOut = 1.0 - (1.0 - p) * (1.0 - p);
            const qreal alpha = (1.0 - p) * (1.0 - p);

            // Мягкая вспышка в центре зоны нажатия
            if (p < 0.6) {
                const qreal flashAlpha = 0.42 * (1.0 - p / 0.6);
                const qreal r = 24.0 + 22.0 * easeOut;
                QRadialGradient grad(QPointF(m_hitLineX, centerY), r);
                QColor innerColor = fx.color;
                innerColor.setAlphaF(flashAlpha);
                QColor outerColor = fx.color;
                outerColor.setAlphaF(0.0);
                grad.setColorAt(0.0, innerColor);
                grad.setColorAt(1.0, outerColor);
                painter.setPen(Qt::NoPen);
                painter.setBrush(grad);
                painter.drawEllipse(QPointF(m_hitLineX, centerY), r, r);
            }

            // Расширяющаяся ударная рамка
            const qreal expandX = 16.0 * easeOut;
            const qreal expandY = 20.0 * easeOut;
            QRectF rippleRect(m_hitLineX - NOTE_WIDTH / 2.0 - expandX,
                              centerY - NOTE_HEIGHT / 2.0 - expandY,
                              NOTE_WIDTH + expandX * 2.0,
                              NOTE_HEIGHT + expandY * 2.0);
            QColor rippleColor = fx.color;
            rippleColor.setAlphaF(0.85 * alpha);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(rippleColor, 2.5 - 1.2 * easeOut));
            painter.drawRoundedRect(rippleRect, 7.0 + 3.0 * easeOut, 7.0 + 3.0 * easeOut);

            // Искры, разлетающиеся от центра попадания
            constexpr int SPARK_COUNT = 6;
            QColor sparkColor = fx.color.lighter(130);
            sparkColor.setAlphaF(0.9 * alpha);
            painter.setPen(Qt::NoPen);
            painter.setBrush(sparkColor);
            for (int s = 0; s < SPARK_COUNT; ++s) {
                const qreal angle = fx.angleOffset + (2.0 * 3.14159265358979323846 * s) / SPARK_COUNT;
                const qreal distX = 14.0 + 28.0 * easeOut;
                const qreal distY = 20.0 + 36.0 * easeOut;
                const qreal sx = m_hitLineX + std::cos(angle) * distX;
                const qreal sy = centerY + std::sin(angle) * distY;
                const qreal dotR = 3.2 * (1.0 - 0.55 * easeOut);
                painter.drawEllipse(QPointF(sx, sy), dotR, dotR);
            }
        }
        painter.restore();
    }

    // Подсказка назначенных клавиш под полым прямоугольником
    QString keyText = QStringLiteral("%1 / %2")
        .arg(SettingsManager::keyToString(SettingsManager::instance().primaryKey()),
             SettingsManager::keyToString(SettingsManager::instance().secondaryKey()));
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 11, QFont::Bold));
    painter.setPen(Theme::Colors::AccentPurpleLight);
    painter.drawText(QRectF(m_hitLineX - 60, centerY + NOTE_HEIGHT / 2.0 + 8, 120, 24), Qt::AlignCenter, keyText);

    // 4. Отрисовка летящих нот и анимации пораженных нот
    constexpr qreal HIT_NOTE_ANIM_MS = 170.0;
    for (const auto &note : m_notes) {
        if (note.isHit) {
            if (!m_hitAnimationsEnabled || note.hitAnimElapsedMs >= HIT_NOTE_ANIM_MS) {
                continue;
            }
            NoteRenderObject obj = getNoteRenderObject(note.data, note.hitTrackTimeMs, m_trackRect, m_hitLineX);
            const qreal p = qBound(0.0, note.hitAnimElapsedMs / HIT_NOTE_ANIM_MS, 1.0);
            const qreal easeOut = 1.0 - (1.0 - p) * (1.0 - p);
            const qreal alpha = (1.0 - p) * (1.0 - p);
            const qreal scale = 1.0 + 0.32 * easeOut;

            const qreal w = obj.rect.width() * scale;
            const qreal h = obj.rect.height() * scale;
            const qreal cx = obj.rect.center().x() + (m_hitLineX - obj.rect.center().x()) * (0.5 * easeOut);
            const qreal cy = obj.rect.center().y();
            QRectF animRect(cx - w / 2.0, cy - h / 2.0, w, h);

            painter.save();
            painter.setOpacity(alpha);
            if (!obj.pixmap.isNull()) {
                painter.drawPixmap(animRect, obj.pixmap, obj.pixmap.rect());
            } else {
                QLinearGradient grad(animRect.topLeft(), animRect.bottomLeft());
                grad.setColorAt(0.0, Theme::Colors::NoteCyan);
                grad.setColorAt(1.0, Theme::Colors::NoteCyanDark);
                painter.setBrush(grad);
                painter.setPen(QPen(Theme::Colors::TextPrimary, 2.0));
                painter.drawRoundedRect(animRect, 6, 6);
            }

            // Мягкая цветовая вспышка поверх пораженной ноты
            QColor tint = note.hitColor.isValid() ? note.hitColor : Theme::Colors::AccentPurpleLight;
            tint.setAlphaF(0.45 * (1.0 - p));
            painter.setPen(Qt::NoPen);
            painter.setBrush(tint);
            painter.drawRoundedRect(animRect, 6, 6);
            painter.restore();
            continue;
        }

        NoteRenderObject obj = getNoteRenderObject(note.data, currentPreciseMs, m_trackRect, m_hitLineX);
        if (!obj.isVisible) continue;

        if (!obj.pixmap.isNull()) {
            painter.drawPixmap(obj.rect, obj.pixmap, obj.pixmap.rect());
        } else {
            // Векторный fallback-рендеринг ноты
            QLinearGradient grad(obj.rect.topLeft(), obj.rect.bottomLeft());
            grad.setColorAt(0.0, Theme::Colors::NoteCyan);
            grad.setColorAt(1.0, Theme::Colors::NoteCyanDark);
            painter.setBrush(grad);
            painter.setPen(QPen(Theme::Colors::TextPrimary, 2.0));
            painter.drawRoundedRect(obj.rect, 6, 6);
        }
    }

    // 5. Всплывающие оценки точности над линией нажатия
    for (const auto &fj : m_floatingJudgments) {
        painter.save();
        QFont font(QStringLiteral("Segoe UI"), 15, QFont::Black);
        painter.setFont(font);

        QColor textColor = fj.color;
        textColor.setAlphaF(fj.opacity);
        painter.setPen(textColor);

        QRectF textRect(m_hitLineX - 80,
                        centerY - NOTE_HEIGHT / 2.0 - 24 - fj.yOffset,
                        160,
                        30);
        painter.drawText(textRect, Qt::AlignCenter, fj.text);
        painter.restore();
    }

    // 6. Верхний HUD: Информация о треке (слева), Счет и Точность (по центру), HP Bar (справа)
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 14, QFont::Bold));
    painter.setPen(QColor(255, 255, 255));
    painter.drawText(40, 42, m_beatmap.meta.title.isEmpty() ? QStringLiteral("BeatKey Track") : m_beatmap.meta.title);

    painter.setFont(QFont(QStringLiteral("Segoe UI"), 11));
    painter.setPen(Theme::Colors::TextMuted);
    QString subtitle = QStringLiteral("%1 | %2 | BPM %3")
        .arg(m_beatmap.meta.artist.isEmpty() ? QStringLiteral("Unknown") : m_beatmap.meta.artist,
             m_beatmap.meta.difficultyName.isEmpty() ? QStringLiteral("Normal") : m_beatmap.meta.difficultyName)
        .arg(static_cast<int>(m_beatmap.meta.bpm));
    painter.drawText(40, 64, subtitle);

    // Прогресс-бар прохождения трека (п. 4.7.6 ТЗ)
    qint64 totalMs = qMax(static_cast<qint64>(1), static_cast<qint64>(m_lastNoteTimeMs + 1000));
    qreal progress = qBound(0.0, static_cast<double>(currentMs) / totalMs, 1.0);
    QRectF progBg(40, 76, width() - 80, 3);
    painter.fillRect(progBg, Theme::Colors::TrackProgressBarBg);
    if (progress > 0.0) {
        QRectF progFill(40, 76, (width() - 80) * progress, 3);
        painter.fillRect(progFill, Theme::Colors::AccentPurple);
    }

    // Центр: Счет и Точность
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 22, QFont::Bold));
    painter.setPen(QColor(255, 255, 255));
    QString scoreStr = QString::asprintf("%08d", m_score);
    painter.drawText(QRectF(width() / 2.0 - 150, 22, 300, 32), Qt::AlignCenter, scoreStr);

    int totalProcessed = m_count300 + m_count200 + m_count100 + m_countMiss;
    double currentAccuracy = 100.0;
    if (totalProcessed > 0) {
        currentAccuracy = ((300.0 * m_count300 + 200.0 * m_count200 + 100.0 * m_count100) / (300.0 * totalProcessed)) * 100.0;
    }
    painter.setFont(QFont(QStringLiteral("Segoe UI"), 12, QFont::DemiBold));
    painter.setPen(QColor(187, 154, 247));
    painter.drawText(QRectF(width() / 2.0 - 100, 56, 200, 20), Qt::AlignCenter,
                     QString::asprintf("%.2f%%", currentAccuracy));

    // Справа: Шкала здоровья (HP)
    const qreal hpWidth = 240.0;
    const qreal hpHeight = 16.0;
    const qreal hpX = width() - hpWidth - 40.0;
    const qreal hpY = 32.0;
    QRectF hpBgRect(hpX, hpY, hpWidth, hpHeight);

    painter.setBrush(QColor(28, 20, 48, 220));
    painter.setPen(QPen(QColor(125, 68, 207), 1.5));
    painter.drawRoundedRect(hpBgRect, 8, 8);

    qreal hpRatio = qBound(0.0, m_hp / 100.0, 1.0);
    if (hpRatio > 0.0) {
        QRectF hpFillRect(hpX + 2, hpY + 2, (hpWidth - 4) * hpRatio, hpHeight - 4);
        QColor hpColor = Theme::Colors::Success;
        if (m_hp <= 25) {
            hpColor = Theme::Colors::Danger;
        } else if (m_hp <= 50) {
            hpColor = Theme::Colors::Warning;
        }
        painter.setBrush(hpColor);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(hpFillRect, 6, 6);
    }

    painter.setFont(QFont(QStringLiteral("Segoe UI"), 10, QFont::Bold));
    painter.setPen(QColor(255, 255, 255));
    painter.drawText(QRectF(hpX, hpY + hpHeight + 4, hpWidth, 18), Qt::AlignRight,
                     QStringLiteral("HP %1%").arg(m_hp));

    // 7. Комбо-счетчик
    if (m_combo > 0) {
        painter.setFont(QFont(QStringLiteral("Segoe UI"), 24, QFont::Black));
        painter.setPen(Theme::Colors::TextPrimary);
        painter.drawText(QRectF(m_hitLineX - 100, centerY - NOTE_HEIGHT / 2.0 - 75, 200, 32), Qt::AlignCenter,
                         QStringLiteral("%1x").arg(m_combo));

        painter.setFont(QFont(QStringLiteral("Segoe UI"), 10, QFont::Bold));
        painter.setPen(Theme::Colors::AccentPurpleLight);
        painter.drawText(QRectF(m_hitLineX - 100, centerY - NOTE_HEIGHT / 2.0 - 48, 200, 18), Qt::AlignCenter,
                         QStringLiteral("КОМБО"));
    }

    // 8. Отрисовка обратного отсчета (только при продолжении игры после паузы)
    if (m_isCountingDown) {
        // Полупрозрачное затемнение (ноты и дорожка видны сквозь него)
        painter.fillRect(rect(), Theme::Colors::CountdownOverlayDim);

        QPointF center = rect().center();
        qreal radius = 65.0;

        // Круговой бейдж с мягкой полупрозрачностью
        painter.setPen(QPen(Theme::Colors::CountdownBadgeBorder, 2.5));
        painter.setBrush(Theme::Colors::CountdownBadgeBg);
        painter.drawEllipse(center, radius, radius);

        // Число обратного отсчета
        painter.setPen(QColor(255, 255, 255, 220));
        QFont countFont(QStringLiteral("Segoe UI"), 42, QFont::Black);
        painter.setFont(countFont);

        QString countStr = QString::number(m_countdownNumber);
        QRectF numRect(center.x() - radius, center.y() - radius - 4, radius * 2, radius * 2);
        painter.drawText(numRect, Qt::AlignCenter, countStr);

        // Подпись под кругом
        painter.setPen(QColor(187, 154, 247, 200));
        QFont hintFont(QStringLiteral("Segoe UI"), 13, QFont::DemiBold);
        painter.setFont(hintFont);
        QRectF hintRect(center.x() - 150, center.y() + radius + 15, 300, 30);
        painter.drawText(hintRect, Qt::AlignCenter, QStringLiteral("Приготовьтесь..."));
    }


    // 9. Вступительное затемнение при старте: экран темный в первой половине секунды (-1000..-500мс)
    // и затем плавно осветляется за 0.5 секунды (-500..0мс)
    // Кинематографический старт: мягкое затемнение в начале (-1000..-500мс)
    // Не полное (полупрозрачное, макс. 110 из 255), плавно осветляется вдвое быстрее за ~0.5 с
    if (currentPreciseMs < -500.0) {
        double t = (-currentPreciseMs - 500.0) / 500.0;
        int fadeAlpha = qBound(0, static_cast<int>(t * 110.0), 110);
        if (fadeAlpha > 0) {
            painter.fillRect(rect(), QColor(10, 6, 20, fadeAlpha));
        }
    }
}