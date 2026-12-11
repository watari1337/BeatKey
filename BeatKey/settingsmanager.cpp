#include "settingsmanager.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QHash>
#include <algorithm>

SettingsManager& SettingsManager::instance()
{
    static SettingsManager instance;
    return instance;
}

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_nickname(DEFAULT_NICKNAME)
    , m_masterVolume(DEFAULT_MASTER_VOLUME)
    , m_musicVolume(DEFAULT_MUSIC_VOLUME)
    , m_sfxVolume(DEFAULT_SFX_VOLUME)
    , m_audioOffsetMs(DEFAULT_AUDIO_OFFSET_MS)
    , m_primaryKey(DEFAULT_PRIMARY_KEY)
    , m_secondaryKey(DEFAULT_SECONDARY_KEY)
    , m_fullscreen(DEFAULT_FULLSCREEN)
    , m_windowWidth(1280)
    , m_windowHeight(720)
    , m_bgDimPercent(DEFAULT_BG_DIM_PERCENT)
    , m_bgBlurRadius(DEFAULT_BG_BLUR_RADIUS)
    , m_bgDesatPercent(DEFAULT_BG_DESAT_PERCENT)
    , m_bgVignettePercent(DEFAULT_BG_VIGNETTE_PERCENT)
    , m_editorHitsoundsEnabled(true)
    , m_hitAnimationsEnabled(DEFAULT_HIT_ANIMATIONS_ENABLED)
{
    QString appDir = appDataDir();
    m_configPath = appDir + QDir::separator() + QStringLiteral("settings.ini");
    loadSettings();
}

QString SettingsManager::appDataDir()
{
    const QString envRoot = qEnvironmentVariable("BEATKEY_ROOT");
    if (!envRoot.isEmpty()) {
        return envRoot;
    }
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString dirName = QFileInfo(appDir).fileName();
    if (dirName.compare(QStringLiteral("bin"), Qt::CaseInsensitive) == 0
        || dirName.compare(QStringLiteral("runtime"), Qt::CaseInsensitive) == 0) {
        return QFileInfo(appDir).absolutePath();
    }
    return appDir;
}

QString SettingsManager::configFilePath() const
{
    return m_configPath;
}

static int readBoundedInt(QSettings &settings, const QString &key,
                          int defaultVal, int minVal, int maxVal, bool &wasFixed)
{
    if (!settings.contains(key)) {
        wasFixed = true;
        return defaultVal;
    }
    bool ok = false;
    int val = settings.value(key).toInt(&ok);
    if (!ok) {
        wasFixed = true;
        return defaultVal;
    }
    int clamped = std::clamp(val, minVal, maxVal);
    if (clamped != val) {
        wasFixed = true;
    }
    return clamped;
}

static bool isValidGameplayKey(Qt::Key key)
{
    return key != Qt::Key_unknown && key != static_cast<Qt::Key>(0) && key != Qt::Key_Escape;
}

void SettingsManager::loadSettings()
{
    if (!QFile::exists(m_configPath)) {
        qDebug() << "[SettingsManager] Config file not found, creating default at" << m_configPath;
        if (m_userSecretKey.isEmpty() || !isValidUuid(m_userSecretKey)) {
            m_userSecretKey = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
        }
        saveSettings();
        return;
    }

    QSettings settings(m_configPath, QSettings::IniFormat);
    bool needsSave = false;

    // Player
    QString rawNick = settings.value(QStringLiteral("Player/Nickname"), DEFAULT_NICKNAME).toString();
    m_nickname = sanitizeNickname(rawNick);
    if (!settings.contains(QStringLiteral("Player/Nickname")) || m_nickname != rawNick.trimmed()) {
        needsSave = true;
    }

    m_userSecretKey = settings.value(QStringLiteral("Player/SecretKey")).toString().trimmed();
    if (m_userSecretKey.isEmpty() || !isValidUuid(m_userSecretKey)) {
        m_userSecretKey = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
        needsSave = true;
    }

    // Audio
    m_masterVolume = readBoundedInt(settings, QStringLiteral("Audio/MasterVolume"), DEFAULT_MASTER_VOLUME, 0, 100, needsSave);
    m_musicVolume = readBoundedInt(settings, QStringLiteral("Audio/MusicVolume"), DEFAULT_MUSIC_VOLUME, 0, 100, needsSave);
    m_sfxVolume = readBoundedInt(settings, QStringLiteral("Audio/SfxVolume"), DEFAULT_SFX_VOLUME, 0, 100, needsSave);
    m_audioOffsetMs = readBoundedInt(settings, QStringLiteral("Audio/AudioOffsetMs"), DEFAULT_AUDIO_OFFSET_MS,
                                     MIN_AUDIO_OFFSET_MS, MAX_AUDIO_OFFSET_MS, needsSave);

    // Controls
    QString primStr = settings.value(QStringLiteral("Controls/PrimaryKey"), QStringLiteral("D")).toString();
    QString secStr = settings.value(QStringLiteral("Controls/SecondaryKey"), QStringLiteral("K")).toString();
    m_primaryKey = stringToKey(primStr);
    m_secondaryKey = stringToKey(secStr);
    if (!isValidGameplayKey(m_primaryKey)) {
        m_primaryKey = DEFAULT_PRIMARY_KEY;
        needsSave = true;
    }
    if (!isValidGameplayKey(m_secondaryKey)) {
        m_secondaryKey = DEFAULT_SECONDARY_KEY;
        needsSave = true;
    }
    if (m_primaryKey == m_secondaryKey) {
        m_secondaryKey = (m_primaryKey == DEFAULT_SECONDARY_KEY) ? DEFAULT_PRIMARY_KEY : DEFAULT_SECONDARY_KEY;
        needsSave = true;
    }

    // Video
    m_fullscreen = settings.value(QStringLiteral("Video/Fullscreen"), DEFAULT_FULLSCREEN).toBool();
    m_windowWidth = readBoundedInt(settings, QStringLiteral("Video/WindowWidth"), 1280, MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH, needsSave);
    m_windowHeight = readBoundedInt(settings, QStringLiteral("Video/WindowHeight"), 720, MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT, needsSave);

    // Graphics Background Display
    m_bgDimPercent = readBoundedInt(settings, QStringLiteral("Graphics/BgDim"), DEFAULT_BG_DIM_PERCENT, 0, 100, needsSave);
    m_bgBlurRadius = readBoundedInt(settings, QStringLiteral("Graphics/BgBlur"), DEFAULT_BG_BLUR_RADIUS, 0, 20, needsSave);
    m_bgDesatPercent = readBoundedInt(settings, QStringLiteral("Graphics/BgDesat"), DEFAULT_BG_DESAT_PERCENT, 0, 100, needsSave);
    m_bgVignettePercent = readBoundedInt(settings, QStringLiteral("Graphics/BgVignette"), DEFAULT_BG_VIGNETTE_PERCENT, 0, 100, needsSave);

    // Editor Settings
    m_editorHitsoundsEnabled = settings.value(QStringLiteral("Editor/HitsoundsEnabled"), true).toBool();
    m_hitAnimationsEnabled = settings.value(QStringLiteral("Graphics/HitAnimationsEnabled"), DEFAULT_HIT_ANIMATIONS_ENABLED).toBool();

    if (needsSave) {
        saveSettings();
    }

    qDebug() << "[SettingsManager] Loaded config from" << m_configPath
             << "| Nickname:" << m_nickname
             << "| PrimaryKey:" << keyToString(m_primaryKey)
             << "| SecondaryKey:" << keyToString(m_secondaryKey)
             << "| Offset:" << m_audioOffsetMs << "ms";
}

void SettingsManager::saveSettings()
{
    QSettings settings(m_configPath, QSettings::IniFormat);

    settings.setValue(QStringLiteral("Player/Nickname"), m_nickname);
    settings.setValue(QStringLiteral("Player/SecretKey"), m_userSecretKey);

    settings.setValue(QStringLiteral("Audio/MasterVolume"), m_masterVolume);
    settings.setValue(QStringLiteral("Audio/MusicVolume"), m_musicVolume);
    settings.setValue(QStringLiteral("Audio/SfxVolume"), m_sfxVolume);
    settings.setValue(QStringLiteral("Audio/AudioOffsetMs"), m_audioOffsetMs);

    settings.setValue(QStringLiteral("Controls/PrimaryKey"), keyToString(m_primaryKey));
    settings.setValue(QStringLiteral("Controls/SecondaryKey"), keyToString(m_secondaryKey));

    settings.setValue(QStringLiteral("Video/Fullscreen"), m_fullscreen);
    settings.setValue(QStringLiteral("Video/WindowWidth"), m_windowWidth);
    settings.setValue(QStringLiteral("Video/WindowHeight"), m_windowHeight);

    settings.setValue(QStringLiteral("Graphics/BgDim"), m_bgDimPercent);
    settings.setValue(QStringLiteral("Graphics/BgBlur"), m_bgBlurRadius);
    settings.setValue(QStringLiteral("Graphics/BgDesat"), m_bgDesatPercent);
    settings.setValue(QStringLiteral("Graphics/BgVignette"), m_bgVignettePercent);
    settings.setValue(QStringLiteral("Graphics/HitAnimationsEnabled"), m_hitAnimationsEnabled);
    settings.setValue(QStringLiteral("Editor/HitsoundsEnabled"), m_editorHitsoundsEnabled);

    settings.sync();
    qDebug() << "[SettingsManager] Settings successfully saved to" << m_configPath;
    emit settingsSaved();
}

void SettingsManager::resetToDefaults()
{
    m_nickname = DEFAULT_NICKNAME;
    m_masterVolume = DEFAULT_MASTER_VOLUME;
    m_musicVolume = DEFAULT_MUSIC_VOLUME;
    m_sfxVolume = DEFAULT_SFX_VOLUME;
    m_audioOffsetMs = DEFAULT_AUDIO_OFFSET_MS;
    m_primaryKey = DEFAULT_PRIMARY_KEY;
    m_secondaryKey = DEFAULT_SECONDARY_KEY;
    m_fullscreen = DEFAULT_FULLSCREEN;
    m_windowWidth = 1280;
    m_windowHeight = 720;
    m_bgDimPercent = DEFAULT_BG_DIM_PERCENT;
    m_bgBlurRadius = DEFAULT_BG_BLUR_RADIUS;
    m_bgDesatPercent = DEFAULT_BG_DESAT_PERCENT;
    m_bgVignettePercent = DEFAULT_BG_VIGNETTE_PERCENT;
    m_editorHitsoundsEnabled = true;
    m_hitAnimationsEnabled = DEFAULT_HIT_ANIMATIONS_ENABLED;

    saveSettings();

    emit nicknameChanged(m_nickname);
    emit masterVolumeChanged(m_masterVolume);
    emit musicVolumeChanged(m_musicVolume);
    emit sfxVolumeChanged(m_sfxVolume);
    emit audioOffsetChanged(m_audioOffsetMs);
    emit bgDimPercentChanged(m_bgDimPercent);
    emit bgBlurRadiusChanged(m_bgBlurRadius);
    emit bgDesatPercentChanged(m_bgDesatPercent);
    emit bgVignettePercentChanged(m_bgVignettePercent);
    emit editorHitsoundsEnabledChanged(m_editorHitsoundsEnabled);
    emit hitAnimationsEnabledChanged(m_hitAnimationsEnabled);
    emit keyBindingsChanged(m_primaryKey, m_secondaryKey);
    emit fullscreenChanged(m_fullscreen);
    emit settingsReset();
}

QString SettingsManager::sanitizeNickname(const QString &nick)
{
    QString clean;
    clean.reserve(nick.size());
    for (const QChar &ch : nick) {
        if (!ch.isPrint() || ch.category() == QChar::Other_Control || ch.category() == QChar::Other_Format) {
            continue;
        }
        clean.append(ch);
    }
    clean = clean.trimmed();
    if (clean.length() > MAX_NICKNAME_LENGTH) {
        clean = clean.left(MAX_NICKNAME_LENGTH).trimmed();
    }
    if (clean.length() < MIN_NICKNAME_LENGTH) {
        return DEFAULT_NICKNAME;
    }
    return clean;
}

// Getters & Setters
QString SettingsManager::nickname() const { return m_nickname; }
void SettingsManager::setNickname(const QString &nick)
{
    if (nick.trimmed().length() < MIN_NICKNAME_LENGTH) {
        return;
    }
    QString clean = sanitizeNickname(nick);
    if (m_nickname != clean) {
        m_nickname = clean;
        emit nicknameChanged(m_nickname);
    }
}

QString SettingsManager::userSecretKey() const
{
    return m_userSecretKey;
}

bool SettingsManager::isValidUuid(const QString &key)
{
    QString clean = key.trimmed();
    if (clean.startsWith('{') && clean.endsWith('}')) {
        clean = clean.mid(1, clean.length() - 2);
    }
    QUuid u = QUuid::fromString(clean);
    return !u.isNull();
}

bool SettingsManager::setUserSecretKey(const QString &key)
{
    QString clean = key.trimmed();
    if (clean.startsWith('{') && clean.endsWith('}')) {
        clean = clean.mid(1, clean.length() - 2);
    }
    if (!isValidUuid(clean)) {
        return false;
    }
    QUuid u = QUuid::fromString(clean);
    clean = u.toString(QUuid::WithoutBraces).toLower();
    if (m_userSecretKey != clean) {
        m_userSecretKey = clean;
        saveSettings();
        emit userSecretKeyChanged(m_userSecretKey);
    }
    return true;
}

QString SettingsManager::userId() const
{
    QByteArray hash = QCryptographicHash::hash(m_userSecretKey.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QString::fromLatin1(hash.left(20));
}

void SettingsManager::regenerateSecretKey()
{
    m_userSecretKey = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
    saveSettings();
    emit userSecretKeyChanged(m_userSecretKey);
}

bool SettingsManager::ensureUserSecretKey()
{
    bool needsNewKey = m_userSecretKey.isEmpty() || !isValidUuid(m_userSecretKey);
    if (!QFile::exists(m_configPath)) {
        needsNewKey = true;
    } else {
        QSettings settings(m_configPath, QSettings::IniFormat);
        QString diskKey = settings.value(QStringLiteral("Player/SecretKey")).toString().trimmed();
        if (diskKey.isEmpty() || !isValidUuid(diskKey)) {
            needsNewKey = true;
        }
    }

    if (needsNewKey) {
        m_userSecretKey = QUuid::createUuid().toString(QUuid::WithoutBraces).toLower();
        saveSettings();
        emit userSecretKeyChanged(m_userSecretKey);
        return true;
    }
    return false;
}

int SettingsManager::masterVolume() const { return m_masterVolume; }
void SettingsManager::setMasterVolume(int volume)
{
    int val = std::clamp(volume, 0, 100);
    if (m_masterVolume != val) {
        m_masterVolume = val;
        emit masterVolumeChanged(m_masterVolume);
    }
}

int SettingsManager::musicVolume() const { return m_musicVolume; }
void SettingsManager::setMusicVolume(int volume)
{
    int val = std::clamp(volume, 0, 100);
    if (m_musicVolume != val) {
        m_musicVolume = val;
        emit musicVolumeChanged(m_musicVolume);
    }
}

int SettingsManager::sfxVolume() const { return m_sfxVolume; }
void SettingsManager::setSfxVolume(int volume)
{
    int val = std::clamp(volume, 0, 100);
    if (m_sfxVolume != val) {
        m_sfxVolume = val;
        emit sfxVolumeChanged(m_sfxVolume);
    }
}

float SettingsManager::effectiveMusicVolume() const
{
    float master = m_masterVolume / 100.0f;
    float music = m_musicVolume / 100.0f;
    return std::clamp(master * music, 0.0f, 1.0f);
}

float SettingsManager::effectiveSfxVolume() const
{
    float master = m_masterVolume / 100.0f;
    float sfx = m_sfxVolume / 100.0f;
    return std::clamp(master * sfx, 0.0f, 1.0f);
}

int SettingsManager::audioOffsetMs() const { return m_audioOffsetMs; }
void SettingsManager::setAudioOffsetMs(int offsetMs)
{
    int val = std::clamp(offsetMs, MIN_AUDIO_OFFSET_MS, MAX_AUDIO_OFFSET_MS);
    if (m_audioOffsetMs != val) {
        m_audioOffsetMs = val;
        emit audioOffsetChanged(m_audioOffsetMs);
    }
}

Qt::Key SettingsManager::primaryKey() const { return m_primaryKey; }
void SettingsManager::setPrimaryKey(Qt::Key key)
{
    if (m_primaryKey != key) {
        m_primaryKey = key;
        emit keyBindingsChanged(m_primaryKey, m_secondaryKey);
    }
}

Qt::Key SettingsManager::secondaryKey() const { return m_secondaryKey; }
void SettingsManager::setSecondaryKey(Qt::Key key)
{
    if (m_secondaryKey != key) {
        m_secondaryKey = key;
        emit keyBindingsChanged(m_primaryKey, m_secondaryKey);
    }
}

bool SettingsManager::isFullscreen() const { return m_fullscreen; }
void SettingsManager::setFullscreen(bool fullscreen)
{
    if (m_fullscreen != fullscreen) {
        m_fullscreen = fullscreen;
        emit fullscreenChanged(m_fullscreen);
    }
}

int SettingsManager::windowWidth() const { return m_windowWidth; }
int SettingsManager::windowHeight() const { return m_windowHeight; }
void SettingsManager::setWindowResolution(int width, int height)
{
    m_windowWidth = std::clamp(width, MIN_WINDOW_WIDTH, MAX_WINDOW_WIDTH);
    m_windowHeight = std::clamp(height, MIN_WINDOW_HEIGHT, MAX_WINDOW_HEIGHT);
}

QString SettingsManager::keyToString(Qt::Key key)
{
    if (key == Qt::Key_Space) return QStringLiteral("Space");
    if (key == Qt::Key_Shift) return QStringLiteral("Shift");
    if (key == Qt::Key_Control) return QStringLiteral("Ctrl");
    if (key == Qt::Key_Alt) return QStringLiteral("Alt");
    if (key == Qt::Key_Return || key == Qt::Key_Enter) return QStringLiteral("Enter");

    QKeySequence seq(key);
    QString str = seq.toString(QKeySequence::NativeText);
    if (str.isEmpty()) {
        return QString::number(static_cast<int>(key));
    }
    return str;
}

Qt::Key SettingsManager::stringToKey(const QString &str)
{
    QString trimmed = str.trimmed();
    if (trimmed.compare(QStringLiteral("Space"), Qt::CaseInsensitive) == 0) return Qt::Key_Space;
    if (trimmed.compare(QStringLiteral("Shift"), Qt::CaseInsensitive) == 0) return Qt::Key_Shift;
    if (trimmed.compare(QStringLiteral("Ctrl"), Qt::CaseInsensitive) == 0) return Qt::Key_Control;
    if (trimmed.compare(QStringLiteral("Alt"), Qt::CaseInsensitive) == 0) return Qt::Key_Alt;
    if (trimmed.compare(QStringLiteral("Enter"), Qt::CaseInsensitive) == 0) return Qt::Key_Return;

    QKeySequence seq(trimmed);
    if (!seq.isEmpty()) {
        return static_cast<Qt::Key>(seq[0].toCombined());
    }

    bool ok = false;
    int code = trimmed.toInt(&ok);
    if (ok) return static_cast<Qt::Key>(code);

    return Qt::Key_unknown;
}

Qt::Key SettingsManager::normalizeKey(const QKeyEvent *event)
{
    if (!event) {
        return Qt::Key_unknown;
    }

    // 1. Аппаратный код клавиши (Windows Virtual Key Code) не зависит от раскладки
    quint32 vk = event->nativeVirtualKey();
    if (vk >= 0x41 && vk <= 0x5A) { // 'A' .. 'Z'
        return static_cast<Qt::Key>(vk);
    }
    if (vk >= 0x30 && vk <= 0x39) { // '0' .. '9'
        return static_cast<Qt::Key>(vk);
    }
    if (vk == 0x20) { // VK_SPACE
        return Qt::Key_Space;
    }
    if (vk == 0x1B) { // VK_ESCAPE
        return Qt::Key_Escape;
    }
    if (vk == 0x0D) { // VK_RETURN
        return Qt::Key_Return;
    }
    if (vk == 0x08) { // VK_BACK
        return Qt::Key_Backspace;
    }
    if (vk == 0x2E) { // VK_DELETE
        return Qt::Key_Delete;
    }
    if (vk == 0x25) { // VK_LEFT
        return Qt::Key_Left;
    }
    if (vk == 0x26) { // VK_UP
        return Qt::Key_Up;
    }
    if (vk == 0x27) { // VK_RIGHT
        return Qt::Key_Right;
    }
    if (vk == 0x28) { // VK_DOWN
        return Qt::Key_Down;
    }

    // 2. Таблица прямого сопоставления кириллических символов стандартной клавиатуры
    int k = event->key();
    QString text = event->text();
    QChar ch = text.isEmpty() ? QChar(static_cast<ushort>(k)) : text.at(0);

    static const QHash<QChar, Qt::Key> cyrillicMap = {
        {QChar(u'й'), Qt::Key_Q}, {QChar(u'Й'), Qt::Key_Q},
        {QChar(u'ц'), Qt::Key_W}, {QChar(u'Ц'), Qt::Key_W},
        {QChar(u'у'), Qt::Key_E}, {QChar(u'У'), Qt::Key_E},
        {QChar(u'к'), Qt::Key_R}, {QChar(u'К'), Qt::Key_R},
        {QChar(u'е'), Qt::Key_T}, {QChar(u'Е'), Qt::Key_T},
        {QChar(u'н'), Qt::Key_Y}, {QChar(u'Н'), Qt::Key_Y},
        {QChar(u'г'), Qt::Key_U}, {QChar(u'Г'), Qt::Key_U},
        {QChar(u'ш'), Qt::Key_I}, {QChar(u'Ш'), Qt::Key_I},
        {QChar(u'щ'), Qt::Key_O}, {QChar(u'Щ'), Qt::Key_O},
        {QChar(u'з'), Qt::Key_P}, {QChar(u'З'), Qt::Key_P},
        {QChar(u'х'), Qt::Key_BracketLeft}, {QChar(u'Х'), Qt::Key_BracketLeft},
        {QChar(u'ъ'), Qt::Key_BracketRight}, {QChar(u'Ъ'), Qt::Key_BracketRight},
        {QChar(u'ф'), Qt::Key_A}, {QChar(u'Ф'), Qt::Key_A},
        {QChar(u'ы'), Qt::Key_S}, {QChar(u'Ы'), Qt::Key_S},
        {QChar(u'в'), Qt::Key_D}, {QChar(u'В'), Qt::Key_D},
        {QChar(u'а'), Qt::Key_F}, {QChar(u'А'), Qt::Key_F},
        {QChar(u'п'), Qt::Key_G}, {QChar(u'П'), Qt::Key_G},
        {QChar(u'р'), Qt::Key_H}, {QChar(u'Р'), Qt::Key_H},
        {QChar(u'о'), Qt::Key_J}, {QChar(u'О'), Qt::Key_J},
        {QChar(u'л'), Qt::Key_K}, {QChar(u'Л'), Qt::Key_K},
        {QChar(u'д'), Qt::Key_L}, {QChar(u'Д'), Qt::Key_L},
        {QChar(u'ж'), Qt::Key_Semicolon}, {QChar(u'Ж'), Qt::Key_Semicolon},
        {QChar(u'э'), Qt::Key_Apostrophe}, {QChar(u'Э'), Qt::Key_Apostrophe},
        {QChar(u'я'), Qt::Key_Z}, {QChar(u'Я'), Qt::Key_Z},
        {QChar(u'ч'), Qt::Key_X}, {QChar(u'Ч'), Qt::Key_X},
        {QChar(u'с'), Qt::Key_C}, {QChar(u'С'), Qt::Key_C},
        {QChar(u'м'), Qt::Key_V}, {QChar(u'М'), Qt::Key_V},
        {QChar(u'и'), Qt::Key_B}, {QChar(u'И'), Qt::Key_B},
        {QChar(u'т'), Qt::Key_N}, {QChar(u'Т'), Qt::Key_N},
        {QChar(u'ь'), Qt::Key_M}, {QChar(u'Ь'), Qt::Key_M},
        {QChar(u'б'), Qt::Key_Comma}, {QChar(u'Б'), Qt::Key_Comma},
        {QChar(u'ю'), Qt::Key_Period}, {QChar(u'Ю'), Qt::Key_Period},
        {QChar(u'ё'), Qt::Key_QuoteLeft}, {QChar(u'Ё'), Qt::Key_QuoteLeft}
    };

    if (cyrillicMap.contains(ch)) {
        return cyrillicMap.value(ch);
    }

    // 3. Стандартная клавиша Qt
    return static_cast<Qt::Key>(k);
}

bool SettingsManager::isKeyMatching(const QKeyEvent *event, Qt::Key expectedKey)
{
    if (!event) {
        return false;
    }
    if (normalizeKey(event) == expectedKey) {
        return true;
    }
    if (static_cast<Qt::Key>(event->key()) == expectedKey) {
        return true;
    }
    return false;
}

int SettingsManager::bgDimPercent() const
{
    return m_bgDimPercent;
}

void SettingsManager::setBgDimPercent(int percent)
{
    percent = std::clamp(percent, 0, 100);
    if (m_bgDimPercent != percent) {
        m_bgDimPercent = percent;
        emit bgDimPercentChanged(m_bgDimPercent);
    }
}

int SettingsManager::bgBlurRadius() const
{
    return m_bgBlurRadius;
}

void SettingsManager::setBgBlurRadius(int radius)
{
    radius = std::clamp(radius, 0, 20);
    if (m_bgBlurRadius != radius) {
        m_bgBlurRadius = radius;
        emit bgBlurRadiusChanged(m_bgBlurRadius);
    }
}

int SettingsManager::bgDesatPercent() const
{
    return m_bgDesatPercent;
}

void SettingsManager::setBgDesatPercent(int percent)
{
    percent = std::clamp(percent, 0, 100);
    if (m_bgDesatPercent != percent) {
        m_bgDesatPercent = percent;
        emit bgDesatPercentChanged(m_bgDesatPercent);
    }
}

int SettingsManager::bgVignettePercent() const
{
    return m_bgVignettePercent;
}

void SettingsManager::setBgVignettePercent(int percent)
{
    percent = std::clamp(percent, 0, 100);
    if (m_bgVignettePercent != percent) {
        m_bgVignettePercent = percent;
        emit bgVignettePercentChanged(m_bgVignettePercent);
    }
}

bool SettingsManager::editorHitsoundsEnabled() const
{
    return m_editorHitsoundsEnabled;
}

void SettingsManager::setEditorHitsoundsEnabled(bool enabled)
{
    if (m_editorHitsoundsEnabled != enabled) {
        m_editorHitsoundsEnabled = enabled;
        saveSettings();
        emit editorHitsoundsEnabledChanged(m_editorHitsoundsEnabled);
    }
}

bool SettingsManager::hitAnimationsEnabled() const
{
    return m_hitAnimationsEnabled;
}

void SettingsManager::setHitAnimationsEnabled(bool enabled)
{
    if (m_hitAnimationsEnabled != enabled) {
        m_hitAnimationsEnabled = enabled;
        saveSettings();
        emit hitAnimationsEnabledChanged(m_hitAnimationsEnabled);
    }
}
