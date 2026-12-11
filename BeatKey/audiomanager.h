#ifndef AUDIOMANAGER_H
#define AUDIOMANAGER_H

#include <QObject>
#include <QString>
#include <QUrl>
#include <QElapsedTimer>

class QMediaPlayer;
class QAudioOutput;
class QSoundEffect;

/**
 * @brief AudioPaths contains centralized constants for internal QRC assets and external song directories.
 */
namespace AudioPaths {
    // Встроенные ресурсы (.qrc внутри .exe)
    inline const QString MENU_THEME      = QStringLiteral("qrc:/assets/audio/menu_theme.mp3");
    inline const QString RESULTS_THEME   = QStringLiteral("qrc:/assets/audio/results_theme.mp3");

    inline const QString SFX_HIT         = QStringLiteral("qrc:/assets/audio/hit.wav");
    inline const QString SFX_MISS        = QStringLiteral("qrc:/assets/audio/miss.wav");
    inline const QString SFX_COMBO_BREAK = QStringLiteral("qrc:/assets/audio/combo_break.wav");
    inline const QString SFX_METRONOME   = QStringLiteral("qrc:/assets/audio/metronome.wav");
    inline const QString SFX_COUNTDOWN   = QStringLiteral("qrc:/assets/audio/countdown.wav");
    inline const QString SFX_FAIL        = QStringLiteral("qrc:/assets/audio/fail.wav");
    inline const QString SFX_CLEAR       = QStringLiteral("qrc:/assets/audio/clear.mp3");
    inline const QString SFX_INTRO       = QStringLiteral("qrc:/assets/audio/intro_jingle.mp3");
    inline const QString SFX_CLICK       = QStringLiteral("qrc:/assets/audio/button_click.wav");
    inline const QString SFX_HOVER       = QStringLiteral("qrc:/assets/audio/button_hover.wav");

    // Директория для внешних треков и карт на диске
    inline const QString SONGS_DIR       = QStringLiteral("assets/songs/");
}

/**
 * @brief AudioManager manages all background music playback, sound effects, and timing synchronization.
 *
 * Implemented as a thread-safe singleton, reactive to SettingsManager volume changes.
 */
class AudioManager : public QObject
{
    Q_OBJECT

public:
    static AudioManager& instance();

    // ========================================================================
    // Music Controls (BGM)
    // ========================================================================
    void playMenuMusic();
    void playResultsMusic();
    void playTrack(const QString &sourcePath, bool loop = false);
    void pauseMusic();
    void resumeMusic();
    void stopMusic();
    bool isMusicPlaying() const;
    QString currentTrackSource() const { return m_currentTrackSource; }

    // ========================================================================
    // Rhythm Synchronization & Timing
    // ========================================================================
    qint64 currentPositionMs() const;
    qint64 syncedPositionMs() const;
    qint64 trackDurationMs() const;
    void setPositionMs(qint64 positionMs);

    // ========================================================================
    // Sound Effects (Low-latency SFX)
    // ========================================================================
    void playHitSound();
    void playMissSound();
    void playComboBreakSound();
    void playMetronomeSound();
    void playCountdownSound();
    void playFailSound();
    void playClearSound();
    void stopClearSound();
    void playIntroJingle();
    void stopIntroJingle();
    void playClickSound();
    void playHoverSound();
    void releaseExternalAudioLocks();
    void reloadAudioAssets();

    void cleanup();

public slots:
    void updateVolumes();

signals:
    void trackFinished();
    void positionChanged(qint64 positionMs);

private:
    explicit AudioManager(QObject *parent = nullptr);
    ~AudioManager() override;
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    void initMusicPlayer();
    void initSoundEffects();
    QUrl resolveUrl(const QString &sourcePath) const;

    // Music playback
    QMediaPlayer *m_musicPlayer;
    QAudioOutput *m_musicOutput;
    QString m_currentTrackSource;
    qint64 m_pendingPositionMs;

    // Preloaded sound effects
    QSoundEffect *m_sfxHit;
    QSoundEffect *m_sfxMiss;
    QSoundEffect *m_sfxComboBreak;
    QSoundEffect *m_sfxMetronome;
    QSoundEffect *m_sfxCountdown;
    QSoundEffect *m_sfxFail;
    QMediaPlayer *m_clearPlayer;
    QAudioOutput *m_clearOutput;
    QMediaPlayer *m_introPlayer;
    QAudioOutput *m_introOutput;
    QSoundEffect *m_sfxClick;
    QSoundEffect *m_sfxHover;
    QElapsedTimer m_clickDebounceTimer;
    QElapsedTimer m_hoverDebounceTimer;
};

#endif // AUDIOMANAGER_H
