#ifndef RESULTSWIDGET_H
#define RESULTSWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QPixmap>

#include "gameresult.h"

class QVariantAnimation;
class QGraphicsOpacityEffect;
class QVBoxLayout;
class RankBadgeWidget;
class ResultsVeilOverlay;
class ResultsGlassCard;

/**
 * @brief ResultsWidget отображает экран итоговых результатов и достижений после завершения карты.
 * Соответствует спецификации пунктов 4.7.10 и 4.7.11 ТЗ BeatKey.
 */
class ResultsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ResultsWidget(QWidget *parent = nullptr);
    ~ResultsWidget() override = default;

    /**
     * @brief Отобразить результаты сыгранного раунда.
     */
    void displayResult(const GameResult &result);

signals:
    void retryRequested(const Beatmap &beatmap);
    void exitRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    void setupUi();
    void playEntranceAnimation();
    void applyAnimationProgress(qreal progress);
    QWidget* createStatCard(const QString &title, const QColor &accentColor, QLabel *&outValLabel);

    GameResult m_result;

    QWidget *m_contentContainer;
    QLabel *m_coverThumbLabel;
    QLabel *m_titleLabel;
    QLabel *m_subtitleLabel;
    RankBadgeWidget *m_rankBadge;
    QLabel *m_scoreValueLabel;
    QLabel *m_accuracyValueLabel;
    QLabel *m_maxComboValueLabel;

    QLabel *m_count300Label;
    QLabel *m_count200Label;
    QLabel *m_count100Label;
    QLabel *m_countMissLabel;

    QPushButton *m_retryBtn;
    QPushButton *m_exitBtn;

    ResultsGlassCard *m_cardContainer;
    ResultsVeilOverlay *m_veilOverlay;
    QGraphicsOpacityEffect *m_contentOpacityEffect;
    QVBoxLayout *m_outerLayout;
    QVariantAnimation *m_entranceAnim;
    bool m_pendingAnimation = false;
    qreal m_bgBrightenProgress = 1.0;
    qreal m_rankGlowAlpha = 0.0;
    QColor m_rankAccentColor;
    QPixmap m_cachedBg;
    QSize m_cachedBgSize;
    qreal m_cachedBgDpr = 0.0;
};

#endif // RESULTSWIDGET_H
