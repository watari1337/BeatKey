#ifndef THEME_H
#define THEME_H

#include <QString>
#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QPainter>
#include <QRect>
#include <QSlider>
#include <QMouseEvent>
#include <QTimer>


class QApplication;

/**
 * @brief Theme centralizes all styling constants, colors, and QSS rules for BeatKey.
 *
 * Provides a single source of truth for the application's visual identity,
 * preventing style fragmentation across screens and ensuring seamless future maintenance.
 */
namespace Theme {

    // ========================================================================
    // Color Palette
    // ========================================================================

namespace Colors {
    inline const QColor BackgroundDark{18, 12, 34};       // #120c22
    inline const QColor BackgroundDeep{28, 16, 52};       // #1c1034
    inline const QColor BackgroundCard{30, 22, 50, 180};  // rgba(30, 22, 50, 180)
    inline const QColor BackgroundInput{28, 20, 48};      // #1c1430
    inline const QColor BackgroundButtonDark{42, 31, 66}; // #2a1f42

    inline const QColor AccentPurple{162, 89, 255};       // #a259ff
    inline const QColor AccentPurpleDark{125, 68, 207};   // #7d44cf
    inline const QColor AccentPurpleDeep{92, 43, 184};    // #5c2bb8
    inline const QColor AccentPurpleLight{187, 154, 247}; // #bb9af7

    inline const QColor TextPrimary{255, 255, 255};       // #ffffff
    inline const QColor TextSecondary{221, 221, 221};     // #dddddd
    inline const QColor TextMuted{160, 156, 176};         // #a09cb0
    inline const QColor TextSubtle{112, 106, 132};        // #706a84

    inline const QColor BorderPrimary{125, 68, 207};      // #7d44cf
    inline const QColor BorderSubtle{90, 56, 143};        // #5a388f
    inline const QColor BorderFocused{162, 89, 255};      // #a259ff

    inline const QColor Danger{217, 83, 111};             // #d9536f (soft rose)
    inline const QColor DangerDark{170, 50, 75};          // #b82b4a
    inline const QColor Success{46, 204, 113};            // #2ecc71
    inline const QColor SuccessDark{27, 138, 90};         // #1b8a5a
    inline const QColor Warning{255, 170, 0};             // #ffaa00
    inline const QColor NoteCyan{0, 229, 255};            // #00e5ff
    inline const QColor NoteCyanDark{0, 140, 255};        // #008cff
    inline const QColor HitLineColor{187, 154, 247, 180}; // rgba(187, 154, 247, 180)
    inline const QColor TrackProgressBarBg{42, 31, 66, 180}; // rgba(42, 31, 66, 180)
    inline const QColor TrackLineWhite{255, 255, 255, 200}; // Белая горизонтальная полоска от края до края
    inline const QColor HitTargetBorder{255, 255, 255, 230}; // Обводка полого прямоугольника зоны нажатия
    inline const QColor PauseOverlayDim{10, 6, 20, 160}; // Затемнение экрана паузы
    inline const QColor CountdownOverlayDim{16, 10, 28, 80}; // Полупрозрачное затемнение при отсчете
    inline const QColor CountdownBadgeBg{26, 16, 48, 120}; // Полупрозрачный фон бейджа отсчета
    inline const QColor CountdownBadgeBorder{187, 154, 247, 180}; // Неоновый контур бейджа
    inline const QColor RankGold{241, 196, 15};    // #f1c40f
    inline const QColor RankSilver{189, 195, 199}; // #bdc3c7
    inline const QColor RankBronze{230, 126, 34};  // #e67e22
    inline const QColor LeaderboardRowHighlight{125, 68, 207, 45};

    // Main menu & Calibration palette
    inline const QColor MenuBackdropOverlay{14, 10, 24, 180};
    inline const QColor MenuGlassBgIdle{36, 20, 66, 95};
    inline const QColor MenuGlassBgHover{96, 48, 175, 185};
    inline const QColor MenuGlassSweepStart{162, 89, 255, 165};
    inline const QColor MenuGlassSweepEnd{212, 130, 255, 125};
    inline const QColor MenuGlassBorderIdle{195, 165, 248, 185};
    inline const QColor MenuGlassBorderHover{242, 224, 255, 245};
    inline const QColor MenuGlassGlow{168, 96, 255};
    inline const QColor MenuGlassTextIdle{236, 224, 255};
    inline const QColor MenuGlassTextHover{255, 255, 255};

    inline const QColor MenuStartupFlashCore{242, 232, 255, 92};
    inline const QColor MenuStartupFlashEdge{210, 185, 255, 36};
    inline const QColor MenuLogoGlow{186, 122, 255, 115};
    inline const QColor MenuLogoGlintCore{255, 246, 255, 150};

    inline const QColor MenuRedGlassBgIdle{115, 24, 52, 145};
    inline const QColor MenuRedGlassBgHover{195, 44, 82, 225};
    inline const QColor MenuRedSweepStart{235, 68, 106, 175};
    inline const QColor MenuRedSweepEnd{255, 115, 142, 130};
    inline const QColor MenuRedBorderIdle{238, 102, 134, 205};
    inline const QColor MenuRedBorderHover{255, 182, 198, 250};
    inline const QColor MenuRedGlow{255, 78, 116};
    inline const QColor MenuRedTextIdle{255, 226, 234};

    inline const QColor MenuExitFadeOverlay{6, 4, 12};

    inline const QColor ResultsBackdropOverlay{14, 9, 26, 212};
    inline const QColor RankSS{255, 223, 40};
    inline const QColor RankS{46, 230, 138};
    inline const QColor RankA{176, 108, 255};
    inline const QColor RankB{45, 200, 255};
    inline const QColor RankC{255, 165, 46};
    inline const QColor RankFail{255, 85, 119};
    inline const QColor RankGlintCore{255, 250, 255, 165};

    inline const QColor BeatBlue{0, 229, 255};          // #00e5ff
    inline const QColor BeatOrange{255, 145, 36};       // #ff9124
    inline const QColor SquareRestBg{34, 22, 59};       // #22163b
    inline const QColor SquareRestBorder{107, 64, 176}; // #6b40b0
    inline const QColor SquareRestDiamond{125, 68, 207};
    inline const QColor DotInactiveBg{64, 45, 96};
}

    /*namespace Colors {
        inline const QColor BackgroundDark{0,0,0};       // #120c22
        inline const QColor BackgroundDeep{20, 0, 70};       // #1c1034
        inline const QColor BackgroundCard{20, 0, 40, 180};  // rgba(30, 22, 50, 180)
        inline const QColor BackgroundInput{0, 0, 10};      // #1c1430
        inline const QColor BackgroundButtonDark{20, 0, 70}; // #2a1f42

        inline const QColor AccentPurple{100, 0, 255};       // #a259ff
        inline const QColor AccentPurpleDark{20, 0, 150};   // #7d44cf
        inline const QColor AccentPurpleDeep{50, 0, 200};    // #5c2bb8
        inline const QColor AccentPurpleLight{200, 154, 255}; // #bb9af7

        inline const QColor TextPrimary{255, 255, 255};       // #ffffff
        inline const QColor TextSecondary{221, 221, 221};     // #dddddd
        inline const QColor TextMuted{160, 100, 200};         // #a09cb0
        inline const QColor TextSubtle{100, 70, 160};        // #706a84

        inline const QColor BorderPrimary{100, 0, 255};      // #7d44cf
        inline const QColor BorderSubtle{50, 0, 200};        // #5a388f
        inline const QColor BorderFocused{255, 255, 255};      // #a259ff

        inline const QColor Danger{255, 0, 50};             // #d9536f (soft rose)
        inline const QColor DangerDark{170, 0, 20};          // #b82b4a
        inline const QColor Success{0, 255, 60};            // #2ecc71
        inline const QColor SuccessDark{0, 150, 30};         // #1b8a5a
        inline const QColor Warning{255, 255, 0};             // #ffaa00
    }

    //
    // namespace Colors {
        inline const QColor BackgroundDark{18, 12, 34};       // #120c22
        inline const QColor BackgroundDeep{28, 16, 52};       // #1c1034
        inline const QColor BackgroundCard{30, 22, 50, 180};  // rgba(30, 22, 50, 180)
        inline const QColor BackgroundInput{28, 20, 48};      // #1c1430
        inline const QColor BackgroundButtonDark{42, 31, 66}; // #2a1f42

        inline const QColor AccentPurple{162, 89, 255};       // #a259ff
        inline const QColor AccentPurpleDark{125, 68, 207};   // #7d44cf
        inline const QColor AccentPurpleDeep{92, 43, 184};    // #5c2bb8
        inline const QColor AccentPurpleLight{187, 154, 247}; // #bb9af7

        inline const QColor TextPrimary{255, 255, 255};       // #ffffff
        inline const QColor TextSecondary{221, 221, 221};     // #dddddd
        inline const QColor TextMuted{160, 156, 176};         // #a09cb0
        inline const QColor TextSubtle{112, 106, 132};        // #706a84

        inline const QColor BorderPrimary{125, 68, 207};      // #7d44cf
        inline const QColor BorderSubtle{90, 56, 143};        // #5a388f
        inline const QColor BorderFocused{162, 89, 255};      // #a259ff

        inline const QColor Danger{217, 83, 111};             // #d9536f (soft rose)
        inline const QColor DangerDark{170, 50, 75};          // #b82b4a
        inline const QColor Success{46, 204, 113};            // #2ecc71
        inline const QColor SuccessDark{27, 138, 90};         // #1b8a5a
        inline const QColor Warning{255, 170, 0};             // #ffaa00
    }*/

    // ========================================================================
    // Application Initialization
    // ========================================================================
    void applyApplicationStyle(QApplication &app);
    QPalette createDarkPalette();

    // ========================================================================
    // Painting Helpers
    // ========================================================================
    void paintWindowBackground(QPainter *painter, const QRect &rect);

    // ========================================================================
    // Component Stylesheets (QSS)
    // ========================================================================
    QString primaryButtonStyle();
    QString secondaryButtonStyle();
    QString successButtonStyle();
    QString dangerButtonStyle();
    QString easterEggDangerButtonStyle(int step);
    QString easterEggCancelButtonStyle(int step);
    QString menuButtonStyle();
    QString menuExitButtonStyle();
    QString dialogCloseButtonStyle();
    QString dialogTitleStyle();
    QString dialogErrorTitleStyle();
    QString dialogMessageStyle();

    QString sectionBoxStyle();
    QString lineEditStyle();
    QString spinBoxStyle();
    QString comboBoxStyle();
    QString sliderStyle();
    QString scrollAreaStyle();
    QString exitDialogContainerStyle();

    QString dialogContainerStyle();
    QString editorCardStyle();
    QString errorLineEditStyle();
    QString errorButtonStyle();
    QString toolButtonStyle();
    QString tabButtonStyle();
    QString cardHeaderStyle();
    QString secondaryLabelStyle();
    QString accentLabelStyle();
    QString failDialogContainerStyle();
    QString failDialogTitleStyle();
    QString failStatBoxStyle();
    QString failStatValueStyle();
    QString failStatTitleStyle();
    QString pauseCenterCardStyle();
    QString pauseGlassCardStyle();
    QString checkBoxStyle();
    QString statusLabelSuccessStyle();
    QString statusLabelErrorStyle();

    QString leaderboardCardStyle();
    QString leaderboardTabActiveStyle();
    QString leaderboardTabInactiveStyle();
    QString leaderboardTableStyle();
    QString leaderboardUserBestCardStyle();
    QString leaderboardHeaderLabelStyle();
    QString leaderboardStatusLabelStyle();
    QString leaderboardEmptyLabelStyle();
    QString leaderboardUserBestLabelStyle();
    QString songSelectListStyle();
    QString songSelectDetailsCardStyle();
    QString calibrationOffsetValueStyle();
    QString calibrationTapButtonStyle();
    QString calibrationTapActiveButtonStyle();
    QString calibrationFeedbackNeutralStyle();
    QString calibrationFeedbackShiftStyle();
    QString calibrationFeedbackSyncStyle();
    QString calibrationSmallButtonStyle();
    QString calibrationDividerStyle();
    QString menuSubtitleStyle();
    QString menuFooterPlayerStyle();
    QString menuFooterVersionStyle();
    QString searchLineEditStyle();
    QString emptySearchLabelStyle();
    QIcon createSearchIcon();

    QString resultsGlassCardStyle();
    QString resultsHeroPanelStyle();
    QString resultsStatTileStyle(const QColor &accentColor);
    QString resultsTitleStyle();
    QString resultsSubtitleStyle();
    QString resultsClearBadgeStyle();
    QString resultsCaptionStyle();
    QString resultsScoreValueStyle();
    QString resultsMetricValueStyle(const QColor &color);
    QString resultsJudgmentValueStyle(const QColor &color);
    QString resultsCoverFrameStyle();
}

/**
 * @brief ClickableSlider is a QSlider that jumps directly to the mouse click position
 * and supports smooth continuous dragging without stepping.
 */
class ClickableSlider : public QSlider
{
public:
    explicit ClickableSlider(Qt::Orientation orientation, QWidget *parent = nullptr);
    explicit ClickableSlider(QWidget *parent = nullptr);

protected:
    void mousePressEvent(QMouseEvent *event) override;
};

/**
 * @brief MarqueeLabel is a widget that displays text and smoothly scrolls horizontally
 * like a ticker/marquee when active and when the text exceeds the widget's visible width.
 */
class MarqueeLabel : public QWidget
{
public:
    explicit MarqueeLabel(QWidget *parent = nullptr);
    explicit MarqueeLabel(const QString &text, QWidget *parent = nullptr);

    void setText(const QString &text);
    QString text() const { return m_text; }

    void setTextColor(const QColor &color);
    void setLabelFont(const QFont &font);

    void setActive(bool active);
    bool isActive() const { return m_active; }

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void onTick();

    QString m_text;
    QColor m_textColor;
    QFont m_font;
    bool m_active = false;
    double m_scrollX = 0.0;
    int m_pauseTicks = 0;
    QTimer *m_timer = nullptr;
};

#endif // THEME_H
