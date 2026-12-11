#ifndef EDITORHUBWIDGET_H
#define EDITORHUBWIDGET_H

#include <QWidget>
#include <QVector>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QFrame>

#include "beatmap.h"

class MarqueeLabel;

/**
 * @brief EditorHubWidget acts as the beatmap management hub for the editor.
 *
 * Allows creators to select an existing map for modification or initiate
 * creation of a new map via NewBeatmapDialog.
 */
class EditorHubWidget : public QWidget
{
    Q_OBJECT

public:
    explicit EditorHubWidget(QWidget *parent = nullptr);
    ~EditorHubWidget() override = default;

    void refreshMapList(bool deferPreview = false);
    void preloadMaps();

signals:
    void backRequested();
    void createMapRequested(const Beatmap &newBeatmap, const QString &audioPath, const QString &coverPath);
    void editMapRequested(const Beatmap &beatmap);

protected:
    void paintEvent(QPaintEvent *event) override;
    void showEvent(QShowEvent *event) override;

private slots:
    void handleCreateNewMap();
    void handleImportFolder();
    void handleMapSelected(int row);
    void selectMapSilently(int row);

private:
    void refreshMapListInternal(bool preloadOnly, bool deferPreview);
    void scheduleDeferredPreview(const Beatmap &map);
    void selectMapInternal(int row, bool triggerMedia);
    void setupUi();
    void applySearchFilter();
    void updateDetailsCard(const Beatmap &map);
    void updateEmptyStateVisibility();
    void playPreview(const Beatmap &map);

    QVector<Beatmap> m_loadedBeatmaps;

    // Header controls
    QPushButton *m_backBtn;
    QPushButton *m_importFolderBtn;
    QPushButton *m_createMapBtn;

    // Content container & Empty State
    QWidget *m_contentContainer;
    QWidget *m_emptyStateWidget;

    // Map List (Left column)
    QLineEdit *m_searchEdit;
    QListWidget *m_mapListWidget;
    QLabel *m_noSearchResultsLabel;
    QString m_lastVisibleBkey;

    // Large Details Card (Right column)
    QFrame *m_detailsCard;
    QLabel *m_coverArtLabel;
    QLabel *m_titleLabel;
    QLabel *m_artistLabel;
    QLabel *m_mapperLabel;
    QLabel *m_difficultyLabel;
    QLabel *m_bpmLabel;
    QLabel *m_notesCountLabel;
    QLabel *m_durationLabel;
    QPushButton *m_startEditBtn;
    QVector<MarqueeLabel*> m_cardTitleLabels;
};

#endif // EDITORHUBWIDGET_H
