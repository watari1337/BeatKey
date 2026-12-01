#ifndef SONGSELECTWIDGET_H
#define SONGSELECTWIDGET_H

#include <QWidget>
#include <QVector>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QFrame>
#include <functional>

#include "beatmap.h"
#include "scorerecord.h"

class MarqueeLabel;

/**
 * @brief SongSelectWidget provides the song selection carousel and detail card.
 *
 * Implements empty state handling, importing .bkey files into the local
 * 'songs' folder located next to the executable, and track preview cards.
 */
class SongSelectWidget : public QWidget
{
    Q_OBJECT

public:
    explicit SongSelectWidget(QWidget *parent = nullptr);
    ~SongSelectWidget() override = default;

    void refreshSongList(bool deferPreview = false);
    void preloadSongs();
    static QString songsDirectory();
    static QWidget* createSearchColumn(QWidget *parent,
                                       int minWidth,
                                       int maxWidth,
                                       QLineEdit *&outSearchEdit,
                                       QListWidget *&outListWidget,
                                       QLabel *&outEmptyLabel);
    static void applyBeatmapSearchFilter(QListWidget *listWidget,
                                         const QVector<Beatmap> &beatmaps,
                                         const QVector<MarqueeLabel*> &titleLabels,
                                         QLabel *emptyLabel,
                                         QPushButton *actionBtn,
                                         QString &lastVisibleBkey,
                                         const QString &query,
                                         const std::function<void(int)> &onSelectSilently);

signals:
    void backRequested();
    void playMapRequested(const Beatmap &beatmap);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void handleImportFolder();
    void handleSongSelected(int row);
    void selectSongSilently(int row);
    void handleLeaderboardLoaded(const QString &mapHash, const QList<ScoreRecord> &records, bool isGlobal);
    void handleLeaderboardTabChanged(bool globalTab);
    void refreshCurrentLeaderboard(bool forceNetwork = false);

private:
    void refreshSongListInternal(bool preloadOnly, bool deferPreview);
    void scheduleDeferredPreviewAndLeaderboard(const Beatmap &map);
    void selectSongInternal(int row, bool triggerMediaAndLeaderboard);
    void setupUi();
    void applySearchFilter();
    void updateDetailsCard(const Beatmap &map);
    void updateEmptyStateVisibility();
    void playPreview(const Beatmap &map);
    void updateLeaderboardTable(const QList<ScoreRecord> &records);

    QVector<Beatmap> m_loadedBeatmaps;

    // Header controls
    QPushButton *m_backBtn;
    QPushButton *m_importFolderBtn;

    // Content container & Empty State
    QWidget *m_contentContainer;
    QWidget *m_emptyStateWidget;

    // Song List (Left column)
    QLineEdit *m_searchEdit;
    QListWidget *m_songListWidget;
    QLabel *m_noSearchResultsLabel;
    QString m_lastVisibleBkey;

    // Details Card with embedded Leaderboard (Right column)
    QFrame *m_detailsCard;
    QLabel *m_coverArtLabel;
    MarqueeLabel *m_titleLabel;
    QLabel *m_artistLabel;
    QLabel *m_mapperLabel;
    QLabel *m_difficultyLabel;
    QLabel *m_bpmLabel;
    QLabel *m_notesCountLabel;
    QLabel *m_durationLabel;
    QPushButton *m_startPlayBtn;
    QVector<MarqueeLabel*> m_cardTitleLabels;

    // Leaderboard controls (integrated inside details card)
    QPushButton *m_tabGlobalBtn;
    QPushButton *m_tabLocalBtn;
    QPushButton *m_refreshLeaderboardBtn;
    QLabel *m_leaderboardStatusLabel;
    QTableWidget *m_leaderboardTable;
    QLabel *m_emptyLeaderboardLabel;
    QFrame *m_userBestCard;
    QLabel *m_userBestLabel;
    bool m_isGlobalTabActive = true;
    QString m_currentSelectedMapHash;
};

#endif // SONGSELECTWIDGET_H
