#include "resultswidget.h"
#include "theme.h"
#include "audiomanager.h"
#include "settingsmanager.h"
#include "leaderboardmanager.h"
#include "covermanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QShowEvent>
#include <QResizeEvent>
#include <QLocale>
#include <QStyleOption>
#include <QStyle>
#include <QLayout>

// ============================================================================
// RankBadgeWidget: значок ранга со световым бликом слева направо (SourceAtop)
// ============================================================================
class RankBadgeWidget : public QWidget
{
public:
    explicit RankBadgeWidget(QWidget *parent = nullptr)
        : QWidget(parent)
        , m_rankText(QStringLiteral("S"))
        , m_accentColor(Theme::Colors::RankS)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFixedSize(216, 216);
    }

    void setRank(const QString &rank, const QColor &accent)
    {
        m_rankText = rank;
        m_accentColor = accent;
        m_cachedBadge = QPixmap();
        update();
    }

    void setAnimationState(qreal opacity, qreal scale, qreal shimmerProgress)
    {
        m_opacity = qBound(0.0, opacity, 1.0);
        m_scale = qBound(0.5, scale, 1.25);
        m_shimmerProgress = shimmerProgress;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_opacity <= 0.005) {
            return;
        }

        const qreal dpr = devicePixelRatioF();
        const QSize targetPx(qRound(width() * dpr), qRound(height() * dpr));
        if (m_cachedBadge.isNull() || m_cachedBadge.size() != targetPx) {
            m_cachedBadge = renderBaseBadge(dpr);
        }

        const qreal drawW = width();
        const qreal drawH = height();

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.setOpacity(m_opacity);
        painter.translate(drawW * 0.5, drawH * 0.5);
        painter.scale(m_scale, m_scale);

        if (m_shimmerProgress > 0.0 && m_shimmerProgress < 1.0) {
            QPixmap glintFrame(m_cachedBadge.size());
            glintFrame.setDevicePixelRatio(dpr);
            glintFrame.fill(Qt::transparent);

            QPainter fp(&glintFrame);
            fp.setRenderHint(QPainter::Antialiasing, true);
            fp.setRenderHint(QPainter::SmoothPixmapTransform, true);
            fp.drawPixmap(0, 0, m_cachedBadge);

            fp.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            const qreal span = drawW + 180.0;
            const qreal cx = -90.0 + span * m_shimmerProgress;
            QLinearGradient beam(cx - 58.0, 0.0, cx + 58.0, drawH * 0.45);
            QColor glintCore = Theme::Colors::RankGlintCore;
            QColor glintSoft = glintCore;
            glintSoft.setAlpha(qRound(glintCore.alpha() * 0.45));
            QColor glintZero = glintCore;
            glintZero.setAlpha(0);
            beam.setColorAt(0.0, glintZero);
            beam.setColorAt(0.28, glintSoft);
            beam.setColorAt(0.5, glintCore);
            beam.setColorAt(0.72, glintSoft);
            beam.setColorAt(1.0, glintZero);
            fp.fillRect(QRectF(0.0, 0.0, drawW, drawH), beam);
            fp.end();

            painter.drawPixmap(QPointF(-drawW * 0.5, -drawH * 0.5), glintFrame);
        } else {
            painter.drawPixmap(QPointF(-drawW * 0.5, -drawH * 0.5), m_cachedBadge);
        }
    }

private:
    QPixmap renderBaseBadge(qreal dpr) const
    {
        QPixmap badge(QSize(qRound(width() * dpr), qRound(height() * dpr)));
        badge.setDevicePixelRatio(dpr);
        badge.fill(Qt::transparent);

        QPainter bp(&badge);
        bp.setRenderHint(QPainter::Antialiasing, true);
        bp.setRenderHint(QPainter::TextAntialiasing, true);

        const QPointF center(width() * 0.5, height() * 0.5);
        const qreal outerR = 88.0;
        const qreal innerR = 76.0;

        // Внутренняя подложка значка ранга
        QRadialGradient bgGrad(center, outerR);
        QColor centerTint = m_accentColor.darker(320);
        centerTint.setAlpha(225);
        QColor edgeTint = m_accentColor.darker(480);
        edgeTint.setAlpha(235);
        bgGrad.setColorAt(0.0, centerTint);
        bgGrad.setColorAt(1.0, edgeTint);

        bp.setPen(Qt::NoPen);
        bp.setBrush(bgGrad);
        bp.drawEllipse(center, outerR, outerR);

        // Внешнее неоновое кольцо + тонкое внутреннее кольцо
        bp.setBrush(Qt::NoBrush);
        bp.setPen(QPen(m_accentColor, 4.5));
        bp.drawEllipse(center, outerR - 2.0, outerR - 2.0);

        QColor subtleRing = m_accentColor.lighter(135);
        subtleRing.setAlpha(95);
        bp.setPen(QPen(subtleRing, 1.5));
        bp.drawEllipse(center, innerR, innerR);

        // Векторный контур буквы ранга с градиентом
        int fontSize = 82;
        if (m_rankText.length() >= 4) {
            fontSize = 42;
        } else if (m_rankText.length() >= 2) {
            fontSize = 68;
        }
        QFont font(QStringLiteral("Segoe UI"), fontSize, QFont::Black);
        QPainterPath textPath;
        textPath.addText(0.0, 0.0, font, m_rankText);
        textPath.translate(center - textPath.boundingRect().center());

        QLinearGradient letterGrad(center.x(), center.y() - 48.0, center.x(), center.y() + 48.0);
        letterGrad.setColorAt(0.0, QColor(255, 255, 255));
        letterGrad.setColorAt(0.45, m_accentColor.lighter(135));
        letterGrad.setColorAt(1.0, m_accentColor);

        bp.setPen(QPen(m_accentColor.lighter(145), 1.4));
        bp.setBrush(letterGrad);
        bp.drawPath(textPath);
        bp.end();

        return badge;
    }

    QString m_rankText;
    QColor m_accentColor;
    QPixmap m_cachedBadge;
    qreal m_opacity = 1.0;
    qreal m_scale = 1.0;
    qreal m_shimmerProgress = -1.0;
};

// ============================================================================
// ResultsVeilOverlay: мягкая световая вспышка и осветление при появлении победы
// ============================================================================
class ResultsVeilOverlay : public QWidget
{
public:
    explicit ResultsVeilOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        hide();
    }

    void setState(qreal flashAlpha)
    {
        m_flashAlpha = qBound(0.0, flashAlpha, 1.0);
        if (m_flashAlpha <= 0.004) {
            hide();
        } else {
            if (!isVisible()) {
                show();
            }
            raise();
            update();
        }
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_flashAlpha <= 0.004) {
            return;
        }

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const QPointF focal(width() * 0.34, height() * 0.48);
        const qreal radius = qMax(width(), height()) * 0.82;
        QRadialGradient flash(focal, radius);

        QColor core = Theme::Colors::MenuStartupFlashCore;
        core.setAlpha(qRound(core.alpha() * 1.15 * m_flashAlpha));
        QColor edge = Theme::Colors::MenuStartupFlashEdge;
        edge.setAlpha(qRound(edge.alpha() * m_flashAlpha));

        flash.setColorAt(0.0, core);
        flash.setColorAt(0.55, QColor(
            (core.red() + edge.red()) / 2,
            (core.green() + edge.green()) / 2,
            (core.blue() + edge.blue()) / 2,
            (core.alpha() + edge.alpha()) / 2));
        flash.setColorAt(1.0, edge);
        painter.fillRect(rect(), flash);
    }

private:
    qreal m_flashAlpha = 0.0;
};

// ============================================================================
// ResultsGlassCard: стеклянная карточка с прожектором позади значка ранга
// ============================================================================
class ResultsGlassCard : public QWidget
{
public:
    explicit ResultsGlassCard(QWidget *parent = nullptr)
        : QWidget(parent)
        , m_accentColor(Theme::Colors::RankS)
    {
        setObjectName(QStringLiteral("resultsGlassCard"));
        setStyleSheet(Theme::resultsGlassCardStyle());
    }

    void setRankSpotlight(QWidget *rankWidget, const QColor &accentColor, qreal glowAlpha)
    {
        m_rankWidget = rankWidget;
        m_accentColor = accentColor;
        m_glowAlpha = qBound(0.0, glowAlpha, 1.0);
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        QStyleOption opt;
        opt.initFrom(this);
        style()->drawPrimitive(QStyle::PE_Widget, &opt, &painter, this);

        if (!m_rankWidget || m_glowAlpha <= 0.005) {
            return;
        }

        const QPoint center = m_rankWidget->mapTo(this, QPoint(m_rankWidget->width() / 2, m_rankWidget->height() / 2));
        const qreal radius = qMax(240.0, height() * 0.72);

        QPainterPath clipPath;
        clipPath.addRoundedRect(QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5), 19.0, 19.0);
        painter.setClipPath(clipPath);

        QRadialGradient glow(center, radius);
        QColor cCore = m_accentColor;
        cCore.setAlpha(qRound(145.0 * m_glowAlpha));
        QColor cMid = m_accentColor;
        cMid.setAlpha(qRound(55.0 * m_glowAlpha));
        QColor cEdge = m_accentColor;
        cEdge.setAlpha(0);

        glow.setColorAt(0.0, cCore);
        glow.setColorAt(0.45, cMid);
        glow.setColorAt(1.0, cEdge);
        painter.fillRect(rect(), glow);
    }

private:
    QWidget *m_rankWidget = nullptr;
    QColor m_accentColor;
    qreal m_glowAlpha = 0.0;
};

// ============================================================================
// ResultsWidget Implementation
// ============================================================================

ResultsWidget::ResultsWidget(QWidget *parent)
    : QWidget(parent)
    , m_contentContainer(nullptr)
    , m_coverThumbLabel(nullptr)
    , m_titleLabel(nullptr)
    , m_subtitleLabel(nullptr)
    , m_rankBadge(nullptr)
    , m_scoreValueLabel(nullptr)
    , m_accuracyValueLabel(nullptr)
    , m_maxComboValueLabel(nullptr)
    , m_count300Label(nullptr)
    , m_count200Label(nullptr)
    , m_count100Label(nullptr)
    , m_countMissLabel(nullptr)
    , m_retryBtn(nullptr)
    , m_exitBtn(nullptr)
    , m_cardContainer(nullptr)
    , m_veilOverlay(nullptr)
    , m_entranceAnim(new QVariantAnimation(this))
    , m_rankAccentColor(Theme::Colors::RankS)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();

    m_veilOverlay = new ResultsVeilOverlay(this);
    m_veilOverlay->setGeometry(rect());

    connect(m_entranceAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        applyAnimationProgress(v.toReal());
    });
    connect(m_entranceAnim, &QVariantAnimation::finished, this, [this]() {
        m_contentShot = QPixmap();
        if (m_contentContainer && !m_contentContainer->isVisible()) {
            m_contentContainer->show();
        }
        if (m_veilOverlay) {
            m_veilOverlay->setState(0.0);
        }
    });
}

void ResultsWidget::setupUi()
{
    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(0, 0, 0, 0);

    m_contentContainer = new QWidget(this);
    m_contentContainer->setAttribute(Qt::WA_TranslucentBackground, true);
    m_contentContainer->setAutoFillBackground(false);
    outerLayout->addWidget(m_contentContainer);

    auto *rootLayout = new QVBoxLayout(m_contentContainer);
    rootLayout->setContentsMargins(64, 42, 64, 40);
    rootLayout->setSpacing(24);

    // 1. Верхний блок: Обложка карты, название, метаданные и бейдж прохождения
    auto *headerLayout = new QHBoxLayout();
    headerLayout->setSpacing(18);

    m_coverThumbLabel = new QLabel(m_contentContainer);
    m_coverThumbLabel->setFixedSize(72, 72);
    m_coverThumbLabel->setAlignment(Qt::AlignCenter);
    m_coverThumbLabel->setStyleSheet(Theme::resultsCoverFrameStyle());
    headerLayout->addWidget(m_coverThumbLabel);

    auto *titleTextLayout = new QVBoxLayout();
    titleTextLayout->setSpacing(4);
    titleTextLayout->setAlignment(Qt::AlignVCenter);

    m_titleLabel = new QLabel(QStringLiteral("Название трека"), m_contentContainer);
    m_titleLabel->setStyleSheet(Theme::resultsTitleStyle());

    m_subtitleLabel = new QLabel(QStringLiteral("Исполнитель | Сложность | Автор карты"), m_contentContainer);
    m_subtitleLabel->setStyleSheet(Theme::resultsSubtitleStyle());

    titleTextLayout->addWidget(m_titleLabel);
    titleTextLayout->addWidget(m_subtitleLabel);
    headerLayout->addLayout(titleTextLayout, 1);

    auto *clearBadge = new QLabel(QStringLiteral("КАРТА ПРОЙДЕНА"), m_contentContainer);
    clearBadge->setStyleSheet(Theme::resultsClearBadgeStyle());
    clearBadge->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(clearBadge, 0, Qt::AlignVCenter);

    rootLayout->addLayout(headerLayout);

    // 2. Центральная стеклянная карточка результатов
    m_cardContainer = new ResultsGlassCard(m_contentContainer);
    auto *cardContainer = m_cardContainer;

    auto *shadow = new QGraphicsDropShadowEffect(cardContainer);
    shadow->setBlurRadius(36);
    shadow->setColor(QColor(0, 0, 0, 175));
    shadow->setOffset(0, 12);
    cardContainer->setGraphicsEffect(shadow);

    auto *cardLayout = new QHBoxLayout(cardContainer);
    cardLayout->setContentsMargins(46, 36, 46, 36);
    cardLayout->setSpacing(48);

    // Левая колонка: Значок ранга со световым переливом
    auto *rankLayout = new QVBoxLayout();
    rankLayout->setAlignment(Qt::AlignCenter);
    rankLayout->setSpacing(10);

    m_rankBadge = new RankBadgeWidget(cardContainer);
    rankLayout->addWidget(m_rankBadge, 0, Qt::AlignCenter);

    auto *rankTitle = new QLabel(QStringLiteral("РАНГ ПРОХОЖДЕНИЯ"), cardContainer);
    rankTitle->setAlignment(Qt::AlignCenter);
    rankTitle->setStyleSheet(Theme::resultsCaptionStyle());
    rankLayout->addWidget(rankTitle);

    cardLayout->addLayout(rankLayout);

    // Правая колонка: Итоговый счет + Точность / Комбо + 4 карточки попаданий
    auto *rightStatsLayout = new QVBoxLayout();
    rightStatsLayout->setAlignment(Qt::AlignVCenter);
    rightStatsLayout->setSpacing(18);

    auto *heroPanel = new QWidget(cardContainer);
    heroPanel->setObjectName(QStringLiteral("resultsHeroPanel"));
    heroPanel->setStyleSheet(Theme::resultsHeroPanelStyle());
    auto *heroLayout = new QHBoxLayout(heroPanel);
    heroLayout->setContentsMargins(24, 18, 24, 18);
    heroLayout->setSpacing(28);

    auto *scoreBlock = new QVBoxLayout();
    scoreBlock->setSpacing(2);
    auto *scoreTitle = new QLabel(QStringLiteral("ИТОГОВЫЙ СЧЕТ"), heroPanel);
    scoreTitle->setStyleSheet(Theme::resultsCaptionStyle());
    m_scoreValueLabel = new QLabel(QStringLiteral("0"), heroPanel);
    m_scoreValueLabel->setStyleSheet(Theme::resultsScoreValueStyle());
    scoreBlock->addWidget(scoreTitle);
    scoreBlock->addWidget(m_scoreValueLabel);
    heroLayout->addLayout(scoreBlock, 2);

    auto *accBlock = new QVBoxLayout();
    accBlock->setSpacing(2);
    accBlock->setAlignment(Qt::AlignVCenter);
    auto *accTitle = new QLabel(QStringLiteral("ТОЧНОСТЬ"), heroPanel);
    accTitle->setStyleSheet(Theme::resultsCaptionStyle());
    m_accuracyValueLabel = new QLabel(QStringLiteral("100.00%"), heroPanel);
    m_accuracyValueLabel->setStyleSheet(Theme::resultsMetricValueStyle(Theme::Colors::AccentPurpleLight));
    accBlock->addWidget(accTitle);
    accBlock->addWidget(m_accuracyValueLabel);
    heroLayout->addLayout(accBlock, 1);

    auto *comboBlock = new QVBoxLayout();
    comboBlock->setSpacing(2);
    comboBlock->setAlignment(Qt::AlignVCenter);
    auto *comboTitle = new QLabel(QStringLiteral("МАКС. КОМБО"), heroPanel);
    comboTitle->setStyleSheet(Theme::resultsCaptionStyle());
    m_maxComboValueLabel = new QLabel(QStringLiteral("0x"), heroPanel);
    m_maxComboValueLabel->setStyleSheet(Theme::resultsMetricValueStyle(Theme::Colors::RankS));
    comboBlock->addWidget(comboTitle);
    comboBlock->addWidget(m_maxComboValueLabel);
    heroLayout->addLayout(comboBlock, 1);

    rightStatsLayout->addWidget(heroPanel);

    // Сетка 2x2 с оценками точности
    auto *hitsGrid = new QGridLayout();
    hitsGrid->setSpacing(14);

    hitsGrid->addWidget(createStatCard(QStringLiteral("ИДЕАЛЬНО (300)"), Theme::Colors::AccentPurpleLight, m_count300Label), 0, 0);
    hitsGrid->addWidget(createStatCard(QStringLiteral("ХОРОШО (200)"), Theme::Colors::Success, m_count200Label), 0, 1);
    hitsGrid->addWidget(createStatCard(QStringLiteral("СОЙДЕТ (100)"), Theme::Colors::Warning, m_count100Label), 1, 0);
    hitsGrid->addWidget(createStatCard(QStringLiteral("ПРОМАХИ (MISS)"), Theme::Colors::Danger, m_countMissLabel), 1, 1);

    rightStatsLayout->addLayout(hitsGrid);
    cardLayout->addLayout(rightStatsLayout, 1);

    rootLayout->addWidget(cardContainer, 1);

    // 3. Нижняя панель действий
    auto *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(16);

    m_retryBtn = new QPushButton(QStringLiteral("Повторить карту"), m_contentContainer);
    m_retryBtn->setCursor(Qt::PointingHandCursor);
    m_retryBtn->setStyleSheet(Theme::primaryButtonStyle());
    m_retryBtn->setFixedHeight(48);
    m_retryBtn->setMinimumWidth(200);
    connect(m_retryBtn, &QPushButton::clicked, this, [this]() {
        AudioManager::instance().stopClearSound();
        AudioManager::instance().playClickSound();
        emit retryRequested(m_result.beatmap);
    });

    m_exitBtn = new QPushButton(QStringLiteral("Выход в меню"), m_contentContainer);
    m_exitBtn->setCursor(Qt::PointingHandCursor);
    m_exitBtn->setStyleSheet(Theme::secondaryButtonStyle());
    m_exitBtn->setFixedHeight(48);
    m_exitBtn->setMinimumWidth(180);
    connect(m_exitBtn, &QPushButton::clicked, this, [this]() {
        AudioManager::instance().stopClearSound();
        AudioManager::instance().playClickSound();
        emit exitRequested();
    });

    bottomLayout->addStretch(1);
    bottomLayout->addWidget(m_retryBtn);
    bottomLayout->addWidget(m_exitBtn);

    rootLayout->addLayout(bottomLayout);
}

QWidget* ResultsWidget::createStatCard(const QString &title, const QColor &accentColor, QLabel *&outValLabel)
{
    auto *card = new QWidget(this);
    card->setObjectName(QStringLiteral("resultsStatTile"));
    card->setStyleSheet(Theme::resultsStatTileStyle(accentColor));
    card->setMinimumSize(190, 82);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(18, 12, 16, 12);
    layout->setSpacing(4);
    layout->setAlignment(Qt::AlignVCenter | Qt::AlignLeft);

    auto *titleLbl = new QLabel(title, card);
    titleLbl->setStyleSheet(Theme::resultsCaptionStyle());

    auto *valLbl = new QLabel(QStringLiteral("0"), card);
    valLbl->setStyleSheet(Theme::resultsJudgmentValueStyle(accentColor));

    layout->addWidget(titleLbl);
    layout->addWidget(valLbl);
    outValLabel = valLbl;

    return card;
}

void ResultsWidget::displayResult(const GameResult &result)
{
    m_result = result;
    m_cachedBg = QPixmap();

    QPixmap cover = result.beatmap.coverImage;
    if (cover.isNull()) {
        cover = CoverManager::standardCoverPixmap(CoverManager::StandardCover::Standard2);
    }
    if (m_coverThumbLabel && !cover.isNull()) {
        m_coverThumbLabel->setPixmap(CoverManager::createRoundedThumbnail(cover, 70, 10));
    }

    m_titleLabel->setText(result.beatmap.meta.title.isEmpty()
        ? QStringLiteral("Без названия")
        : result.beatmap.meta.title);

    m_subtitleLabel->setText(QStringLiteral("%1 | Сложность: %2 | Автор карты: %3")
        .arg(result.beatmap.meta.artist.isEmpty() ? QStringLiteral("Unknown Artist") : result.beatmap.meta.artist,
             result.beatmap.meta.difficultyName.isEmpty() ? QStringLiteral("Нормально") : result.beatmap.meta.difficultyName,
             result.beatmap.meta.mapper.isEmpty() ? QStringLiteral("Player") : result.beatmap.meta.mapper));

    // Выбор акцентного цвета значка ранга
    QColor rankColor = Theme::Colors::TextMuted;
    if (result.rank == QStringLiteral("SS")) {
        rankColor = Theme::Colors::RankSS;
    } else if (result.rank == QStringLiteral("S")) {
        rankColor = Theme::Colors::RankS;
    } else if (result.rank == QStringLiteral("A")) {
        rankColor = Theme::Colors::RankA;
    } else if (result.rank == QStringLiteral("B")) {
        rankColor = Theme::Colors::RankB;
    } else if (result.rank == QStringLiteral("C")) {
        rankColor = Theme::Colors::RankC;
    } else if (result.rank == QStringLiteral("FAIL")) {
        rankColor = Theme::Colors::RankFail;
    }
    m_rankAccentColor = rankColor;
    if (m_rankBadge) {
        m_rankBadge->setRank(result.rank, rankColor);
    }

    m_pendingAnimation = true;
    applyAnimationProgress(0.0);

    // Автоматическая фиксация рекорда в локальной базе и отправка в таблицу лидеров (п. 4.8 ТЗ)
    if (result.isClear && !result.beatmap.id.isEmpty()) {
        SettingsManager::instance().ensureUserSecretKey();
        ScoreRecord record(
            SettingsManager::instance().nickname(),
            result.score,
            result.accuracy,
            result.maxCombo,
            result.count300,
            result.count200,
            result.count100,
            result.countMiss,
            QString(),
            SettingsManager::instance().userId()
        );
        LeaderboardManager::instance().submitScore(result.beatmap.id, record);
    }
}

void ResultsWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_veilOverlay) {
        m_veilOverlay->setGeometry(rect());
    }
    if (m_pendingAnimation) {
        m_pendingAnimation = false;
        playEntranceAnimation();
    }
}

void ResultsWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_cachedBg = QPixmap();
    if (m_veilOverlay) {
        m_veilOverlay->setGeometry(rect());
    }
    if (m_entranceAnim->state() == QAbstractAnimation::Running && !m_contentShot.isNull()) {
        captureContentSnapshot();
        if (m_contentContainer && !m_contentShot.isNull()) {
            m_contentContainer->hide();
        }
    }
}

void ResultsWidget::captureContentSnapshot()
{
    if (!m_contentContainer || width() <= 0 || height() <= 0) {
        return;
    }
    m_contentContainer->show();
    m_contentContainer->setGeometry(rect());
    m_contentContainer->ensurePolished();

    const QList<QWidget*> widgets = m_contentContainer->findChildren<QWidget*>();
    for (QWidget *w : widgets) {
        w->ensurePolished();
    }

    if (m_contentContainer->layout()) {
        m_contentContainer->layout()->activate();
    }
    const QList<QLayout*> layouts = m_contentContainer->findChildren<QLayout*>();
    for (QLayout *ly : layouts) {
        ly->activate();
    }
    if (m_contentContainer->layout()) {
        m_contentContainer->layout()->activate();
    }

    m_contentShot = m_contentContainer->grab();
}

void ResultsWidget::playEntranceAnimation()
{
    m_entranceAnim->stop();
    applyAnimationProgress(0.0);
    captureContentSnapshot();
    if (m_contentContainer && !m_contentShot.isNull()) {
        m_contentContainer->hide();
    }

    m_entranceAnim->setDuration(1140);
    m_entranceAnim->setEasingCurve(QEasingCurve::Linear);
    m_entranceAnim->setStartValue(0.0);
    m_entranceAnim->setEndValue(1.0);
    m_entranceAnim->start();
}

void ResultsWidget::applyAnimationProgress(qreal progress)
{
    const qreal t = qBound(0.0, progress, 1.0);
    const QEasingCurve outCubic(QEasingCurve::OutCubic);
    const QEasingCurve outBack(QEasingCurve::OutBack);

    // 0. Мягкое осветление фона и вспышка после растворения игрового экрана
    m_bgBrightenProgress = outCubic.valueForProgress(qBound(0.0, (t - 0.04) / 0.42, 1.0));
    qreal flashAlpha = 0.0;
    if (t >= 0.06 && t < 0.44) {
        const qreal flashT = 1.0 - ((t - 0.06) / 0.38);
        flashAlpha = flashT * flashT;
    }

    if (m_veilOverlay) {
        m_veilOverlay->setState(flashAlpha);
    }

    // 0.5. Плавное появление всего меню победы (шапка, карточка, кнопки)
    const qreal contentT = outCubic.valueForProgress(qBound(0.0, (t - 0.08) / 0.36, 1.0));
    m_contentAlpha = contentT;
    m_contentOffsetY = 42.0 * (1.0 - contentT);
    if (t >= 0.44 && !m_contentShot.isNull()) {
        m_contentShot = QPixmap();
        if (m_contentContainer && !m_contentContainer->isVisible()) {
            m_contentContainer->show();
        }
    }

    // 1. Значок ранга: выразительное масштабирование, прожектор внутри карточки за рангом и блик по буквам
    const qreal badgeT = qBound(0.0, (t - 0.42) / 0.34, 1.0);
    const qreal badgeScale = 0.50 + 0.50 * outBack.valueForProgress(badgeT);
    const qreal badgeOpacity = outCubic.valueForProgress(qBound(0.0, (t - 0.42) / 0.18, 1.0));
    const qreal shimmerT = (t >= 0.56 && t <= 0.98) ? ((t - 0.56) / 0.42) : -1.0;

    if (t < 0.42) {
        m_rankGlowAlpha = 0.0;
    } else if (t < 0.70) {
        m_rankGlowAlpha = outCubic.valueForProgress((t - 0.42) / 0.28);
    } else {
        m_rankGlowAlpha = 1.0 - 0.45 * outCubic.valueForProgress((t - 0.70) / 0.30);
    }

    if (m_cardContainer) {
        m_cardContainer->setRankSpotlight(m_rankBadge, m_rankAccentColor, m_rankGlowAlpha);
    }
    if (m_rankBadge) {
        m_rankBadge->setAnimationState(badgeOpacity, badgeScale, shimmerT);
    }
    update();

    // 2. Плавный накат итоговых чисел (счет, точность, комбо, оценки)
    const qreal countT = outCubic.valueForProgress(qBound(0.0, (t - 0.38) / 0.48, 1.0));
    const int curScore = qRound(m_result.score * countT);
    const double curAcc = m_result.accuracy * countT;
    const int curCombo = qRound(m_result.maxCombo * countT);

    const QLocale ruLocale(QLocale::Russian);
    if (m_scoreValueLabel) {
        m_scoreValueLabel->setText(ruLocale.toString(curScore));
    }
    if (m_accuracyValueLabel) {
        m_accuracyValueLabel->setText(QString::asprintf("%.2f%%", curAcc));
    }
    if (m_maxComboValueLabel) {
        m_maxComboValueLabel->setText(QStringLiteral("%1x").arg(curCombo));
    }
    if (m_count300Label) {
        m_count300Label->setText(QString::number(qRound(m_result.count300 * countT)));
    }
    if (m_count200Label) {
        m_count200Label->setText(QString::number(qRound(m_result.count200 * countT)));
    }
    if (m_count100Label) {
        m_count100Label->setText(QString::number(qRound(m_result.count100 * countT)));
    }
    if (m_countMissLabel) {
        m_countMissLabel->setText(QString::number(qRound(m_result.countMiss * countT)));
    }
}

void ResultsWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);

    QPixmap cover = m_result.beatmap.coverImage;
    if (cover.isNull()) {
        cover = CoverManager::standardCoverPixmap(CoverManager::StandardCover::Standard2);
    }

    if (!cover.isNull() && !size().isEmpty() && width() > 0 && height() > 0) {
        const qreal dpr = devicePixelRatioF();
        if (m_cachedBg.isNull() || m_cachedBgSize != size() || !qFuzzyCompare(m_cachedBgDpr, dpr)) {
            const QSize targetPx(qRound(width() * dpr), qRound(height() * dpr));
            QPixmap scaled = cover.scaled(targetPx, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            scaled.setDevicePixelRatio(dpr);

            QPixmap baked(targetPx);
            baked.setDevicePixelRatio(dpr);
            baked.fill(Qt::black);

            QPainter bp(&baked);
            const qreal sx = (scaled.width() / dpr - width()) * 0.5;
            const qreal sy = (scaled.height() / dpr - height()) * 0.5;
            bp.drawPixmap(QPointF(-sx, -sy), scaled);
            bp.fillRect(QRectF(0.0, 0.0, width(), height()), Theme::Colors::ResultsBackdropOverlay);
            bp.end();

            m_cachedBg = baked;
            m_cachedBgSize = size();
            m_cachedBgDpr = dpr;
        }
        painter.drawPixmap(0, 0, m_cachedBg);
    } else {
        Theme::paintWindowBackground(&painter, rect());
    }

    // Плавное осветление экрана на старте меню победы
    if (m_bgBrightenProgress < 0.995) {
        const int extraDim = qRound(140.0 * (1.0 - m_bgBrightenProgress));
        if (extraDim > 0) {
            painter.fillRect(rect(), QColor(10, 6, 20, extraDim));
        }
    }

    if (!m_contentShot.isNull() && m_contentAlpha > 0.004) {
        painter.save();
        painter.setOpacity(m_contentAlpha);
        painter.drawPixmap(QPointF(0.0, m_contentOffsetY), m_contentShot);
        painter.restore();
    }
}
