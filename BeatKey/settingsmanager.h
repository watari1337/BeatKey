#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QKeyEvent>
#include <QKeySequence>
#include <QSettings>
#include <QUuid>
#include <QCryptographicHash>

/**
 * @brief SettingsManager handles loading, storing, and accessing game configuration.
 *
 * Config is persisted in "settings.ini" using QSettings format.
 * Implemented as a thread-safe singleton with Qt signals for reactive UI updates.
 */
class SettingsManager : public QObject
{
    Q_OBJECT

public:
    static SettingsManager& instance();

    // Default configuration values per TZ
    static constexpr int DEFAULT_MASTER_VOLUME = 80;
    static constexpr int DEFAULT_MUSIC_VOLUME = 80;
    static constexpr int DEFAULT_SFX_VOLUME = 80;
    static constexpr int DEFAULT_AUDIO_OFFSET_MS = 0;
    static constexpr int MIN_AUDIO_OFFSET_MS = -1000;
    static constexpr int MAX_AUDIO_OFFSET_MS = 1000;
    static constexpr Qt::Key DEFAULT_PRIMARY_KEY = Qt::Key_D;
    static constexpr Qt::Key DEFAULT_SECONDARY_KEY = Qt::Key_K;
    static inline const QString DEFAULT_NICKNAME = QStringLiteral("Player");
    static constexpr int MIN_NICKNAME_LENGTH = 3;
    static constexpr int MAX_NICKNAME_LENGTH = 20;
    static constexpr int MIN_WINDOW_WIDTH = 960;
    static constexpr int MAX_WINDOW_WIDTH = 7680;
    static constexpr int MIN_WINDOW_HEIGHT = 540;
    static constexpr int MAX_WINDOW_HEIGHT = 4320;
    static constexpr bool DEFAULT_FULLSCREEN = false;
    static constexpr int DEFAULT_BG_DIM_PERCENT = 50;
    static constexpr int DEFAULT_BG_BLUR_RADIUS = 0;
    static constexpr int DEFAULT_BG_DESAT_PERCENT = 0;
    static constexpr int DEFAULT_BG_VIGNETTE_PERCENT = 50;
    static constexpr bool DEFAULT_HIT_ANIMATIONS_ENABLED = true;

    // Load / Save
    static QString appDataDir();
    void loadSettings();
    void saveSettings();
    void resetToDefaults();

    // Player Profile
    QString nickname() const;
    void setNickname(const QString &nick);
    static QString sanitizeNickname(const QString &nick);

    QString userSecretKey() const;
    bool setUserSecretKey(const QString &key);
    QString userId() const;
    void regenerateSecretKey();
    bool ensureUserSecretKey();
    static bool isValidUuid(const QString &key);

    // Audio
    int masterVolume() const;
    void setMasterVolume(int volume);

    int musicVolume() const;
    void setMusicVolume(int volume);

    int sfxVolume() const;
    void setSfxVolume(int volume);

    float effectiveMusicVolume() const;
    float effectiveSfxVolume() const;

    int audioOffsetMs() const;
    void setAudioOffsetMs(int offsetMs);

    // Controls
    Qt::Key primaryKey() const;
    void setPrimaryKey(Qt::Key key);

    Qt::Key secondaryKey() const;
    void setSecondaryKey(Qt::Key key);

    // Video
    bool isFullscreen() const;
    void setFullscreen(bool fullscreen);

    int windowWidth() const;
    int windowHeight() const;
    void setWindowResolution(int width, int height);

    // Background Display
    int bgDimPercent() const;
    void setBgDimPercent(int percent);

    int bgBlurRadius() const;
    void setBgBlurRadius(int radius);

    int bgDesatPercent() const;
    void setBgDesatPercent(int percent);

    int bgVignettePercent() const;
    void setBgVignettePercent(int percent);

    // Editor Settings
    bool editorHitsoundsEnabled() const;
    void setEditorHitsoundsEnabled(bool enabled);

    // Gameplay Visual Settings
    bool hitAnimationsEnabled() const;
    void setHitAnimationsEnabled(bool enabled);

    // Helpers
    static QString keyToString(Qt::Key key);
    static Qt::Key stringToKey(const QString &str);
    static Qt::Key normalizeKey(const QKeyEvent *event);
    static bool isKeyMatching(const QKeyEvent *event, Qt::Key expectedKey);
    QString configFilePath() const;

signals:
    void nicknameChanged(const QString &nickname);
    void userSecretKeyChanged(const QString &key);
    void masterVolumeChanged(int volume);
    void musicVolumeChanged(int volume);
    void sfxVolumeChanged(int volume);
    void audioOffsetChanged(int offsetMs);
    void keyBindingsChanged(Qt::Key primary, Qt::Key secondary);
    void fullscreenChanged(bool fullscreen);
    void bgDimPercentChanged(int percent);
    void bgBlurRadiusChanged(int radius);
    void bgDesatPercentChanged(int percent);
    void bgVignettePercentChanged(int percent);
    void editorHitsoundsEnabledChanged(bool enabled);
    void hitAnimationsEnabledChanged(bool enabled);
    void settingsReset();
    void settingsSaved();

private:
    explicit SettingsManager(QObject *parent = nullptr);
    ~SettingsManager() override = default;
    SettingsManager(const SettingsManager&) = delete;
    SettingsManager& operator=(const SettingsManager&) = delete;

    QString m_configPath;

    // Cached values
    QString m_nickname;
    QString m_userSecretKey;
    int m_masterVolume;
    int m_musicVolume;
    int m_sfxVolume;
    int m_audioOffsetMs;
    Qt::Key m_primaryKey;
    Qt::Key m_secondaryKey;
    bool m_fullscreen;
    int m_windowWidth;
    int m_windowHeight;
    int m_bgDimPercent;
    int m_bgBlurRadius;
    int m_bgDesatPercent;
    int m_bgVignettePercent;
    bool m_editorHitsoundsEnabled;
    bool m_hitAnimationsEnabled;
};

#endif // SETTINGSMANAGER_H
