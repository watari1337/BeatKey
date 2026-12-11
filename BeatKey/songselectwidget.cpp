#include <QStandardPaths>
#include "songselectwidget.h"
#include "beatmapmanager.h"
#include "audiomanager.h"
#include "theme.h"
#include "covermanager.h"
#include "leaderboardmanager.h"
#include "settingsmanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFileDialog>
#include <QPainter>
#include <QGraphicsDropShadowEffect>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QCoreApplication>
#include <QTimer>

QString SongSelectWidget::songsDirectory()
{
    QString path = QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("songs"));
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(QStringLiteral("."));
    }
    return path;
}

SongSelectWidget::SongSelectWidget(QWidget *parent)
    : QWidget(parent)
    , m_backBtn(nullptr)
    , m_importFolderBtn(nullptr)
    , m_contentContainer(nullptr)
    , m_emptyStateWidget(nullptr)
    , m_searchEdit(nullptr)
    , m_songListWidget(nullptr)
    , m_noSearchResultsLabel(nullptr)
    , m_detailsCard(nullptr)
    , m_coverArtLabel(nullptr)
    , m_titleLabel(nullptr)
    , m_artistLabel(nullptr)
    , m_mapperLabel(nullptr)
    , m_difficultyLabel(nullptr)
    , m_bpmLabel(nullptr)
    , m_notesCountLabel(nullptr)
    , m_durationLabel(nullptr)
    , m_startPlayBtn(nullptr)
    , m_tabGlobalBtn(nullptr)
    , m_tabLocalBtn(nullptr)
    , m_refreshLeaderboardBtn(nullptr)
    , m_leaderboardStatusLabel(nullptr)
    , m_leaderboardTable(nullptr)
    , m_emptyLeaderboardLabel(nullptr)
    , m_userBestCard(nullptr)
    , m_userBestLabel(nullptr)
    , m_isGlobalTabActive(true)
{
    setAttribute(Qt::WA_StyledBackground, true);
    songsDirectory(); // Гарантируем создание папки songs около исполняемого файла
    setupUi();

    connect(&LeaderboardManager::instance(), &LeaderboardManager::leaderboardLoaded,
            this, &SongSelectWidget::handleLeaderboardLoaded);
    connect(&LeaderboardManager::instance(), &LeaderboardManager::statusMessage,
            this, [this](const QString &msg) {
                if (m_leaderboardStatusLabel) {
                    m_leaderboardStatusLabel->setText(msg);
                }
            });
    connect(&LeaderboardManager::instance(), &LeaderboardManager::networkError,
            this, [this](const QString &err) {
                if (m_leaderboardStatusLabel) {
                    m_leaderboardStatusLabel->setText(err);
                }
            });
}

void SongSelectWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    Theme::paintWindowBackground(&painter, rect());
}

void SongSelectWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refreshSongList(true);
}

void SongSelectWidget::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(40, 30, 40, 30);
    mainLayout->setSpacing(20);

    // ========================================================================
    // Header Layout: Back button, Title, Add Map button (Top-Right)
    // ========================================================================
    auto *headerLayout = new QHBoxLayout();

    m_backBtn = new QPushButton(QStringLiteral("← Главное меню"), this);
    m_backBtn->setCursor(Qt::PointingHandCursor);
    m_backBtn->setStyleSheet(Theme::secondaryButtonStyle());
    connect(m_backBtn, &QPushButton::clicked, this, [this]() {
        AudioManager::instance().playClickSound();
        AudioManager::instance().playMenuMusic();
        emit backRequested();
    });

    auto *titleLabel = new QLabel(QStringLiteral("Выбор карты"), this);
    titleLabel->setStyleSheet(QStringLiteral(
        "font-family: 'Segoe UI', sans-serif;"
        "font-size: 19px;"
        "font-weight: 600;"
        "color: #b0a6cc;"
    ));

    m_importFolderBtn = new QPushButton(QStringLiteral("Загрузить папку"), this);
    m_importFolderBtn->setCursor(Qt::PointingHandCursor);
    m_importFolderBtn->setStyleSheet(Theme::primaryButtonStyle());
    connect(m_importFolderBtn, &QPushButton::clicked, this, &SongSelectWidget::handleImportFolder);

    headerLayout->addWidget(m_backBtn);
    headerLayout->addSpacing(25);
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch(1);
    headerLayout->addWidget(m_importFolderBtn);

    mainLayout->addLayout(headerLayout);

    // ========================================================================
    // Central Container (Split into Song List and Details Card with embedded Leaderboard)
    // ========================================================================
    m_contentContainer = new QWidget(this);
    m_contentContainer->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *contentLayout = new QHBoxLayout(m_contentContainer);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(25);

    // 1. Song Search & List (Left column)
    QWidget *leftColumnWidget = createSearchColumn(
        m_contentContainer, 340, 420,
        m_searchEdit, m_songListWidget, m_noSearchResultsLabel
    );
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        applySearchFilter();
    });
    connect(m_songListWidget, &QListWidget::currentRowChanged,
            this, &SongSelectWidget::handleSongSelected);
    connect(m_songListWidget, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        int row = m_songListWidget->row(item);
        if (row >= 0 && row < m_loadedBeatmaps.size()) {
            const Beatmap &map = m_loadedBeatmaps[row];
            if (!AudioManager::instance().isMusicPlaying() ||
                AudioManager::instance().currentTrackSource() != map.extractedAudioPath) {
                playPreview(map);
            }
        }
    });

    contentLayout->addWidget(leftColumnWidget);

    // 2. Large Colored Details Card with embedded Leaderboard (Right column)
    m_detailsCard = new QFrame(m_contentContainer);
    m_detailsCard->setObjectName(QStringLiteral("detailsCard"));
    m_detailsCard->setStyleSheet(Theme::songSelectDetailsCardStyle());

    auto *cardShadow = new QGraphicsDropShadowEffect(m_detailsCard);
    cardShadow->setBlurRadius(20);
    cardShadow->setColor(QColor(0, 0, 0, 160));
    cardShadow->setOffset(0, 6);
    m_detailsCard->setGraphicsEffect(cardShadow);

    auto *detailsLayout = new QVBoxLayout(m_detailsCard);
    detailsLayout->setContentsMargins(28, 22, 28, 22);
    detailsLayout->setSpacing(12);

    // Header inside card (Cover Art + Title Marquee/Artist/Mapper)
    auto *topMetaLayout = new QHBoxLayout();
    topMetaLayout->setSpacing(18);

    m_coverArtLabel = new QLabel(m_detailsCard);
    m_coverArtLabel->setFixedSize(96, 96);
    m_coverArtLabel->setStyleSheet(QStringLiteral(
        "background: transparent;"
        "border: none;"
        "color: #7d6b99;"
        "font-size: 13px;"
    ));
    m_coverArtLabel->setAlignment(Qt::AlignCenter);

    auto *titleCol = new QVBoxLayout();
    titleCol->setAlignment(Qt::AlignVCenter);
    titleCol->setSpacing(4);

    m_titleLabel = new MarqueeLabel(m_detailsCard);
    m_titleLabel->setLabelFont(QFont(QStringLiteral("Segoe UI"), 20, QFont::Bold));
    m_titleLabel->setTextColor(Theme::Colors::TextPrimary);
    m_titleLabel->setFixedHeight(32);
    m_titleLabel->setActive(true);

    m_artistLabel = new QLabel(m_detailsCard);
    m_artistLabel->setStyleSheet(QStringLiteral(
        "font-family: 'Segoe UI', sans-serif;"
        "font-size: 15px;"
        "font-weight: 600;"
        "color: #bb9af7;"
        "background: transparent;"
        "border: none;"
    ));

    m_mapperLabel = new QLabel(m_detailsCard);
    m_mapperLabel->setStyleSheet(QStringLiteral("color: #a09cb0; font-size: 12px; background: transparent; border: none;"));

    titleCol->addWidget(m_titleLabel);
    titleCol->addWidget(m_artistLabel);
    titleCol->addWidget(m_mapperLabel);

    topMetaLayout->addWidget(m_coverArtLabel);
    topMetaLayout->addLayout(titleCol, 1);
    detailsLayout->addLayout(topMetaLayout);

    // Horizontal Row of Parameters (Difficulty, BPM, Notes count, Duration)
    auto *paramsLayout = new QHBoxLayout();
    paramsLayout->setSpacing(10);

    auto createParamBox = [this](const QString &title, QLabel *&valLabel) -> QWidget* {
        auto *box = new QWidget(m_detailsCard);
        box->setStyleSheet(QStringLiteral(
            "background: rgba(24, 17, 44, 180);"
            "border: 1px solid #5a388f;"
            "border-radius: 8px;"
        ));
        auto *l = new QVBoxLayout(box);
        l->setContentsMargins(10, 6, 10, 6);
        l->setSpacing(2);

        auto *t = new QLabel(title, box);
        t->setStyleSheet(QStringLiteral("color: #8888aa; font-size: 10px; font-weight: bold; text-transform: uppercase; background: transparent; border: none;"));

        valLabel = new QLabel(QStringLiteral("-"), box);
        valLabel->setStyleSheet(QStringLiteral("color: #ffffff; font-size: 14px; font-weight: bold; background: transparent; border: none;"));

        l->addWidget(t);
        l->addWidget(valLabel);
        return box;
    };

    paramsLayout->addWidget(createParamBox(QStringLiteral("Сложность"), m_difficultyLabel));
    paramsLayout->addWidget(createParamBox(QStringLiteral("Темп (BPM)"), m_bpmLabel));
    paramsLayout->addWidget(createParamBox(QStringLiteral("Количество нот"), m_notesCountLabel));
    paramsLayout->addWidget(createParamBox(QStringLiteral("Длительность"), m_durationLabel));

    detailsLayout->addLayout(paramsLayout);

    // Separator line
    auto *separator = new QFrame(m_detailsCard);
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet(QStringLiteral("background: #5a388f; max-height: 1px; border: none;"));
    detailsLayout->addWidget(separator);

    // ========================================================================
    // Leaderboard Section (Integrated inside Details Card)
    // ========================================================================
    auto *lbTopLayout = new QHBoxLayout();
    lbTopLayout->setSpacing(8);

    m_tabGlobalBtn = new QPushButton(QStringLiteral("Глобальный"), m_detailsCard);
    m_tabGlobalBtn->setCursor(Qt::PointingHandCursor);
    m_tabGlobalBtn->setStyleSheet(Theme::leaderboardTabActiveStyle());
    m_tabGlobalBtn->setFixedHeight(28);

    m_tabLocalBtn = new QPushButton(QStringLiteral("Локальный"), m_detailsCard);
    m_tabLocalBtn->setCursor(Qt::PointingHandCursor);
    m_tabLocalBtn->setStyleSheet(Theme::leaderboardTabInactiveStyle());
    m_tabLocalBtn->setFixedHeight(28);

    connect(m_tabGlobalBtn, &QPushButton::clicked, this, [this]() {
        if (!m_isGlobalTabActive) {
            AudioManager::instance().playClickSound();
            handleLeaderboardTabChanged(true);
        }
    });

    connect(m_tabLocalBtn, &QPushButton::clicked, this, [this]() {
        if (m_isGlobalTabActive) {
            AudioManager::instance().playClickSound();
            handleLeaderboardTabChanged(false);
        }
    });

    lbTopLayout->addWidget(m_tabGlobalBtn);
    lbTopLayout->addWidget(m_tabLocalBtn);
    lbTopLayout->addSpacing(12);

    m_leaderboardStatusLabel = new QLabel(m_detailsCard);
    m_leaderboardStatusLabel->setStyleSheet(Theme::leaderboardStatusLabelStyle());
    lbTopLayout->addWidget(m_leaderboardStatusLabel);

    lbTopLayout->addStretch(1);

    m_refreshLeaderboardBtn = new QPushButton(QStringLiteral("Обновить"), m_detailsCard);
    m_refreshLeaderboardBtn->setCursor(Qt::PointingHandCursor);
    m_refreshLeaderboardBtn->setStyleSheet(Theme::secondaryButtonStyle());
    m_refreshLeaderboardBtn->setFixedHeight(28);
    connect(m_refreshLeaderboardBtn, &QPushButton::clicked, this, [this]() {
        AudioManager::instance().playClickSound();
        refreshCurrentLeaderboard(true);
    });
    lbTopLayout->addWidget(m_refreshLeaderboardBtn);
    detailsLayout->addLayout(lbTopLayout);

    // Table Widget (5 columns: #, Игрок, Счет, Точность, Комбо)
    m_leaderboardTable = new QTableWidget(0, 5, m_detailsCard);
    m_leaderboardTable->setStyleSheet(Theme::leaderboardTableStyle());
    m_leaderboardTable->setHorizontalHeaderLabels({
        QStringLiteral("#"),
        QStringLiteral("Игрок"),
        QStringLiteral("Счет"),
        QStringLiteral("Точность"),
        QStringLiteral("Комбо")
    });
    m_leaderboardTable->verticalHeader()->setVisible(false);
    m_leaderboardTable->verticalHeader()->setDefaultSectionSize(26);
    m_leaderboardTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_leaderboardTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_leaderboardTable->setFocusPolicy(Qt::NoFocus);
    m_leaderboardTable->setShowGrid(false);
    m_leaderboardTable->horizontalHeader()->setHighlightSections(false);
    m_leaderboardTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_leaderboardTable->setColumnWidth(0, 36);
    m_leaderboardTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_leaderboardTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_leaderboardTable->setColumnWidth(2, 100);
    m_leaderboardTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_leaderboardTable->setColumnWidth(3, 85);
    m_leaderboardTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    m_leaderboardTable->setColumnWidth(4, 65);

    detailsLayout->addWidget(m_leaderboardTable, 1);

    m_emptyLeaderboardLabel = new QLabel(QStringLiteral("Пока нет рекордов.\nСыграйте эту карту первым!"), m_detailsCard);
    m_emptyLeaderboardLabel->setAlignment(Qt::AlignCenter);
    m_emptyLeaderboardLabel->setStyleSheet(Theme::leaderboardEmptyLabelStyle());
    m_emptyLeaderboardLabel->setVisible(false);
    detailsLayout->addWidget(m_emptyLeaderboardLabel, 1);

    // User personal best card
    m_userBestCard = new QFrame(m_detailsCard);
    m_userBestCard->setStyleSheet(Theme::leaderboardUserBestCardStyle());
    auto *userBestLayout = new QHBoxLayout(m_userBestCard);
    userBestLayout->setContentsMargins(12, 6, 12, 6);
    m_userBestLabel = new QLabel(QStringLiteral("Ваш рекорд: нет данных"), m_userBestCard);
    m_userBestLabel->setStyleSheet(Theme::leaderboardUserBestLabelStyle());
    userBestLayout->addWidget(m_userBestLabel);
    detailsLayout->addWidget(m_userBestCard);

    // Play action button at bottom of card
    m_startPlayBtn = new QPushButton(QStringLiteral("Начать игру"), m_detailsCard);
    m_startPlayBtn->setCursor(Qt::PointingHandCursor);
    m_startPlayBtn->setStyleSheet(Theme::successButtonStyle());
    m_startPlayBtn->setMinimumHeight(44);
    connect(m_startPlayBtn, &QPushButton::clicked, this, [this]() {
        AudioManager::instance().playClickSound();
        int row = m_songListWidget->currentRow();
        if (row >= 0 && row < m_loadedBeatmaps.size()) {
            const Beatmap &map = m_loadedBeatmaps[row];
            if (map.notes.isEmpty() || map.totalNotes() == 0) {
                CoverManager::showMediaErrorDialog(
                    this,
                    QStringLiteral("Карта пуста"),
                    QStringLiteral("В этой карте нет нот для игры.\nДобавьте ноты в редакторе карт перед началом игры.")
                );
                return;
            }
            emit playMapRequested(map);
        }
    });
    detailsLayout->addWidget(m_startPlayBtn);

    contentLayout->addWidget(m_detailsCard, 1);
    mainLayout->addWidget(m_contentContainer, 1);

    // ========================================================================
    // Empty State Widget (When no .bkey files are found)
    // ========================================================================
    m_emptyStateWidget = new QWidget(this);
    m_emptyStateWidget->setStyleSheet(QStringLiteral("background: transparent;"));
    auto *emptyLayout = new QVBoxLayout(m_emptyStateWidget);
    emptyLayout->setAlignment(Qt::AlignCenter);
    emptyLayout->setSpacing(14);

    auto *emptyIcon = new QLabel(QStringLiteral(".bkey"), m_emptyStateWidget);
    emptyIcon->setAlignment(Qt::AlignCenter);
    emptyIcon->setStyleSheet(QStringLiteral("font-size: 24px; font-weight: 600; color: #8e62c8; letter-spacing: 1px;"));

    auto *emptyTitle = new QLabel(QStringLiteral("Добавьте треки"), m_emptyStateWidget);
    emptyTitle->setAlignment(Qt::AlignCenter);
    emptyTitle->setStyleSheet(QStringLiteral(
        "font-family: 'Segoe UI', sans-serif;"
        "font-size: 24px;"
        "font-weight: bold;"
        "color: #ffffff;"
    ));

    auto *emptyDesc = new QLabel(
        QStringLiteral("В папке с игрой пока нет карт.\n"
                       "Нажмите кнопку «Загрузить папку» в правом верхнем углу, чтобы загрузить файлы карт .bkey."),
        m_emptyStateWidget
    );
    emptyDesc->setAlignment(Qt::AlignCenter);
    emptyDesc->setStyleSheet(QStringLiteral("color: #a09cb0; font-size: 15px; line-height: 1.5;"));

    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyIcon);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyDesc);
    emptyLayout->addStretch(2);

    mainLayout->addWidget(m_emptyStateWidget, 1);
}

void SongSelectWidget::preloadSongs()
{
    refreshSongListInternal(true, false);
}

void SongSelectWidget::refreshSongList(bool deferPreview)
{
    refreshSongListInternal(false, deferPreview);
}

void SongSelectWidget::scheduleDeferredPreviewAndLeaderboard(const Beatmap &map)
{
    const QString scheduledHash = map.id;
    const Beatmap scheduledMap = map;
    QTimer::singleShot(220, this, [this, scheduledHash, scheduledMap]() {
        if (!isVisible() || m_currentSelectedMapHash != scheduledHash) {
            return;
        }
        if (!AudioManager::instance().isMusicPlaying() ||
            AudioManager::instance().currentTrackSource() != scheduledMap.extractedAudioPath) {
            playPreview(scheduledMap);
        }
        refreshCurrentLeaderboard(false);
    });
}

void SongSelectWidget::refreshSongListInternal(bool preloadOnly, bool deferPreview)
{
    QString targetDir = songsDirectory();

    QStringList errors;
    QVector<DuplicateBeatmapGroup> duplicates;
    QVector<Beatmap> newMaps = BeatmapManager::instance().loadAllFromDirectory(targetDir, &errors, &duplicates);
    if (!preloadOnly && !duplicates.isEmpty()) {
        BeatmapManager::instance().promptAndResolveDuplicates(this, duplicates);
    }

    bool mapsChanged = (newMaps.size() != m_loadedBeatmaps.size());
    if (!mapsChanged) {
        for (int i = 0; i < newMaps.size(); ++i) {
            if (newMaps[i].id != m_loadedBeatmaps[i].id ||
                newMaps[i].bkeyFilePath != m_loadedBeatmaps[i].bkeyFilePath) {
                mapsChanged = true;
                break;
            }
        }
    }

    if (!mapsChanged && m_songListWidget->count() == newMaps.size() && !newMaps.isEmpty()) {
        if (m_searchEdit && !m_searchEdit->text().trimmed().isEmpty()) {
            applySearchFilter();
        }
        int curRow = m_songListWidget->currentRow();
        if (curRow >= 0 && curRow < m_loadedBeatmaps.size()) {
            const Beatmap &map = m_loadedBeatmaps[curRow];
            if (m_currentSelectedMapHash != map.id) {
                m_currentSelectedMapHash = map.id;
                m_lastVisibleBkey = map.bkeyFilePath;
                updateDetailsCard(map);
            }
            if (!preloadOnly) {
                if (deferPreview) {
                    scheduleDeferredPreviewAndLeaderboard(map);
                } else {
                    if (!AudioManager::instance().isMusicPlaying() ||
                        AudioManager::instance().currentTrackSource() != map.extractedAudioPath) {
                        playPreview(map);
                    }
                    refreshCurrentLeaderboard(false);
                }
            }
        }
        return;
    }

    int previousSelectedRow = m_songListWidget->currentRow();
    QString previousSelectedBkey = (previousSelectedRow >= 0 && previousSelectedRow < m_loadedBeatmaps.size())
        ? m_loadedBeatmaps[previousSelectedRow].bkeyFilePath : QString();

    m_loadedBeatmaps = newMaps;

    {
        const QSignalBlocker blocker(m_songListWidget);
        m_songListWidget->clear();
        m_cardTitleLabels.clear();
        for (const auto &map : m_loadedBeatmaps) {
            auto *item = new QListWidgetItem();
            item->setSizeHint(QSize(0, 64));

            auto *cardWidget = new QWidget();
            cardWidget->setAttribute(Qt::WA_TransparentForMouseEvents);
            auto *cardLayout = new QHBoxLayout(cardWidget);
            cardLayout->setContentsMargins(8, 4, 8, 4);
            cardLayout->setSpacing(10);

            // Миниатюра обложки (40x40 с достаточными отступами)
            auto *coverLabel = new QLabel(cardWidget);
            coverLabel->setFixedSize(40, 40);
            coverLabel->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
            QPixmap coverPix = map.coverImage;
            if (coverPix.isNull()) {
                coverPix = CoverManager::standardCoverPixmap(CoverManager::StandardCover::Standard2);
            }
            coverLabel->setPixmap(CoverManager::createRoundedThumbnail(coverPix, 40, 6));
            cardLayout->addWidget(coverLabel);

            // Текстовый блок
            auto *textLayout = new QVBoxLayout();
            textLayout->setSpacing(2);
            textLayout->setContentsMargins(0, 0, 0, 0);

            auto *titleLabel = new MarqueeLabel(QStringLiteral("%1 — %2").arg(map.meta.title, map.meta.artist), cardWidget);
            titleLabel->setLabelFont(QFont(QStringLiteral("Segoe UI"), 13, QFont::DemiBold));
            titleLabel->setTextColor(Theme::Colors::TextPrimary);

            auto *subLabel = new QLabel(QStringLiteral("[%1 • %2]").arg(map.meta.difficultyName, map.formattedBpm()), cardWidget);
            subLabel->setStyleSheet(QStringLiteral(
                "color: #bb9af7; font-family: 'Segoe UI', sans-serif; font-size: 11px; background: transparent;"
            ));

            textLayout->addWidget(titleLabel);
            textLayout->addWidget(subLabel);
            cardLayout->addLayout(textLayout, 1);

            m_cardTitleLabels.append(titleLabel);
            m_songListWidget->addItem(item);
            m_songListWidget->setItemWidget(item, cardWidget);
        }

        if (!m_loadedBeatmaps.isEmpty()) {
            int targetRow = 0;
            if (!previousSelectedBkey.isEmpty()) {
                for (int i = 0; i < m_loadedBeatmaps.size(); ++i) {
                    if (m_loadedBeatmaps[i].bkeyFilePath == previousSelectedBkey) {
                        targetRow = i;
                        break;
                    }
                }
            }
            m_songListWidget->setCurrentRow(targetRow);
            selectSongInternal(targetRow, false);
        }
    }

    updateEmptyStateVisibility();
    applySearchFilter();

    if (!m_loadedBeatmaps.isEmpty()) {
        int curRow = m_songListWidget->currentRow();
        if (curRow >= 0 && curRow < m_loadedBeatmaps.size()) {
            const Beatmap &map = m_loadedBeatmaps[curRow];
            m_currentSelectedMapHash = map.id;
            updateDetailsCard(map);
            if (!preloadOnly) {
                if (deferPreview) {
                    scheduleDeferredPreviewAndLeaderboard(map);
                } else {
                    playPreview(map);
                    refreshCurrentLeaderboard(false);
                }
            }
        }
    } else {
        m_currentSelectedMapHash.clear();
        if (!preloadOnly) {
            refreshCurrentLeaderboard(false);
            AudioManager::instance().playMenuMusic();
        }
    }
}

QWidget* SongSelectWidget::createSearchColumn(QWidget *parent,
                                              int minWidth,
                                              int maxWidth,
                                              QLineEdit *&outSearchEdit,
                                              QListWidget *&outListWidget,
                                              QLabel *&outEmptyLabel)
{
    auto *colWidget = new QWidget(parent);
    colWidget->setStyleSheet(QStringLiteral("background: transparent;"));
    colWidget->setMinimumWidth(minWidth);
    colWidget->setMaximumWidth(maxWidth);

    auto *colLayout = new QVBoxLayout(colWidget);
    colLayout->setContentsMargins(0, 0, 0, 0);
    colLayout->setSpacing(10);

    outSearchEdit = new QLineEdit(colWidget);
    outSearchEdit->setPlaceholderText(QStringLiteral("Поиск: название, исполнитель, автор..."));
    outSearchEdit->setClearButtonEnabled(true);
    outSearchEdit->setFixedHeight(38);
    outSearchEdit->setStyleSheet(Theme::searchLineEditStyle());
    outSearchEdit->addAction(Theme::createSearchIcon(), QLineEdit::LeadingPosition);

    outListWidget = new QListWidget(colWidget);
    outListWidget->setStyleSheet(Theme::songSelectListStyle());

    outEmptyLabel = new QLabel(QStringLiteral("Ничего не найдено"), colWidget);
    outEmptyLabel->setAlignment(Qt::AlignCenter);
    outEmptyLabel->setStyleSheet(Theme::emptySearchLabelStyle());
    outEmptyLabel->setVisible(false);

    colLayout->addWidget(outSearchEdit);
    colLayout->addWidget(outListWidget, 1);
    colLayout->addWidget(outEmptyLabel, 1);
    return colWidget;
}

void SongSelectWidget::applyBeatmapSearchFilter(QListWidget *listWidget,
                                                const QVector<Beatmap> &beatmaps,
                                                const QVector<MarqueeLabel*> &titleLabels,
                                                QLabel *emptyLabel,
                                                QPushButton *actionBtn,
                                                QString &lastVisibleBkey,
                                                const QString &query,
                                                const std::function<void(int)> &onSelectSilently)
{
    if (!listWidget) {
        return;
    }

    int visibleCount = 0;
    int firstVisibleRow = -1;
    int preferredRow = -1;

    for (int i = 0; i < listWidget->count() && i < beatmaps.size(); ++i) {
        QListWidgetItem *item = listWidget->item(i);
        const bool matches = beatmaps[i].matchesSearchQuery(query);
        if (item) {
            item->setHidden(!matches);
        }
        if (matches) {
            if (firstVisibleRow < 0) {
                firstVisibleRow = i;
            }
            if (!lastVisibleBkey.isEmpty() && beatmaps[i].bkeyFilePath == lastVisibleBkey) {
                preferredRow = i;
            }
            ++visibleCount;
        }
    }

    const bool hasMatches = (visibleCount > 0);
    listWidget->setVisible(hasMatches);
    if (emptyLabel) {
        emptyLabel->setVisible(!hasMatches);
    }
    if (actionBtn) {
        actionBtn->setEnabled(hasMatches);
    }

    if (!hasMatches) {
        const QSignalBlocker blocker(listWidget);
        listWidget->setCurrentRow(-1);
        for (MarqueeLabel *lbl : titleLabels) {
            if (lbl) {
                lbl->setActive(false);
            }
        }
        return;
    }

    int curRow = listWidget->currentRow();
    bool curRowVisible = (curRow >= 0 && curRow < listWidget->count() &&
                          listWidget->item(curRow) && !listWidget->item(curRow)->isHidden());

    if (!curRowVisible) {
        int targetRow = (preferredRow >= 0) ? preferredRow : firstVisibleRow;
        const QSignalBlocker blocker(listWidget);
        listWidget->setCurrentRow(targetRow);
        if (onSelectSilently) {
            onSelectSilently(targetRow);
        }
    } else {
        for (int i = 0; i < titleLabels.size(); ++i) {
            if (titleLabels[i]) {
                titleLabels[i]->setActive(i == curRow);
            }
        }
    }
}

void SongSelectWidget::applySearchFilter()
{
    applyBeatmapSearchFilter(
        m_songListWidget,
        m_loadedBeatmaps,
        m_cardTitleLabels,
        m_noSearchResultsLabel,
        m_startPlayBtn,
        m_lastVisibleBkey,
        m_searchEdit ? m_searchEdit->text() : QString(),
        [this](int row) { selectSongSilently(row); }
    );
}

void SongSelectWidget::updateEmptyStateVisibility()
{
    bool hasMaps = !m_loadedBeatmaps.isEmpty();
    m_contentContainer->setVisible(hasMaps);
    m_emptyStateWidget->setVisible(!hasMaps);
}

void SongSelectWidget::handleImportFolder()
{
    AudioManager::instance().playClickSound();

    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    QString chosenDir = QFileDialog::getExistingDirectory(
        this,
        QStringLiteral("Выберите папку с картами BeatKey"),
        desktopPath,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );

    if (chosenDir.isEmpty()) {
        return;
    }

    QString targetDir = songsDirectory();
    BeatmapManager::instance().importAllFromDirectory(chosenDir, targetDir);

    refreshSongList();
}

void SongSelectWidget::playPreview(const Beatmap &map)
{
    if (!map.extractedAudioPath.isEmpty() && QFile::exists(map.extractedAudioPath)) {
        AudioManager::instance().playTrack(map.extractedAudioPath, true);
        if (map.meta.previewTimeMs > 0) {
            AudioManager::instance().setPositionMs(map.meta.previewTimeMs);
        }
    } else {
        AudioManager::instance().stopMusic();
    }
}

void SongSelectWidget::selectSongSilently(int row)
{
    selectSongInternal(row, true);
}

void SongSelectWidget::selectSongInternal(int row, bool triggerMediaAndLeaderboard)
{
    if (row < 0 || row >= m_loadedBeatmaps.size()) return;

    for (int i = 0; i < m_cardTitleLabels.size(); ++i) {
        if (m_cardTitleLabels[i]) {
            m_cardTitleLabels[i]->setActive(i == row);
        }
    }

    const Beatmap &map = m_loadedBeatmaps[row];
    m_lastVisibleBkey = map.bkeyFilePath;
    m_currentSelectedMapHash = map.id;
    updateDetailsCard(map);
    if (triggerMediaAndLeaderboard) {
        playPreview(map);
        refreshCurrentLeaderboard(false);
    }
}

void SongSelectWidget::handleSongSelected(int row)
{
    AudioManager::instance().playClickSound();
    selectSongSilently(row);
}

void SongSelectWidget::handleLeaderboardLoaded(const QString &mapHash, const QList<ScoreRecord> &records, bool isGlobal)
{
    if (mapHash != m_currentSelectedMapHash) {
        return;
    }
    // На локальной вкладке игнорируем запоздавшие сетевые ответы глобальной вкладки
    if (!m_isGlobalTabActive && isGlobal) {
        return;
    }

    updateLeaderboardTable(records);
    if (m_leaderboardStatusLabel) {
        if (isGlobal) {
            m_leaderboardStatusLabel->setText(QStringLiteral("Глобальные"));
        } else if (!m_isGlobalTabActive) {
            m_leaderboardStatusLabel->setText(QStringLiteral("Локальные"));
        }
        // На вкладке «Глобальный» при авто-откате к локальным записям (isGlobal == false)
        // оставляем информационное сообщение об ошибке/статусе из networkError / statusMessage.
    }
}

void SongSelectWidget::handleLeaderboardTabChanged(bool globalTab)
{
    m_isGlobalTabActive = globalTab;
    if (m_tabGlobalBtn) {
        m_tabGlobalBtn->setStyleSheet(m_isGlobalTabActive ? Theme::leaderboardTabActiveStyle() : Theme::leaderboardTabInactiveStyle());
    }
    if (m_tabLocalBtn) {
        m_tabLocalBtn->setStyleSheet(!m_isGlobalTabActive ? Theme::leaderboardTabActiveStyle() : Theme::leaderboardTabInactiveStyle());
    }
    refreshCurrentLeaderboard(false);
}

void SongSelectWidget::refreshCurrentLeaderboard(bool forceNetwork)
{
    // Сразу очищаем таблицу прошлой карты, чтобы старые рекорды не оставались на экране
    if (m_leaderboardTable) {
        m_leaderboardTable->setRowCount(0);
        m_leaderboardTable->setVisible(false);
    }

    if (m_currentSelectedMapHash.isEmpty()) {
        if (m_emptyLeaderboardLabel) {
            m_emptyLeaderboardLabel->setText(QStringLiteral("Выберите карту для просмотра рекордов"));
            m_emptyLeaderboardLabel->setVisible(true);
        }
        if (m_userBestLabel) {
            m_userBestLabel->setText(QStringLiteral("Ваш рекорд: нет данных"));
        }
        if (m_leaderboardStatusLabel) {
            m_leaderboardStatusLabel->clear();
        }
        return;
    }

    if (m_emptyLeaderboardLabel) {
        m_emptyLeaderboardLabel->setText(QStringLiteral("Загрузка рекордов..."));
        m_emptyLeaderboardLabel->setVisible(true);
    }
    if (m_userBestLabel) {
        m_userBestLabel->setText(QStringLiteral("Ваш рекорд: загрузка..."));
    }

    if (m_isGlobalTabActive) {
        if (m_leaderboardStatusLabel) {
            m_leaderboardStatusLabel->setText(QStringLiteral("Загрузка..."));
        }
        LeaderboardManager::instance().fetchGlobalLeaderboard(m_currentSelectedMapHash, 10, forceNetwork);
    } else {
        if (m_leaderboardStatusLabel) {
            m_leaderboardStatusLabel->setText(QStringLiteral("Локальные"));
        }
        LeaderboardManager::instance().fetchLocalLeaderboard(m_currentSelectedMapHash, 10);
    }
}

void SongSelectWidget::updateLeaderboardTable(const QList<ScoreRecord> &records)
{
    if (!m_leaderboardTable || !m_emptyLeaderboardLabel) {
        return;
    }

    if (records.isEmpty()) {
        m_leaderboardTable->setVisible(false);
        m_emptyLeaderboardLabel->setText(QStringLiteral("Пока нет рекордов.\nСыграйте эту карту первым!"));
        m_emptyLeaderboardLabel->setVisible(true);
    } else {
        m_emptyLeaderboardLabel->setVisible(false);
        m_leaderboardTable->setVisible(true);

        int count = qMin(records.size(), 10);
        m_leaderboardTable->setRowCount(count);

        QString currentUserId = SettingsManager::instance().userId();
        QString currentNick = SettingsManager::instance().nickname();

        for (int i = 0; i < count; ++i) {
            const ScoreRecord &rec = records[i];
            bool isCurrentUser = (!rec.userId.isEmpty() && rec.userId == currentUserId) ||
                                 (rec.userId.isEmpty() && !currentNick.isEmpty() && rec.nickname == currentNick);

            // Столбец 0: Ранг
            auto *rankItem = new QTableWidgetItem(QStringLiteral("#%1").arg(i + 1));
            rankItem->setTextAlignment(Qt::AlignCenter);
            if (i == 0) {
                rankItem->setForeground(Theme::Colors::RankGold);
            } else if (i == 1) {
                rankItem->setForeground(Theme::Colors::RankSilver);
            } else if (i == 2) {
                rankItem->setForeground(Theme::Colors::RankBronze);
            } else {
                rankItem->setForeground(Theme::Colors::TextMuted);
            }

            // Столбец 1: Имя игрока
            QString nick = rec.nickname.isEmpty() ? QStringLiteral("Аноним") : rec.nickname;
            auto *playerItem = new QTableWidgetItem(nick);
            playerItem->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
            playerItem->setForeground(isCurrentUser ? Theme::Colors::AccentPurpleLight : Theme::Colors::TextPrimary);

            // Столбец 2: Счет
            auto *scoreItem = new QTableWidgetItem(QLocale(QLocale::Russian).toString(rec.score));
            scoreItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            scoreItem->setForeground(Theme::Colors::TextPrimary);

            // Столбец 3: Точность и оценка
            QString accText = QStringLiteral("%1% (%2)").arg(QString::number(rec.accuracy, 'f', 1), rec.rank());
            auto *accItem = new QTableWidgetItem(accText);
            accItem->setTextAlignment(Qt::AlignCenter);
            accItem->setForeground(Theme::Colors::TextSecondary);

            // Столбец 4: Максимальное комбо
            auto *comboItem = new QTableWidgetItem(QStringLiteral("%1x").arg(rec.maxCombo));
            comboItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            comboItem->setForeground(Theme::Colors::TextSecondary);

            if (isCurrentUser) {
                rankItem->setBackground(Theme::Colors::LeaderboardRowHighlight);
                playerItem->setBackground(Theme::Colors::LeaderboardRowHighlight);
                scoreItem->setBackground(Theme::Colors::LeaderboardRowHighlight);
                accItem->setBackground(Theme::Colors::LeaderboardRowHighlight);
                comboItem->setBackground(Theme::Colors::LeaderboardRowHighlight);

                QFont boldFont = playerItem->font();
                boldFont.setBold(true);
                playerItem->setFont(boldFont);
                scoreItem->setFont(boldFont);
            }

            m_leaderboardTable->setItem(i, 0, rankItem);
            m_leaderboardTable->setItem(i, 1, playerItem);
            m_leaderboardTable->setItem(i, 2, scoreItem);
            m_leaderboardTable->setItem(i, 3, accItem);
            m_leaderboardTable->setItem(i, 4, comboItem);
        }
    }

    // Обновление карточки персонального рекорда
    if (m_userBestLabel) {
        QString currentUserId = SettingsManager::instance().userId();
        QString currentNick = SettingsManager::instance().nickname();
        ScoreRecord userRec = LeaderboardManager::findUserRecord(records, currentUserId, currentNick);
        if (userRec.score > 0) {
            m_userBestLabel->setText(QStringLiteral("Ваш лучший результат: %1 очков • %2% (%3) • %4x")
                .arg(QLocale(QLocale::Russian).toString(userRec.score))
                .arg(QString::number(userRec.accuracy, 'f', 1))
                .arg(userRec.rank())
                .arg(userRec.maxCombo));
        } else {
            QList<ScoreRecord> localRecs = LeaderboardManager::instance().loadLocalScores(m_currentSelectedMapHash);
            ScoreRecord localUserRec = LeaderboardManager::findUserRecord(localRecs, currentUserId, currentNick);
            if (localUserRec.score > 0) {
                m_userBestLabel->setText(QStringLiteral("Ваш локальный результат: %1 очков • %2% (%3) • %4x")
                    .arg(QLocale(QLocale::Russian).toString(localUserRec.score))
                    .arg(QString::number(localUserRec.accuracy, 'f', 1))
                    .arg(localUserRec.rank())
                    .arg(localUserRec.maxCombo));
            } else {
                m_userBestLabel->setText(QStringLiteral("Ваш рекорд: еще не сыграно"));
            }
        }
    }
}

void SongSelectWidget::updateDetailsCard(const Beatmap &map)
{
    m_titleLabel->setText(map.meta.title.isEmpty() ? QStringLiteral("Без названия") : map.meta.title);
    m_titleLabel->setActive(true);
    m_artistLabel->setText(map.meta.artist.isEmpty() ? QStringLiteral("Неизвестный исполнитель") : map.meta.artist);
    m_mapperLabel->setText(QStringLiteral("Карта: %1").arg(map.meta.mapper.isEmpty() ? QStringLiteral("Аноним") : map.meta.mapper));

    m_difficultyLabel->setText(map.meta.difficultyName.isEmpty() ? BeatmapDifficulties::DEFAULT_DIFFICULTY : BeatmapDifficulties::canonicalDifficulty(map.meta.difficultyName));
    m_bpmLabel->setText(map.formattedBpm());
    m_notesCountLabel->setText(QString::number(map.totalNotes()));
    m_durationLabel->setText(map.formattedDuration());

    QPixmap cover = map.coverImage;
    if (cover.isNull()) {
        cover = CoverManager::standardCoverPixmap(CoverManager::StandardCover::Standard2);
    }
    if (!cover.isNull()) {
        m_coverArtLabel->setStyleSheet(QStringLiteral("background: transparent; border: none;"));
        m_coverArtLabel->setPixmap(CoverManager::createRoundedThumbnail(cover, 96, 12));
    } else {
        m_coverArtLabel->clear();
        m_coverArtLabel->setText(QStringLiteral("Нет обложки"));
        m_coverArtLabel->setStyleSheet(QStringLiteral(
            "background: #181128;"
            "border: 1px solid #65439c;"
            "border-radius: 12px;"
            "color: #7d6b99;"
            "font-size: 13px;"
        ));
    }
}
