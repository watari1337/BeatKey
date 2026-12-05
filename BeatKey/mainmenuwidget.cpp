#include "mainmenuwidget.h"
#include "settingsmanager.h"
#include "theme.h"
#include "audiomanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QMouseEvent>
#include <QShowEvent>
#include <QResizeEvent>
#include <QFile>
#include <QApplication>
#include <cmath>

namespace {

QColor lerpColor(const QColor &a, const QColor &b, qreal t)
{
    const qreal k = qBound(0.0, t, 1.0);
    return QColor(
        qRound(a.red()   + (b.red()   - a.red())   * k),
        qRound(a.green() + (b.green() - a.green()) * k),
        qRound(a.blue()  + (b.blue()  - a.blue())  * k),
        qRound(a.alpha() + (b.alpha() - a.alpha()) * k)
    );
}

} // namespace

// ============================================================================
// MainMenuLogoWidget: прозрачный PNG логотип с анимацией появления и бликом
// ============================================================================
class MainMenuLogoWidget : public QWidget
{
public:
    explicit MainMenuLogoWidget(const QPixmap &logoPixmap, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_logo(logoPixmap)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFixedSize(430, 114);
    }

    void setAnimationState(qreal opacity, qreal scale, qreal offsetY, qreal shimmerProgress, qreal glowAlpha = 0.0)
    {
        m_opacity = qBound(0.0, opacity, 1.0);
        m_scale = qBound(0.5, scale, 1.25);
        m_offsetY = offsetY;
        m_shimmerProgress = shimmerProgress;
        m_glowAlpha = qBound(0.0, glowAlpha, 1.0);
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_logo.isNull() || m_opacity <= 0.005) {
            return;
        }

        const qreal dpr = devicePixelRatioF();
        const QSize targetPx(qRound(430.0 * dpr), qRound(108.0 * dpr));
        if (m_cachedScaled.isNull() || m_cachedScaled.size() != targetPx) {
            m_cachedScaled = m_logo.scaled(targetPx, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            m_cachedScaled.setDevicePixelRatio(dpr);
        }

        const qreal drawW = m_cachedScaled.width() / dpr;
        const qreal drawH = m_cachedScaled.height() / dpr;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.setOpacity(m_opacity);

        const QPointF center(width() * 0.5, height() * 0.5 + m_offsetY);
        painter.translate(center);
        painter.scale(m_scale, m_scale);

        if (m_shimmerProgress > 0.0 && m_shimmerProgress < 1.0) {
            QPixmap glintFrame(m_cachedScaled.size());
            glintFrame.setDevicePixelRatio(dpr);
            glintFrame.fill(Qt::transparent);

            QPainter fp(&glintFrame);
            fp.setRenderHint(QPainter::Antialiasing, true);
            fp.setRenderHint(QPainter::SmoothPixmapTransform, true);
            fp.drawPixmap(0, 0, m_cachedScaled);

            fp.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            const qreal span = drawW + 220.0;
            const qreal cx = -110.0 + span * m_shimmerProgress;
            QLinearGradient beam(cx - 76.0, 0.0, cx + 76.0, 48.0);
            QColor glintCore = Theme::Colors::MenuLogoGlintCore;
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
            painter.drawPixmap(QPointF(-drawW * 0.5, -drawH * 0.5), m_cachedScaled);
        }
    }

private:
    QPixmap m_logo;
    QPixmap m_cachedScaled;
    qreal m_opacity = 1.0;
    qreal m_scale = 1.0;
    qreal m_offsetY = 0.0;
    qreal m_shimmerProgress = -1.0;
    qreal m_glowAlpha = 0.0;
};

// ============================================================================
// AnimatedSubtitleWidget: подзаголовок под логотипом с плавным появлением
// ============================================================================
class AnimatedSubtitleWidget : public QWidget
{
public:
    explicit AnimatedSubtitleWidget(const QString &text, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_text(text)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
        setFixedSize(460, 22);
    }

    void setAnimationState(qreal opacity, qreal offsetY)
    {
        m_opacity = qBound(0.0, opacity, 1.0);
        m_offsetY = offsetY;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_opacity <= 0.005) {
            return;
        }

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setOpacity(m_opacity);

        QFont font(QStringLiteral("Segoe UI"));
        font.setPixelSize(12);
        font.setWeight(QFont::DemiBold);
        font.setLetterSpacing(QFont::AbsoluteSpacing, 4.0);
        painter.setFont(font);
        painter.setPen(Theme::Colors::AccentPurpleLight);

        painter.drawText(QRectF(0.0, m_offsetY, width(), height()), Qt::AlignCenter, m_text);
    }

private:
    QString m_text;
    qreal m_opacity = 1.0;
    qreal m_offsetY = 0.0;
};

// ============================================================================
// MenuScreenVeilOverlay: мягкая световая вспышка при старте и затемнение при выходе
// ============================================================================
class MenuScreenVeilOverlay : public QWidget
{
public:
    explicit MenuScreenVeilOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        hide();
    }

    void setFlashAlpha(qreal alpha)
    {
        m_flashAlpha = qBound(0.0, alpha, 1.0);
        syncVisibility();
    }

    void setExitFadeAlpha(qreal alpha)
    {
        m_exitFadeAlpha = qBound(0.0, alpha, 1.0);
        syncVisibility();
    }

    void setIntroFlyby(qreal darkAlpha, qreal logoProgress, qreal logoAlpha, const QPixmap &logoPixmap)
    {
        m_introDarkAlpha = qBound(0.0, darkAlpha, 1.0);
        m_introLogoProgress = qBound(0.0, logoProgress, 1.0);
        m_introLogoAlpha = qBound(0.0, logoAlpha, 1.0);
        if (!logoPixmap.isNull() && m_introLogo.isNull()) {
            m_introLogo = logoPixmap;
            m_cachedIntroLogo = QPixmap();
        }
        syncVisibility();
    }

    void setInputBlocked(bool blocked)
    {
        m_blockInput = blocked;
        setAttribute(Qt::WA_TransparentForMouseEvents, !blocked);
        syncVisibility();
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (m_blockInput) {
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_flashAlpha <= 0.004 && m_exitFadeAlpha <= 0.004
            && m_introDarkAlpha <= 0.004 && m_introLogoAlpha <= 0.004) {
            return;
        }

        QPainter painter(this);

        if (m_introDarkAlpha > 0.004) {
            QColor dark = Theme::Colors::MenuExitFadeOverlay;
            dark.setAlpha(qRound(255.0 * m_introDarkAlpha));
            painter.fillRect(rect(), dark);
        }

        if (m_introLogoAlpha > 0.004 && !m_introLogo.isNull()) {
            const qreal dpr = devicePixelRatioF();
            const QSize targetPx(qRound(width() * 0.84 * dpr), qRound(height() * 0.46 * dpr));
            if (targetPx.width() > 0 && targetPx.height() > 0) {
                if (m_cachedIntroLogo.isNull() || m_cachedIntroTargetSize != targetPx) {
                    m_cachedIntroTargetSize = targetPx;
                    m_cachedIntroLogo = m_introLogo.scaled(targetPx, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    m_cachedIntroLogo.setDevicePixelRatio(dpr);
                }

                const qreal drawW = m_cachedIntroLogo.width() / dpr;
                const qreal drawH = m_cachedIntroLogo.height() / dpr;
                const qreal u = m_introLogoProgress;
                // Плавное кинематографическое скольжение и единый ровный масштаб без рывков
                const qreal glideProgress = 0.26 * u + 0.74 * (1.0 - std::pow(1.0 - u, 3.4));
                const qreal startX = -drawW * 0.55;
                const qreal endX = width() * 0.54;
                const qreal cx = startX + (endX - startX) * glideProgress;
                const qreal cy = height() * 0.5;
                const qreal scale = 0.92 + 0.14 * (1.0 - std::pow(1.0 - u, 2.2));
                const qreal trailStrength = qBound(0.18, 1.0 - u * 0.82, 1.0);

                painter.save();
                painter.setRenderHint(QPainter::Antialiasing, true);
                painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

                // 1. Вытянутое вдоль всего логотипа бесшовное свечение
                {
                    painter.save();
                    const qreal sx = 2.6;
                    painter.translate(cx, cy);
                    painter.scale(sx, 1.0);
                    const qreal glowRadius = qMax(width() / sx, static_cast<qreal>(height())) * 0.52;
                    QRadialGradient glow(QPointF(0.0, 0.0), glowRadius);
                    QColor glowCore = Theme::Colors::AccentPurpleLight;
                    glowCore.setAlpha(qRound(62.0 * m_introLogoAlpha));
                    QColor glowMid = Theme::Colors::AccentPurple;
                    glowMid.setAlpha(qRound(26.0 * m_introLogoAlpha));
                    QColor glowEdge = Theme::Colors::AccentPurple;
                    glowEdge.setAlpha(0);
                    glow.setColorAt(0.0, glowCore);
                    glow.setColorAt(0.45, glowMid);
                    glow.setColorAt(1.0, glowEdge);
                    painter.fillRect(QRectF(-cx / sx, -cy, width() / sx, height()), glow);
                    painter.restore();
                }

                // 2. Парящие частицы-ромбики и тонкие скоростные линии
                {
                    struct Particle { qreal x0; qreal y0; qreal speedX; qreal driftY; qreal size; qreal alpha; };
                    static const Particle particles[] = {
                        { 0.12, 0.24, 0.22, -0.04, 4.5, 0.38 },
                        { 0.25, 0.72, 0.18,  0.03, 3.5, 0.30 },
                        { 0.34, 0.31, 0.28, -0.02, 5.0, 0.42 },
                        { 0.48, 0.68, 0.20,  0.04, 4.0, 0.34 },
                        { 0.55, 0.22, 0.24, -0.03, 3.5, 0.28 },
                        { 0.67, 0.76, 0.19,  0.02, 4.5, 0.35 },
                        { 0.76, 0.36, 0.26, -0.03, 3.8, 0.32 },
                        { 0.84, 0.61, 0.21,  0.03, 5.0, 0.40 },
                        { 0.18, 0.52, 0.30, -0.02, 3.2, 0.26 },
                        { 0.42, 0.44, 0.25,  0.02, 4.2, 0.30 }
                    };
                    painter.setPen(Qt::NoPen);
                    for (const auto &pt : particles) {
                        const qreal px = width() * std::fmod(pt.x0 + u * pt.speedX, 1.0);
                        const qreal py = height() * (pt.y0 + u * pt.driftY);
                        QColor pc = Theme::Colors::AccentPurpleLight;
                        pc.setAlpha(qRound(255.0 * pt.alpha * m_introLogoAlpha));
                        painter.setBrush(pc);
                        QPolygonF diamond;
                        diamond << QPointF(px, py - pt.size)
                                << QPointF(px + pt.size, py)
                                << QPointF(px, py + pt.size)
                                << QPointF(px - pt.size, py);
                        painter.drawPolygon(diamond);
                    }

                    struct SpeedLine { qreal yRel; qreal len; qreal speed; qreal alpha; qreal thickness; };
                    static const SpeedLine lines[] = {
                        { 0.26, 220.0, 1.45, 0.16, 1.4 },
                        { 0.35, 140.0, 1.15, 0.11, 1.0 },
                        { 0.44, 280.0, 1.65, 0.20, 1.6 },
                        { 0.56, 185.0, 1.30, 0.14, 1.2 },
                        { 0.65, 250.0, 1.55, 0.18, 1.5 },
                        { 0.74, 130.0, 1.10, 0.10, 1.0 }
                    };
                    for (const auto &ln : lines) {
                        const qreal span = width() + ln.len * 2.0;
                        const qreal lx = -ln.len + std::fmod(u * ln.speed, 1.0) * span;
                        const qreal ly = height() * ln.yRel;
                        QLinearGradient lineGrad(lx, ly, lx + ln.len, ly);
                        QColor c0 = Theme::Colors::AccentPurpleLight;
                        c0.setAlpha(0);
                        QColor c1 = Theme::Colors::AccentPurpleLight;
                        c1.setAlpha(qRound(255.0 * ln.alpha * m_introLogoAlpha));
                        lineGrad.setColorAt(0.0, c0);
                        lineGrad.setColorAt(0.75, c1);
                        lineGrad.setColorAt(1.0, c0);
                        painter.setPen(QPen(QBrush(lineGrad), ln.thickness, Qt::SolidLine, Qt::RoundCap));
                        painter.drawLine(QPointF(lx, ly), QPointF(lx + ln.len, ly));
                    }
                }

                // 5. Шлейф движения и сам логотип с бликом
                painter.translate(cx, cy);
                painter.scale(scale, scale);

                painter.setOpacity(m_introLogoAlpha * 0.06 * trailStrength);
                painter.drawPixmap(QPointF(-58.0 * trailStrength - drawW * 0.5, -drawH * 0.5), m_cachedIntroLogo);
                painter.setOpacity(m_introLogoAlpha * 0.14 * trailStrength);
                painter.drawPixmap(QPointF(-26.0 * trailStrength - drawW * 0.5, -drawH * 0.5), m_cachedIntroLogo);

                const qreal glintT = (u >= 0.20 && u <= 0.92) ? ((u - 0.20) / 0.72) : -1.0;
                if (glintT > 0.0 && glintT < 1.0) {
                    QPixmap glintFrame(m_cachedIntroLogo.size());
                    glintFrame.setDevicePixelRatio(dpr);
                    glintFrame.fill(Qt::transparent);

                    QPainter fp(&glintFrame);
                    fp.setRenderHint(QPainter::Antialiasing, true);
                    fp.setRenderHint(QPainter::SmoothPixmapTransform, true);
                    fp.drawPixmap(0, 0, m_cachedIntroLogo);
                    fp.setCompositionMode(QPainter::CompositionMode_SourceAtop);

                    const qreal span = drawW + 240.0;
                    const qreal gx = -120.0 + span * glintT;
                    QLinearGradient beam(gx - 90.0, 0.0, gx + 90.0, 60.0);
                    QColor glintCore = Theme::Colors::MenuLogoGlintCore;
                    QColor glintSoft = glintCore;
                    glintSoft.setAlpha(qRound(glintCore.alpha() * 0.45));
                    QColor glintZero = glintCore;
                    glintZero.setAlpha(0);
                    beam.setColorAt(0.0, glintZero);
                    beam.setColorAt(0.3, glintSoft);
                    beam.setColorAt(0.5, glintCore);
                    beam.setColorAt(0.7, glintSoft);
                    beam.setColorAt(1.0, glintZero);
                    fp.fillRect(QRectF(0.0, 0.0, drawW, drawH), beam);
                    fp.end();

                    painter.setOpacity(m_introLogoAlpha);
                    painter.drawPixmap(QPointF(-drawW * 0.5, -drawH * 0.5), glintFrame);
                } else {
                    painter.setOpacity(m_introLogoAlpha);
                    painter.drawPixmap(QPointF(-drawW * 0.5, -drawH * 0.5), m_cachedIntroLogo);
                }
                painter.restore();

                // Быстро исчезающее стартовое затемнение из полной темноты (в 2 раза мягче)
                if (u < 0.40) {
                    const qreal k = u / 0.40;
                    const qreal blackAlpha = (1.0 - k) * (1.0 - k);
                    QColor startVeil = Theme::Colors::MenuExitFadeOverlay;
                    startVeil.setAlpha(qRound(255.0 * blackAlpha));
                    painter.fillRect(rect(), startVeil);
                }

                // Быстрое осветление в конце пролета для плавного перехода во вспышку
                if (u > 0.78) {
                    const qreal k = (u - 0.78) / 0.22;
                    const qreal preFlash = k * k;
                    const QPointF focal(width() * 0.5, height() * 0.34);
                    const qreal radius = qMax(width(), height()) * 0.78;
                    QRadialGradient flash(focal, radius);
                    QColor core = Theme::Colors::MenuStartupFlashCore;
                    core.setAlpha(qRound(core.alpha() * preFlash));
                    QColor edge = Theme::Colors::MenuStartupFlashEdge;
                    edge.setAlpha(qRound(edge.alpha() * preFlash));
                    flash.setColorAt(0.0, core);
                    flash.setColorAt(0.55, lerpColor(core, edge, 0.55));
                    flash.setColorAt(1.0, edge);
                    painter.fillRect(rect(), flash);
                }
            }
        }

        if (m_flashAlpha > 0.004) {
            const QPointF focal(width() * 0.5, height() * 0.34);
            const qreal radius = qMax(width(), height()) * 0.78;
            QRadialGradient flash(focal, radius);

            QColor core = Theme::Colors::MenuStartupFlashCore;
            core.setAlpha(qRound(core.alpha() * m_flashAlpha));
            QColor edge = Theme::Colors::MenuStartupFlashEdge;
            edge.setAlpha(qRound(edge.alpha() * m_flashAlpha));

            flash.setColorAt(0.0, core);
            flash.setColorAt(0.55, lerpColor(core, edge, 0.55));
            flash.setColorAt(1.0, edge);
            painter.fillRect(rect(), flash);
        }

        if (m_exitFadeAlpha > 0.004) {
            QColor veil = Theme::Colors::MenuExitFadeOverlay;
            veil.setAlpha(qRound(255.0 * m_exitFadeAlpha));
            painter.fillRect(rect(), veil);
        }
    }

private:
    void syncVisibility()
    {
        if (!m_blockInput && m_flashAlpha <= 0.004 && m_exitFadeAlpha <= 0.004
            && m_introDarkAlpha <= 0.004 && m_introLogoAlpha <= 0.004) {
            hide();
        } else {
            if (!isVisible()) {
                show();
            }
            raise();
            update();
        }
    }

    qreal m_flashAlpha = 0.0;
    qreal m_exitFadeAlpha = 0.0;
    qreal m_introDarkAlpha = 0.0;
    qreal m_introLogoProgress = 0.0;
    qreal m_introLogoAlpha = 0.0;
    bool m_blockInput = false;
    QPixmap m_introLogo;
    QPixmap m_cachedIntroLogo;
    QSize m_cachedIntroTargetSize;
};

// ============================================================================
// MainMenuButton: полупрозрачная кнопка меню с векторной иконкой и плавным заполнением
// ============================================================================
class MainMenuButton : public QPushButton
{
public:
    enum class IconType {
        Play,
        Editor,
        Settings,
        Exit,
        None
    };

    enum class StyleVariant {
        GlassPurple,
        GlassRed
    };

    MainMenuButton(const QString &text,
                   IconType iconType,
                   QWidget *parent = nullptr,
                   bool compact = false,
                   StyleVariant variant = StyleVariant::GlassPurple)
        : QPushButton(text, parent)
        , m_iconType(iconType)
        , m_variant(variant)
        , m_compact(compact)
        , m_hoverAnim(new QVariantAnimation(this))
        , m_pressAnim(new QVariantAnimation(this))
    {
        setFixedSize(m_compact ? 174 : 360, m_compact ? 46 : 56);
        setCursor(Qt::PointingHandCursor);
        setFlat(true);
        setFocusPolicy(Qt::NoFocus);
        setAttribute(Qt::WA_Hover, true);

        m_hoverAnim->setDuration(220);
        m_hoverAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_hoverAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_hoverProgress = v.toReal();
            update();
        });

        m_pressAnim->setDuration(90);
        m_pressAnim->setEasingCurve(QEasingCurve::OutQuad);
        connect(m_pressAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_pressProgress = v.toReal();
            update();
        });
    }

    void setEntranceState(qreal opacity, qreal offsetY)
    {
        m_entranceAlpha = qBound(0.0, opacity, 1.0);
        m_entranceOffsetY = offsetY;
        update();
    }

    void clearInteractionState()
    {
        m_hoverAnim->stop();
        m_pressAnim->stop();
        m_hoverProgress = 0.0;
        m_pressProgress = 0.0;
        setCursor(Qt::ArrowCursor);
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QPushButton::enterEvent(event);
        if (!isEnabled()) {
            return;
        }
        if (isVisible()) {
            AudioManager::instance().playHoverSound();
        }
        m_hoverAnim->stop();
        m_hoverAnim->setDuration(210);
        m_hoverAnim->setStartValue(m_hoverProgress);
        m_hoverAnim->setEndValue(1.0);
        m_hoverAnim->start();
    }

    void leaveEvent(QEvent *event) override
    {
        QPushButton::leaveEvent(event);
        m_hoverAnim->stop();
        m_hoverAnim->setDuration(250);
        m_hoverAnim->setStartValue(m_hoverProgress);
        m_hoverAnim->setEndValue(0.0);
        m_hoverAnim->start();
    }

    void hideEvent(QHideEvent *event) override
    {
        QPushButton::hideEvent(event);
        m_hoverAnim->stop();
        m_pressAnim->stop();
        m_hoverProgress = 0.0;
        m_pressProgress = 0.0;
        update();
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (isEnabled() && event->button() == Qt::LeftButton) {
            m_pressAnim->stop();
            m_pressAnim->setStartValue(m_pressProgress);
            m_pressAnim->setEndValue(1.0);
            m_pressAnim->start();
        }
        QPushButton::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (isEnabled() && event->button() == Qt::LeftButton) {
            m_pressAnim->stop();
            m_pressAnim->setStartValue(m_pressProgress);
            m_pressAnim->setEndValue(0.0);
            m_pressAnim->start();
        }
        QPushButton::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        if (m_entranceAlpha <= 0.005) {
            return;
        }

        const bool isRed = (m_variant == StyleVariant::GlassRed);
        const QColor &bgIdle       = isRed ? Theme::Colors::MenuRedGlassBgIdle   : Theme::Colors::MenuGlassBgIdle;
        const QColor &bgHover      = isRed ? Theme::Colors::MenuRedGlassBgHover  : Theme::Colors::MenuGlassBgHover;
        const QColor &sweepStart   = isRed ? Theme::Colors::MenuRedSweepStart    : Theme::Colors::MenuGlassSweepStart;
        const QColor &sweepEnd     = isRed ? Theme::Colors::MenuRedSweepEnd      : Theme::Colors::MenuGlassSweepEnd;
        const QColor &borderIdle   = isRed ? Theme::Colors::MenuRedBorderIdle    : Theme::Colors::MenuGlassBorderIdle;
        const QColor &borderHover  = isRed ? Theme::Colors::MenuRedBorderHover   : Theme::Colors::MenuGlassBorderHover;
        const QColor &glowColor    = isRed ? Theme::Colors::MenuRedGlow          : Theme::Colors::MenuGlassGlow;
        const QColor &textIdle     = isRed ? Theme::Colors::MenuRedTextIdle      : Theme::Colors::MenuGlassTextIdle;
        const QColor &textHover    = Theme::Colors::MenuGlassTextHover;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setOpacity(m_entranceAlpha * (isEnabled() ? 1.0 : 0.72));
        if (!qFuzzyIsNull(m_entranceOffsetY)) {
            painter.translate(0.0, m_entranceOffsetY);
        }

        const qreal h = isEnabled() ? qBound(0.0, m_hoverProgress, 1.0) : 0.0;
        const qreal p = isEnabled() ? qBound(0.0, m_pressProgress, 1.0) : 0.0;
        const QRectF r = QRectF(rect()).adjusted(2.5, 2.5, -2.5, -2.5);
        const qreal radius = m_compact ? 8.0 : 9.0;

        // Мягкое внешнее свечение при наведении
        if (h > 0.01) {
            QColor glowOuter = glowColor;
            glowOuter.setAlpha(static_cast<int>(38.0 * h));
            painter.setPen(QPen(glowOuter, 3.0));
            painter.setBrush(Qt::NoBrush);
            painter.drawRoundedRect(r.adjusted(-1.5, -1.5, 1.5, 1.5), radius + 1.5, radius + 1.5);

            QColor glowInner = glowColor;
            glowInner.setAlpha(static_cast<int>(70.0 * h));
            painter.setPen(QPen(glowInner, 1.5));
            painter.drawRoundedRect(r.adjusted(-0.5, -0.5, 0.5, 0.5), radius + 0.5, radius + 0.5);
        }

        QPainterPath clipPath;
        clipPath.addRoundedRect(r, radius, radius);
        painter.save();
        painter.setClipPath(clipPath);

        // 1. Полупрозрачная стеклянная основа (плавно светлеет при наведении)
        QColor glassBg = lerpColor(bgIdle, bgHover, h);
        painter.fillRect(r, glassBg);

        // 2. Плавное световое заполнение слева направо при наведении
        if (h > 0.005) {
            const qreal sweepEndX = r.left() + r.width() * (0.18 + 1.08 * h);
            QLinearGradient sweepGrad(r.left(), 0.0, sweepEndX, 0.0);

            QColor cStart = sweepStart;
            cStart.setAlpha(static_cast<int>(cStart.alpha() * h));

            QColor cMid = sweepEnd;
            cMid.setAlpha(static_cast<int>(cMid.alpha() * h));

            QColor cEdge = cMid;
            cEdge.setAlpha(0);

            sweepGrad.setColorAt(0.0, cStart);
            sweepGrad.setColorAt(0.65, cMid);
            sweepGrad.setColorAt(1.0, cEdge);
            painter.fillRect(r, sweepGrad);
        }

        // 3. Деликатный верхний блик стекла + отклик на клик
        QLinearGradient sheenGrad(0.0, r.top(), 0.0, r.bottom());
        sheenGrad.setColorAt(0.0, QColor(255, 255, 255, static_cast<int>(18 + 30 * h)));
        sheenGrad.setColorAt(0.45, QColor(255, 255, 255, static_cast<int>(4 + 10 * h)));
        sheenGrad.setColorAt(1.0, QColor(255, 255, 255, 0));
        painter.fillRect(r, sheenGrad);

        if (p > 0.01) {
            painter.fillRect(r, QColor(255, 255, 255, static_cast<int>(36.0 * p)));
        }

        painter.restore();

        // 4. Тонкая светящаяся рамка
        QColor borderColor = lerpColor(borderIdle, borderHover, h);
        painter.setPen(QPen(borderColor, 1.45 + 0.35 * h));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(r, radius, radius);

        // 5. Иконка слева и текст по центру
        QColor contentColor = lerpColor(textIdle, textHover, h);
        if (m_iconType != IconType::None) {
            const QPointF iconCenter(r.left() + 30.0, r.center().y());
            drawMenuIcon(&painter, iconCenter, contentColor);
        }

        QFont btnFont(QStringLiteral("Segoe UI"));
        btnFont.setPixelSize(m_compact ? 15 : 20);
        btnFont.setWeight(m_compact ? QFont::DemiBold : QFont::Medium);
        painter.setFont(btnFont);
        painter.setPen(contentColor);
        painter.drawText(r, Qt::AlignCenter, text());
    }

private:
    void drawMenuIcon(QPainter *painter, const QPointF &c, const QColor &color) const
    {
        painter->save();
        switch (m_iconType) {
        case IconType::Play: {
            QPainterPath tri;
            tri.moveTo(c.x() - 5.5, c.y() - 7.5);
            tri.lineTo(c.x() + 7.5, c.y());
            tri.lineTo(c.x() - 5.5, c.y() + 7.5);
            tri.closeSubpath();
            painter->setPen(QPen(color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->setBrush(color);
            painter->drawPath(tri);
            break;
        }
        case IconType::Editor: {
            // Маленькая музыкальная нота в левом верхнем углу
            painter->setPen(Qt::NoPen);
            painter->setBrush(color);
            painter->drawEllipse(QPointF(c.x() - 7.2, c.y() - 2.6), 2.3, 1.8);
            painter->setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawLine(QPointF(c.x() - 5.3, c.y() - 2.6), QPointF(c.x() - 5.3, c.y() - 8.2));
            painter->drawLine(QPointF(c.x() - 5.3, c.y() - 8.2), QPointF(c.x() - 2.2, c.y() - 6.6));

            // Диагональный карандаш под 45 градусов
            painter->save();
            painter->translate(c.x() + 1.5, c.y() + 1.2);
            painter->rotate(-45.0);
            painter->setPen(Qt::NoPen);
            painter->setBrush(color);

            QPainterPath tip;
            tip.moveTo(-9.5, 0.0);
            tip.lineTo(-5.5, -2.5);
            tip.lineTo(-5.5, 2.5);
            tip.closeSubpath();
            painter->drawPath(tip);

            painter->drawRect(QRectF(-5.5, -2.5, 10.5, 5.0));
            painter->drawRoundedRect(QRectF(6.3, -2.5, 3.0, 5.0), 1.0, 1.0);
            painter->restore();
            break;
        }
        case IconType::Settings: {
            QPainterPath gearPath;
            gearPath.setFillRule(Qt::OddEvenFill);
            const int teeth = 8;
            const qreal rOuter = 9.3;
            const qreal rInner = 6.7;
            const qreal step = (2.0 * M_PI) / teeth;

            for (int i = 0; i < teeth; ++i) {
                qreal baseAngle = i * step;
                qreal a1 = baseAngle - step * 0.28;
                qreal a2 = baseAngle - step * 0.16;
                qreal a3 = baseAngle + step * 0.16;
                qreal a4 = baseAngle + step * 0.28;

                QPointF p1(c.x() + rInner * std::cos(a1), c.y() + rInner * std::sin(a1));
                QPointF p2(c.x() + rOuter * std::cos(a2), c.y() + rOuter * std::sin(a2));
                QPointF p3(c.x() + rOuter * std::cos(a3), c.y() + rOuter * std::sin(a3));
                QPointF p4(c.x() + rInner * std::cos(a4), c.y() + rInner * std::sin(a4));

                if (i == 0) {
                    gearPath.moveTo(p1);
                } else {
                    gearPath.lineTo(p1);
                }
                gearPath.lineTo(p2);
                gearPath.lineTo(p3);
                gearPath.lineTo(p4);
            }
            gearPath.closeSubpath();
            gearPath.addEllipse(c, 3.2, 3.2);

            painter->setPen(Qt::NoPen);
            painter->setBrush(color);
            painter->drawPath(gearPath);
            break;
        }
        case IconType::Exit: {
            // Дверная коробка и створка слева
            painter->setPen(QPen(color, 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->setBrush(Qt::NoBrush);
            QPainterPath frame;
            frame.moveTo(c.x() - 2.0, c.y() - 7.5);
            frame.lineTo(c.x() + 5.0, c.y() - 7.5);
            frame.lineTo(c.x() + 5.0, c.y() - 3.5);
            frame.moveTo(c.x() - 2.0, c.y() + 7.5);
            frame.lineTo(c.x() + 5.0, c.y() + 7.5);
            frame.lineTo(c.x() + 5.0, c.y() + 3.5);
            painter->drawPath(frame);

            // Полотно двери с легкой перспективой
            QPainterPath door;
            door.moveTo(c.x() - 8.5, c.y() - 7.5);
            door.lineTo(c.x() - 1.5, c.y() - 9.2);
            door.lineTo(c.x() - 1.5, c.y() + 9.2);
            door.lineTo(c.x() - 8.5, c.y() + 7.5);
            door.closeSubpath();
            painter->setPen(Qt::NoPen);
            painter->setBrush(color);
            painter->drawPath(door);

            // Стрелка выхода вправо
            painter->setPen(QPen(color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawLine(QPointF(c.x() + 1.0, c.y()), QPointF(c.x() + 9.2, c.y()));
            painter->drawLine(QPointF(c.x() + 6.0, c.y() - 3.2), QPointF(c.x() + 9.4, c.y()));
            painter->drawLine(QPointF(c.x() + 6.0, c.y() + 3.2), QPointF(c.x() + 9.4, c.y()));
            break;
        }
        case IconType::None:
            break;
        }
        painter->restore();
    }

    IconType m_iconType;
    StyleVariant m_variant;
    bool m_compact = false;
    QVariantAnimation *m_hoverAnim;
    QVariantAnimation *m_pressAnim;
    qreal m_hoverProgress = 0.0;
    qreal m_pressProgress = 0.0;
    qreal m_entranceAlpha = 1.0;
    qreal m_entranceOffsetY = 0.0;
};

// ============================================================================
// MainMenuWidget Implementation
// ============================================================================

MainMenuWidget::MainMenuWidget(QWidget *parent)
    : QWidget(parent)
    , m_playerLabel(nullptr)
    , m_logoWidget(nullptr)
    , m_subtitleWidget(nullptr)
    , m_exitBtn(nullptr)
    , m_exitDrawer(nullptr)
    , m_confirmExitBtn(nullptr)
    , m_cancelExitBtn(nullptr)
    , m_veilOverlay(nullptr)
    , m_entranceAnim(new QVariantAnimation(this))
    , m_exitDrawerAnim(new QVariantAnimation(this))
    , m_exitFadeAnim(new QVariantAnimation(this))
{
    if (QFile::exists(QStringLiteral(":/assets/images/background.jpg"))) {
        m_backgroundPixmap.load(QStringLiteral(":/assets/images/background.jpg"));
    }
    if (QFile::exists(QStringLiteral(":/assets/images/logo.png"))) {
        m_logoPixmap.load(QStringLiteral(":/assets/images/logo.png"));
    }

    connect(m_entranceAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        applyEntranceProgress(v.toReal(), m_playingInitialIntro);
    });
    connect(m_entranceAnim, &QVariantAnimation::finished, this, [this]() {
        if (m_veilOverlay && !m_isExiting) {
            m_veilOverlay->setFlashAlpha(0.0);
            m_veilOverlay->setIntroFlyby(0.0, 0.0, 0.0, QPixmap());
            m_veilOverlay->setInputBlocked(false);
        }
        if (m_playingInitialIntro) {
            m_playingInitialIntro = false;
            if (!m_menuMusicStartedInIntro) {
                m_menuMusicStartedInIntro = true;
                AudioManager::instance().playMenuMusic();
            }
            emit introAnimationFinished();
        }
    });

    connect(m_exitDrawerAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        applyExitDrawerProgress(v.toReal());
    });

    m_exitFadeAnim->setDuration(540);
    m_exitFadeAnim->setEasingCurve(QEasingCurve::InOutCubic);
    m_exitFadeAnim->setStartValue(0.0);
    m_exitFadeAnim->setEndValue(1.0);
    connect(m_exitFadeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        const qreal p = v.toReal();
        if (m_veilOverlay) {
            m_veilOverlay->setExitFadeAlpha(p);
        }
        if (m_logoWidget) {
            m_logoWidget->setAnimationState(1.0 - 0.35 * p, 1.0 - 0.03 * p, 0.0, -1.0, 0.0);
        }
        if (m_subtitleWidget) {
            m_subtitleWidget->setAnimationState(1.0 - 0.45 * p, 0.0);
        }
    });
    connect(m_exitFadeAnim, &QVariantAnimation::finished, this, [this]() {
        emit exitRequested();
    });

    setupUi();

    m_veilOverlay = new MenuScreenVeilOverlay(this);
    m_veilOverlay->setGeometry(rect());

    connect(&SettingsManager::instance(), &SettingsManager::nicknameChanged,
            this, &MainMenuWidget::refreshProfileInfo);
}

void MainMenuWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_veilOverlay) {
        m_veilOverlay->setGeometry(rect());
    }
    if (!m_hasPlayedIntro) {
        m_hasPlayedIntro = true;
        playIntroAnimation();
    } else if (!m_isExiting) {
        closeExitPromptImmediate();
        playReturnAnimation();
    }
}

void MainMenuWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_scaledBackground = QPixmap();
    if (m_veilOverlay) {
        m_veilOverlay->setGeometry(rect());
    }
}

bool MainMenuWidget::isIntroFlybyRunning() const
{
    return m_playingInitialIntro
        && m_entranceAnim
        && m_entranceAnim->state() == QAbstractAnimation::Running
        && m_entranceProgress < 0.45;
}

void MainMenuWidget::playIntroAnimation()
{
    m_playingInitialIntro = true;
    m_menuMusicStartedInIntro = false;
    m_entranceProgress = 0.0;
    setFocus(Qt::OtherFocusReason);
    if (m_veilOverlay) {
        m_veilOverlay->setInputBlocked(true);
    }
    AudioManager::instance().playIntroJingle();
    m_entranceAnim->stop();
    applyEntranceProgress(0.0, true);
    m_entranceAnim->setDuration(2000);
    m_entranceAnim->setEasingCurve(QEasingCurve::Linear);
    m_entranceAnim->setStartValue(0.0);
    m_entranceAnim->setEndValue(1.0);
    m_entranceAnim->start();
}

void MainMenuWidget::skipIntroAnimation()
{
    if (!isIntroFlybyRunning()) {
        return;
    }

    constexpr qreal FLYBY_END = 0.45;
    m_entranceAnim->stop();
    AudioManager::instance().stopIntroJingle();

    if (!m_menuMusicStartedInIntro) {
        m_menuMusicStartedInIntro = true;
        AudioManager::instance().playMenuMusic();
    }

    if (m_veilOverlay) {
        m_veilOverlay->setIntroFlyby(0.0, 1.0, 0.0, QPixmap());
        m_veilOverlay->setInputBlocked(false);
    }

    applyEntranceProgress(FLYBY_END, true);
    m_entranceAnim->setDuration(1100);
    m_entranceAnim->setEasingCurve(QEasingCurve::Linear);
    m_entranceAnim->setStartValue(FLYBY_END);
    m_entranceAnim->setEndValue(1.0);
    m_entranceAnim->start();
}

void MainMenuWidget::playReturnAnimation()
{
    m_playingInitialIntro = false;
    m_entranceAnim->stop();
    if (m_veilOverlay) {
        m_veilOverlay->setFlashAlpha(0.0);
        m_veilOverlay->setIntroFlyby(0.0, 0.0, 0.0, QPixmap());
        m_veilOverlay->setInputBlocked(false);
    }
    applyEntranceProgress(0.0, false);
    m_entranceAnim->setDuration(150);
    m_entranceAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_entranceAnim->setStartValue(0.0);
    m_entranceAnim->setEndValue(1.0);
    m_entranceAnim->start();
}

void MainMenuWidget::applyEntranceProgress(qreal progress, bool isInitialIntro)
{
    const qreal t = qBound(0.0, progress, 1.0);
    m_entranceProgress = t;

    if (isInitialIntro) {
        constexpr qreal FLYBY_END = 0.45;

        if (m_veilOverlay) {
            if (t < FLYBY_END) {
                const qreal flybyU = qBound(0.0, t / FLYBY_END, 1.0);
                const qreal flybyAlpha = (flybyU < 0.12) ? (flybyU / 0.12) : 1.0;
                m_veilOverlay->setInputBlocked(true);
                m_veilOverlay->setIntroFlyby(1.0, flybyU, flybyAlpha, m_logoPixmap);
            } else {
                m_veilOverlay->setInputBlocked(false);
                m_veilOverlay->setIntroFlyby(0.0, 1.0, 0.0, QPixmap());
            }
        }

        if (!m_menuMusicStartedInIntro && t >= FLYBY_END) {
            m_menuMusicStartedInIntro = true;
            AudioManager::instance().playMenuMusic();
        }

        if (t < FLYBY_END) {
            if (m_veilOverlay) {
                m_veilOverlay->setFlashAlpha(0.0);
            }
            if (m_logoWidget) {
                m_logoWidget->setAnimationState(0.0, 0.78, 16.0, -1.0, 0.0);
            }
            if (m_subtitleWidget) {
                m_subtitleWidget->setAnimationState(0.0, 10.0);
            }
            for (MainMenuButton *btn : m_menuButtons) {
                if (btn) {
                    btn->setEntranceState(0.0, 16.0);
                }
            }
            return;
        }

        const qreal t2 = qBound(0.0, (t - FLYBY_END) / (1.0 - FLYBY_END), 1.0);

        // 0. Мягкая световая вспышка (не сплошной и не слепящий белый)
        if (m_veilOverlay) {
            const qreal flashSpan = 0.42;
            if (t2 < flashSpan) {
                const qreal f = 1.0 - (t2 / flashSpan);
                m_veilOverlay->setFlashAlpha(f * f);
            } else {
                m_veilOverlay->setFlashAlpha(0.0);
            }
        }

        // 1. Акцент на логотип: спокойное масштабирование, ореол и выразительный блик по буквам
        const qreal logoT = qBound(0.0, t2 / 0.56, 1.0);
        const QEasingCurve scaleCurve(QEasingCurve::OutBack);
        const QEasingCurve fadeCurve(QEasingCurve::OutCubic);
        const qreal logoScale = 0.78 + 0.22 * scaleCurve.valueForProgress(logoT);
        const qreal logoAlpha = fadeCurve.valueForProgress(qBound(0.0, t2 / 0.34, 1.0));
        const qreal logoY = 16.0 * (1.0 - fadeCurve.valueForProgress(logoT));
        const qreal shimmerT = (t2 >= 0.28 && t2 <= 0.96) ? ((t2 - 0.28) / 0.68) : -1.0;

        qreal glowAlpha = 0.0;
        if (t2 >= 0.04 && t2 <= 0.88) {
            const qreal gPhase = (t2 - 0.04) / 0.84;
            glowAlpha = std::sin(gPhase * M_PI);
        }

        if (m_logoWidget) {
            m_logoWidget->setAnimationState(logoAlpha, logoScale, logoY, shimmerT, glowAlpha);
        }

        if (m_subtitleWidget) {
            const qreal subT = fadeCurve.valueForProgress(qBound(0.0, (t2 - 0.26) / 0.42, 1.0));
            m_subtitleWidget->setAnimationState(subT, 10.0 * (1.0 - subT));
        }

        // 2. Кнопки: плавное каскадное появление после акцента на логотип
        for (int i = 0; i < m_menuButtons.size(); ++i) {
            const qreal startT = 0.36 + i * 0.08;
            const qreal btnT = fadeCurve.valueForProgress(qBound(0.0, (t2 - startT) / 0.36, 1.0));
            if (m_menuButtons[i]) {
                m_menuButtons[i]->setEntranceState(btnT, 16.0 * (1.0 - btnT));
            }
        }
    } else {
        // Быстрое возвращение в главное меню (~150 мс)
        const qreal logoScale = 0.96 + 0.04 * t;
        const qreal logoAlpha = 0.40 + 0.60 * t;
        const qreal logoY = 6.0 * (1.0 - t);

        if (m_logoWidget) {
            m_logoWidget->setAnimationState(logoAlpha, logoScale, logoY, -1.0, 0.0);
        }
        if (m_subtitleWidget) {
            m_subtitleWidget->setAnimationState(0.40 + 0.60 * t, 5.0 * (1.0 - t));
        }
        for (MainMenuButton *btn : m_menuButtons) {
            if (btn) {
                btn->setEntranceState(0.35 + 0.65 * t, 8.0 * (1.0 - t));
            }
        }
    }
}

void MainMenuWidget::toggleExitPrompt()
{
    if (m_isExiting) {
        return;
    }
    if (m_exitPromptOpen) {
        cancelExitPrompt();
    } else {
        openExitPrompt();
    }
}

void MainMenuWidget::openExitPrompt()
{
    if (m_isExiting || m_exitPromptOpen) {
        return;
    }
    m_exitPromptOpen = true;
    if (m_exitBtn) {
        m_exitBtn->setText(QStringLiteral("Уверены?"));
    }
    const qreal currentP = m_exitDrawerProgress;
    m_exitDrawerAnim->stop();
    m_exitDrawerAnim->setDuration(210);
    m_exitDrawerAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_exitDrawerAnim->setStartValue(currentP);
    m_exitDrawerAnim->setEndValue(1.0);
    m_exitDrawerAnim->start();
}

void MainMenuWidget::cancelExitPrompt()
{
    if (m_isExiting || !m_exitPromptOpen) {
        return;
    }
    m_exitPromptOpen = false;
    if (m_exitBtn) {
        m_exitBtn->setText(QStringLiteral("Выйти"));
    }
    const qreal currentP = m_exitDrawerProgress;
    m_exitDrawerAnim->stop();
    m_exitDrawerAnim->setDuration(160);
    m_exitDrawerAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_exitDrawerAnim->setStartValue(currentP);
    m_exitDrawerAnim->setEndValue(0.0);
    m_exitDrawerAnim->start();
}

void MainMenuWidget::closeExitPromptImmediate()
{
    m_exitDrawerAnim->stop();
    m_exitPromptOpen = false;
    if (m_exitBtn) {
        m_exitBtn->setText(QStringLiteral("Выйти"));
    }
    applyExitDrawerProgress(0.0);
}

void MainMenuWidget::applyExitDrawerProgress(qreal progress)
{
    const qreal p = qBound(0.0, progress, 1.0);
    m_exitDrawerProgress = p;
    const bool visibleNow = (p > 0.005);

    if (m_exitDrawer) {
        m_exitDrawer->setAttribute(Qt::WA_TransparentForMouseEvents, !m_exitPromptOpen || !visibleNow || m_isExiting);
    }

    const qreal slideY = -18.0 * (1.0 - p);
    for (MainMenuButton *btn : { m_confirmExitBtn, m_cancelExitBtn }) {
        if (!btn) {
            continue;
        }
        btn->setVisible(visibleNow);
        if (visibleNow) {
            btn->setEntranceState(p, slideY);
        }
    }
}

void MainMenuWidget::beginExitSequence()
{
    if (m_isExiting) {
        return;
    }
    m_isExiting = true;

    for (MainMenuButton *btn : m_menuButtons) {
        if (btn) {
            btn->clearInteractionState();
            btn->setEnabled(false);
        }
    }
    for (MainMenuButton *btn : { m_confirmExitBtn, m_cancelExitBtn }) {
        if (btn) {
            btn->clearInteractionState();
            btn->setEnabled(false);
        }
    }

    emit exitSequenceStarted();
    AudioManager::instance().stopMusic();

    m_exitFadeAnim->stop();
    m_exitFadeAnim->start();
}

void MainMenuWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);

    if (!m_backgroundPixmap.isNull()) {
        const qreal dpr = devicePixelRatioF();
        if (m_scaledBackground.isNull() || m_scaledBgSize != size() || !qFuzzyCompare(m_scaledBgDpr, dpr)) {
            const QSize targetPx(qRound(width() * dpr), qRound(height() * dpr));
            QPixmap scaled = m_backgroundPixmap.scaled(targetPx, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            scaled.setDevicePixelRatio(dpr);

            QPixmap baked(targetPx);
            baked.setDevicePixelRatio(dpr);
            baked.fill(Qt::black);

            QPainter bp(&baked);
            const qreal sx = (scaled.width() / dpr - width()) * 0.5;
            const qreal sy = (scaled.height() / dpr - height()) * 0.5;
            bp.drawPixmap(QPointF(-sx, -sy), scaled);
            bp.fillRect(QRectF(0.0, 0.0, width(), height()), Theme::Colors::MenuBackdropOverlay);
            bp.end();

            m_scaledBackground = baked;
            m_scaledBgSize = size();
            m_scaledBgDpr = dpr;
        }
        painter.drawPixmap(0, 0, m_scaledBackground);
    } else {
        painter.setRenderHint(QPainter::Antialiasing);
        Theme::paintWindowBackground(&painter, rect());
    }
}

void MainMenuWidget::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 32, 40, 26);

    mainLayout->addStretch(1);

    // Верхний блок: прозрачный PNG логотип программы и подпись
    auto *headerLayout = new QVBoxLayout();
    headerLayout->setAlignment(Qt::AlignCenter);
    headerLayout->setSpacing(6);

    m_logoWidget = new MainMenuLogoWidget(m_logoPixmap, this);
    headerLayout->addWidget(m_logoWidget, 0, Qt::AlignCenter);

    m_subtitleWidget = new AnimatedSubtitleWidget(QStringLiteral("RHYTHM GAME & BEATMAP STUDIO"), this);
    headerLayout->addWidget(m_subtitleWidget, 0, Qt::AlignCenter);

    mainLayout->addLayout(headerLayout);
    mainLayout->addSpacing(34);

    // Центральный блок кнопок навигации
    auto *buttonCenterContainer = new QVBoxLayout();
    buttonCenterContainer->setAlignment(Qt::AlignCenter);
    buttonCenterContainer->setSpacing(14);

    auto *btnPlay = new MainMenuButton(QStringLiteral("Играть"), MainMenuButton::IconType::Play, this);
    auto *btnEditor = new MainMenuButton(QStringLiteral("Редактор"), MainMenuButton::IconType::Editor, this);
    auto *btnSettings = new MainMenuButton(QStringLiteral("Настройки"), MainMenuButton::IconType::Settings, this);
    m_exitBtn = new MainMenuButton(QStringLiteral("Выйти"), MainMenuButton::IconType::Exit, this);

    m_menuButtons = { btnPlay, btnEditor, btnSettings, m_exitBtn };

    connect(btnPlay, &QPushButton::clicked, this, [this]() {
        if (m_isExiting) return;
        AudioManager::instance().playClickSound();
        closeExitPromptImmediate();
        emit playRequested();
    });
    connect(btnEditor, &QPushButton::clicked, this, [this]() {
        if (m_isExiting) return;
        AudioManager::instance().playClickSound();
        closeExitPromptImmediate();
        emit editorRequested();
    });
    connect(btnSettings, &QPushButton::clicked, this, [this]() {
        if (m_isExiting) return;
        AudioManager::instance().playClickSound();
        closeExitPromptImmediate();
        emit settingsRequested();
    });
    connect(m_exitBtn, &QPushButton::clicked, this, [this]() {
        if (m_isExiting) return;
        AudioManager::instance().playClickSound();
        toggleExitPrompt();
    });

    for (MainMenuButton *btn : m_menuButtons) {
        buttonCenterContainer->addWidget(btn, 0, Qt::AlignCenter);
    }

    // Фиксированный слот прямо под кнопкой "Выйти" для выезжающих кнопок подтверждения
    m_exitDrawer = new QWidget(this);
    m_exitDrawer->setFixedSize(360, 48);
    m_exitDrawer->setAttribute(Qt::WA_TranslucentBackground, true);

    auto *drawerLayout = new QHBoxLayout(m_exitDrawer);
    drawerLayout->setContentsMargins(0, 2, 0, 0);
    drawerLayout->setSpacing(12);

    m_confirmExitBtn = new MainMenuButton(
        QStringLiteral("Да, я уверен"),
        MainMenuButton::IconType::None,
        m_exitDrawer,
        true,
        MainMenuButton::StyleVariant::GlassRed
    );
    m_cancelExitBtn = new MainMenuButton(
        QStringLiteral("Отмена"),
        MainMenuButton::IconType::None,
        m_exitDrawer,
        true,
        MainMenuButton::StyleVariant::GlassPurple
    );

    connect(m_confirmExitBtn, &QPushButton::clicked, this, [this]() {
        if (m_isExiting || !m_exitPromptOpen) return;
        AudioManager::instance().playClickSound();
        beginExitSequence();
    });
    connect(m_cancelExitBtn, &QPushButton::clicked, this, [this]() {
        if (m_isExiting || !m_exitPromptOpen) return;
        AudioManager::instance().playClickSound();
        cancelExitPrompt();
    });

    drawerLayout->addWidget(m_cancelExitBtn);
    drawerLayout->addWidget(m_confirmExitBtn);

    buttonCenterContainer->addWidget(m_exitDrawer, 0, Qt::AlignCenter);
    applyExitDrawerProgress(0.0);

    mainLayout->addLayout(buttonCenterContainer);
    mainLayout->addStretch(2);

    // Нижняя строка (профиль игрока и версия сборки)
    auto *footerLayout = new QHBoxLayout();

    m_playerLabel = new QLabel(this);
    m_playerLabel->setStyleSheet(Theme::menuFooterPlayerStyle());
    refreshProfileInfo();

    auto *versionLabel = new QLabel(QStringLiteral("BeatKey v%1").arg(QApplication::applicationVersion()), this);
    versionLabel->setStyleSheet(Theme::menuFooterVersionStyle());

    footerLayout->addWidget(m_playerLabel);
    footerLayout->addStretch(1);
    footerLayout->addWidget(versionLabel);

    mainLayout->addLayout(footerLayout);
}

void MainMenuWidget::refreshProfileInfo()
{
    if (m_playerLabel) {
        QString nick = SettingsManager::sanitizeNickname(SettingsManager::instance().nickname()).toHtmlEscaped();
        m_playerLabel->setText(QStringLiteral("Игрок: <b style='color:#a259ff;'>%1</b>").arg(nick));
    }
}
