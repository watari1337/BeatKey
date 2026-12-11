#include "calibrationdialog.h"
#include "settingsmanager.h"
#include "audiomanager.h"
#include "savepromptdialog.h"
#include "theme.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QGraphicsDropShadowEffect>
#include <QRandomGenerator>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QShowEvent>
#include <QLineEdit>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <cmath>
#include <algorithm>
#include <functional>
#include <limits>

#pragma pack(push, 1)
struct WavPcmHeader {
    char riff[4] = {'R', 'I', 'F', 'F'};
    quint32 chunkSize = 0;
    char wave[4] = {'W', 'A', 'V', 'E'};
    char fmt[4] = {'f', 'm', 't', ' '};
    quint32 subchunk1Size = 16;
    quint16 audioFormat = 1; // PCM
    quint16 numChannels = 1; // Mono
    quint32 sampleRate = 44100;
    quint32 byteRate = 44100 * 2;
    quint16 blockAlign = 2;
    quint16 bitsPerSample = 16;
    char data[4] = {'d', 'a', 't', 'a'};
    quint32 subchunk2Size = 0;
};
#pragma pack(pop)

// ============================================================================
// CalibrationSquareWidget Implementation
// Отрисовывается прямо внутри контейнера диалога, исключая проблемы перекрытия слоев
// ============================================================================
class CalibrationSquareWidget : public QWidget
{
public:
    explicit CalibrationSquareWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedHeight(182);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
    }

    void setState(qreal flashRatio, int currentBeatIdx, bool hasTapMarker, int lastTapDeltaMs, qreal tapMarkerOpacity, qreal maxScaleMs)
    {
        m_flashRatio = flashRatio;
        m_currentBeatIdx = currentBeatIdx;
        m_hasTapMarker = hasTapMarker;
        m_lastTapDeltaMs = lastTapDeltaMs;
        m_tapMarkerOpacity = tapMarkerOpacity;
        m_maxScaleMs = qMax(60.0, maxScaleMs);
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QPointF center(width() / 2.0, 56.0);
        const qreal boxSize = 90.0;
        const QRectF boxRect(center.x() - boxSize / 2.0, center.y() - boxSize / 2.0, boxSize, boxSize);

        // Чередование цвета битов: 1-й (индекс 0) синий, 2-й (индекс 1) оранжевый, и т.д.
        const bool isOrangeBeat = (m_currentBeatIdx % 2 == 1);
        const QColor beatAccent = isOrangeBeat ? Theme::Colors::BeatOrange : Theme::Colors::BeatBlue;
        const QColor restBg = Theme::Colors::SquareRestBg;

        int r = static_cast<int>(restBg.red()   + (beatAccent.red()   - restBg.red())   * m_flashRatio);
        int g = static_cast<int>(restBg.green() + (beatAccent.green() - restBg.green()) * m_flashRatio);
        int b = static_cast<int>(restBg.blue()  + (beatAccent.blue()  - restBg.blue())  * m_flashRatio);
        QColor fillColor(r, g, b);

        // Свечение при вспышке в цвет текущего бита
        if (m_flashRatio > 0.05) {
            QColor glowColor(beatAccent.red(), beatAccent.green(), beatAccent.blue(),
                             static_cast<int>(135 * m_flashRatio));
            painter.setPen(Qt::NoPen);
            painter.setBrush(glowColor);
            painter.drawRoundedRect(boxRect.adjusted(-8, -8, 8, 8), 16, 16);
        }

        QColor borderColor = (m_flashRatio > 0.1)
            ? Theme::Colors::TextPrimary
            : Theme::Colors::SquareRestBorder;
        painter.setPen(QPen(borderColor, 2.5));
        painter.setBrush(fillColor);
        painter.drawRoundedRect(boxRect, 12, 12);

        // Ромбик в центре квадрата
        QPolygonF diamond;
        diamond << QPointF(center.x(), center.y() - 14)
                << QPointF(center.x() + 14, center.y())
                << QPointF(center.x(), center.y() + 14)
                << QPointF(center.x() - 14, center.y());
        painter.setPen(Qt::NoPen);
        painter.setBrush(m_flashRatio > 0.1 ? Theme::Colors::TextPrimary : Theme::Colors::SquareRestDiamond);
        painter.drawPolygon(diamond);

        // Индикаторы 4 долей бита под квадратом (чередуются: синий, оранжевый, синий, оранжевый)
        qreal dotY = boxRect.bottom() + 16;
        for (int i = 0; i < 4; ++i) {
            qreal dotX = center.x() - 36 + i * 24;
            bool isActive = (i == m_currentBeatIdx);
            const QColor dotColor = (i % 2 == 1) ? Theme::Colors::BeatOrange : Theme::Colors::BeatBlue;
            painter.setPen(Qt::NoPen);
            painter.setBrush(isActive ? dotColor : Theme::Colors::DotInactiveBg);
            painter.drawEllipse(QPointF(dotX, dotY), isActive ? 5.0 : 3.5, isActive ? 5.0 : 3.5);
        }

        // Шкала отклонения нажатия от бита на экране (Раньше <-> Позже)
        const qreal barWidth = 240.0;
        const qreal barHeight = 6.0;
        const qreal barLeft = center.x() - barWidth / 2.0;
        const qreal barY = dotY + 26.0;
        QRectF barRect(barLeft, barY - barHeight / 2.0, barWidth, barHeight);

        painter.setPen(QPen(QColor(107, 64, 176, 140), 1.0));
        painter.setBrush(QColor(34, 22, 59, 210));
        painter.drawRoundedRect(barRect, 3.0, 3.0);

        // Центральная зона точного совпадения (+-15 мс)
        const qreal maxScaleMs = m_maxScaleMs;
        qreal syncHalfW = (15.0 / maxScaleMs) * (barWidth / 2.0);
        QRectF syncZone(center.x() - syncHalfW, barRect.top() + 0.5, syncHalfW * 2.0, barHeight - 1.0);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(46, 204, 113, 90));
        painter.drawRect(syncZone);

        // Центральная отсечка "0"
        painter.setPen(QPen(QColor(187, 154, 247, 190), 1.5));
        painter.drawLine(QPointF(center.x(), barY - 7.0), QPointF(center.x(), barY + 7.0));

        // Подписи "Раньше" и "Позже" по бокам шкалы
        QFont labelFont(QStringLiteral("Segoe UI"), 9);
        painter.setFont(labelFont);
        painter.setPen(QColor(150, 142, 176));
        painter.drawText(QRectF(barLeft - 74.0, barY - 10.0, 66.0, 20.0),
                         Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("Раньше"));
        painter.drawText(QRectF(barLeft + barWidth + 8.0, barY - 10.0, 66.0, 20.0),
                         Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("Позже"));

        // Маркер последнего удара пользователя относительно экрана
        if (m_hasTapMarker && m_tapMarkerOpacity > 0.01) {
            qreal clampedMs = qBound(-maxScaleMs, static_cast<qreal>(m_lastTapDeltaMs), maxScaleMs);
            qreal markerX = center.x() + (clampedMs / maxScaleMs) * (barWidth / 2.0);
            int alpha = static_cast<int>(255.0 * qBound(0.0, m_tapMarkerOpacity, 1.0));

            QColor markerColor = (qAbs(m_lastTapDeltaMs) <= 15)
                ? QColor(46, 204, 113, alpha)
                : (qAbs(m_lastTapDeltaMs) <= 75 ? QColor(0, 229, 255, alpha) : QColor(255, 170, 0, alpha));

            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(markerColor.red(), markerColor.green(), markerColor.blue(), alpha / 3));
            painter.drawEllipse(QPointF(markerX, barY), 9.0, 9.0);

            painter.setPen(QPen(QColor(255, 255, 255, alpha), 1.5));
            painter.setBrush(markerColor);
            painter.drawRoundedRect(QRectF(markerX - 3.5, barY - 8.5, 7.0, 17.0), 3.0, 3.0);
        }
    }

private:
    qreal m_flashRatio = 0.0;
    int m_currentBeatIdx = 0;
    bool m_hasTapMarker = false;
    int m_lastTapDeltaMs = 0;
    qreal m_tapMarkerOpacity = 0.0;
    qreal m_maxScaleMs = 220.0;
};

// ============================================================================
// CalibrationTapButton Implementation
// Реагирует мгновенно на нажатие (без задержки отпускания и без проглатывания двойного клика)
// ============================================================================
class CalibrationTapButton : public QPushButton
{
public:
    explicit CalibrationTapButton(const QString &text, QWidget *parent = nullptr)
        : QPushButton(text, parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setAutoDefault(false);
        setDefault(false);
        setCursor(Qt::PointingHandCursor);
    }

    std::function<void()> onTapPressed;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setDown(true);
            if (onTapPressed) {
                onTapPressed();
            }
            event->accept();
            return;
        }
        QPushButton::mousePressEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setDown(true);
            if (onTapPressed) {
                onTapPressed();
            }
            event->accept();
            return;
        }
        QPushButton::mouseDoubleClickEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            setDown(false);
            event->accept();
            return;
        }
        QPushButton::mouseReleaseEvent(event);
    }
};

// ============================================================================
// CalibrationResetButton: компактная кнопка с векторной иконкой сброса BPM
// ============================================================================
class CalibrationResetButton : public QPushButton
{
public:
    explicit CalibrationResetButton(QWidget *parent = nullptr)
        : QPushButton(parent)
    {
        setFocusPolicy(Qt::NoFocus);
        setAutoDefault(false);
        setDefault(false);
        setCursor(Qt::PointingHandCursor);
        setFixedSize(34, 34);
        setStyleSheet(Theme::calibrationSmallButtonStyle());
        setToolTip(QStringLiteral("Сбросить темп по умолчанию (120 BPM)"));
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        QColor iconColor = isEnabled()
            ? Theme::Colors::AccentPurpleLight
            : Theme::Colors::TextSubtle;
        if (isEnabled() && underMouse()) {
            iconColor = Theme::Colors::TextPrimary;
        }

        const QPointF c = QRectF(rect()).center();
        const qreal r = 6.8;
        const QRectF arcRect(c.x() - r, c.y() - r, r * 2.0, r * 2.0);

        painter.setPen(QPen(iconColor, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(Qt::NoBrush);
        painter.drawArc(arcRect, 140 * 16, -275 * 16);

        // Наконечник стрелки сброса у верхней левой отметки (140 deg)
        const qreal rad = 140.0 * (M_PI / 180.0);
        const QPointF tip(c.x() + r * std::cos(rad), c.y() - r * std::sin(rad));
        QPainterPath arrow;
        arrow.moveTo(tip + QPointF(-0.5, -3.5));
        arrow.lineTo(tip);
        arrow.lineTo(tip + QPointF(3.6, 0.2));
        painter.drawPath(arrow);
    }
};

// ============================================================================
// CalibrationDialog Implementation
// ============================================================================

CalibrationDialog::CalibrationDialog(QWidget *parent)
    : QDialog(parent)
    , m_initialOffsetMs(SettingsManager::instance().audioOffsetMs())
    , m_currentOffsetMs(m_initialOffsetMs)
    , m_player(new QMediaPlayer(this))
    , m_audioOutput(new QAudioOutput(this))
    , m_syncTimer(new QTimer(this))
    , m_bpmApplyTimer(new QTimer(this))
    , m_tapFlashTimer(new QTimer(this))
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setModal(true);
    setFocusPolicy(Qt::StrongFocus);

    m_tapFlashTimer->setSingleShot(true);
    connect(m_tapFlashTimer, &QTimer::timeout, this, [this]() {
        if (m_tapBtn) {
            m_tapBtn->setStyleSheet(Theme::calibrationTapButtonStyle());
        }
    });

    m_bpmApplyTimer->setSingleShot(true);
    connect(m_bpmApplyTimer, &QTimer::timeout, this, [this]() {
        if (m_bpmSpinBox) {
            applyBpm(m_bpmSpinBox->value());
        }
    });

    setupUi();

    // Ставим фоновую музыку меню на паузу, чтобы не мешать калибровке
    m_wasMusicPlaying = AudioManager::instance().isMusicPlaying();
    if (m_wasMusicPlaying) {
        AudioManager::instance().pauseMusic();
    }

    // Настройка аудиоплеера
    m_player->setAudioOutput(m_audioOutput);
    m_player->setLoops(QMediaPlayer::Infinite);
    m_audioOutput->setVolume(qBound(0.0f, SettingsManager::instance().effectiveMusicVolume(), 1.0f));

    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 pos) {
        m_lastAudioPos = pos;
        m_audioClock.restart();
        if (pos > 0) {
            m_audioActive = true;
        }
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if ((status == QMediaPlayer::LoadedMedia || status == QMediaPlayer::BufferedMedia) &&
            m_player->playbackState() == QMediaPlayer::PlayingState) {
            m_lastAudioPos = m_player->position();
            m_audioClock.restart();
        }
    });
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        if (state == QMediaPlayer::PlayingState) {
            m_lastAudioPos = m_player->position();
            m_audioClock.restart();
        } else {
            m_audioActive = false;
        }
    });

    startBeatAudio(m_bpm);

    // 60 FPS таймер обновления визуализации
    m_syncTimer->setInterval(16);
    connect(m_syncTimer, &QTimer::timeout, this, &CalibrationDialog::onTick);
    m_syncTimer->start();
}

CalibrationDialog::~CalibrationDialog()
{
    if (m_syncTimer) {
        m_syncTimer->stop();
    }
    if (m_bpmApplyTimer) {
        m_bpmApplyTimer->stop();
    }
    if (m_player) {
        m_player->stop();
        m_player->setSource(QUrl());
    }
    for (const QString &path : m_tempBeatFiles) {
        if (QFile::exists(path)) {
            QFile::remove(path);
        }
    }
    if (m_wasMusicPlaying) {
        AudioManager::instance().resumeMusic();
    }
}

void CalibrationDialog::startBeatAudio(int bpm)
{
    m_audioActive = false;
    m_lastAudioPos = 0;
    m_audioClock.invalidate();

    if (m_player) {
        m_player->stop();
        m_player->setSource(QUrl());
    }

    QString beatPath = generate8BitBeatFile(bpm, ++m_beatFileGeneration);

    // Удаляем предыдущие временные файлы, если они уже отпущены плеером
    for (int i = m_tempBeatFiles.size() - 1; i >= 0; --i) {
        if (QFile::remove(m_tempBeatFiles.at(i))) {
            m_tempBeatFiles.removeAt(i);
        }
    }
    m_tempBeatFiles.append(beatPath);
    m_currentBeatFilePath = beatPath;

    if (m_player && QFile::exists(beatPath)) {
        m_player->setSource(QUrl::fromLocalFile(beatPath));
        m_player->play();
    }
}

int CalibrationDialog::loopBeatCountForBpm(int bpm)
{
    return (bpm < 30) ? 4 : 8;
}

QString CalibrationDialog::generate8BitBeatFile(int bpm, int generation)
{
    QString filePath = QDir::temp().filePath(QStringLiteral("beatkey_calibration_%1.wav").arg(generation));

    const int clampedBpm = qBound(MIN_CALIBRATION_BPM, bpm, MAX_CALIBRATION_BPM);
    const int beatCount = loopBeatCountForBpm(clampedBpm);
    const int sampleRate = 44100;
    const double beatDurSec = 60.0 / static_cast<double>(clampedBpm);
    const double totalDurSec = static_cast<double>(beatCount) * beatDurSec;
    const int totalSamples = qMax(1, qRound(totalDurSec * sampleRate));
    const int dataSize = totalSamples * static_cast<int>(sizeof(qint16));

    QByteArray buffer;
    buffer.resize(sizeof(WavPcmHeader) + dataSize);

    auto *header = reinterpret_cast<WavPcmHeader*>(buffer.data());
    *header = WavPcmHeader{};
    header->chunkSize = static_cast<quint32>(sizeof(WavPcmHeader) - 8 + dataSize);
    header->subchunk2Size = static_cast<quint32>(dataSize);

    auto *samples = reinterpret_cast<qint16*>(buffer.data() + sizeof(WavPcmHeader));

    double phaseKick = 0.0;
    double phaseSnare = 0.0;
    int lastBeat = -1;
    const double kickDur = qMin(0.28, beatDurSec * 0.88);
    const double snareDur = qMin(0.20, beatDurSec * 0.85);
    const double hatPeriod = beatDurSec * 0.5;
    const double hatDur = qMin(0.035, hatPeriod * 0.5);

    for (int i = 0; i < totalSamples; ++i) {
        double t = static_cast<double>(i) / sampleRate;
        int beat = static_cast<int>(std::floor(t / beatDurSec)) % beatCount;
        double tau = t - std::floor(t / beatDurSec) * beatDurSec;

        if (beat != lastBeat) {
            phaseKick = 0.0;
            phaseSnare = 0.0;
            lastBeat = beat;
        }

        double sample = 0.0;

        if (beat % 2 == 0) {
            // Ударные доли (0, 2, 4, 6): плотный 8-битный бочечный бас
            if (tau < kickDur) {
                double freq = 165.0 * std::exp(-19.0 * tau) + 48.0;
                phaseKick += 2.0 * M_PI * freq / sampleRate;
                double wave = (std::sin(phaseKick) > 0.0) ? 1.0 : -1.0;
                double env = std::exp(-10.5 * tau);
                if (tau > kickDur - 0.005) {
                    env *= qMax(0.0, (kickDur - tau) / 0.005);
                }
                sample += wave * env * 0.70;
            }
        } else {
            // Доли 1, 3, 5, 7: 8-битный снейр/щелчок со спадом
            if (tau < snareDur) {
                double noise = QRandomGenerator::global()->generateDouble() * 2.0 - 1.0;
                noise = std::round(noise * 4.0) / 4.0;
                phaseSnare += 2.0 * M_PI * 360.0 / sampleRate;
                double tone = (std::sin(phaseSnare) > 0.0) ? 0.4 : -0.4;
                double env = std::exp(-24.0 * tau);
                if (tau > snareDur - 0.005) {
                    env *= qMax(0.0, (snareDur - tau) / 0.005);
                }
                sample += (noise * 0.65 + tone * 0.35) * env * 0.65;
            }
        }

        // Ритмичный хэт на восьмые доли (синхронизирован с текущим BPM)
        double tauHat = std::fmod(t, hatPeriod);
        if (tauHat < hatDur) {
            double noiseHat = QRandomGenerator::global()->generateDouble() * 2.0 - 1.0;
            double envHat = std::exp(-70.0 * tauHat);
            sample += noiseHat * envHat * 0.18;
        }

        // Мягкое затухание в конце цикла для бесшовного повтора
        if (i >= totalSamples - 44) {
            sample *= static_cast<double>(totalSamples - 1 - i) / 44.0;
        }

        sample = std::clamp(sample, -1.0, 1.0);
        samples[i] = static_cast<qint16>(sample * 29000.0);
    }

    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(buffer);
        file.close();
    }

    return filePath;
}

void CalibrationDialog::setupUi()
{
    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(20, 20, 20, 20);

    auto *container = new QWidget(this);
    container->setObjectName(QStringLiteral("dialogContainer"));
    container->setStyleSheet(Theme::exitDialogContainerStyle());
    container->setFixedSize(530, 600);

    auto *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(28);
    shadow->setColor(QColor(0, 0, 0, 190));
    shadow->setOffset(0, 8);
    container->setGraphicsEffect(shadow);

    auto *innerLayout = new QVBoxLayout(container);
    innerLayout->setContentsMargins(28, 20, 28, 24);
    innerLayout->setSpacing(12);

    // 1. Шапка с заголовком и кнопкой закрытия (✕)
    auto *headerLayout = new QHBoxLayout();
    headerLayout->setContentsMargins(0, 0, 0, 0);

    auto *spacerLeft = new QWidget(container);
    spacerLeft->setFixedSize(28, 28);
    headerLayout->addWidget(spacerLeft);

    auto *titleLabel = new QLabel(QStringLiteral("Автокалибровка задержки"), container);
    titleLabel->setAlignment(Qt::AlignCenter);
    titleLabel->setStyleSheet(Theme::dialogTitleStyle());
    headerLayout->addWidget(titleLabel, 1);

    m_closeBtn = new QPushButton(QStringLiteral("✕"), container);
    m_closeBtn->setFocusPolicy(Qt::NoFocus);
    m_closeBtn->setAutoDefault(false);
    m_closeBtn->setDefault(false);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    m_closeBtn->setFixedSize(28, 28);
    m_closeBtn->setStyleSheet(Theme::dialogCloseButtonStyle());
    connect(m_closeBtn, &QPushButton::clicked, this, &CalibrationDialog::handleCancelOrClose);
    headerLayout->addWidget(m_closeBtn);
    innerLayout->addLayout(headerLayout);

    // Подзаголовок с пояснением
    auto *hintLabel = new QLabel(
        QStringLiteral("Ориентируйтесь на звук и нажимайте кнопку ниже в такт бита.\n"
                       "Экран автоматически подстроится под задержку звука (например, Bluetooth)."),
        container
    );
    hintLabel->setWordWrap(true);
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setStyleSheet(Theme::dialogMessageStyle());
    innerLayout->addWidget(hintLabel);

    // 2. Верхний блок настройки темпа (BPM) без лишних кнопок + иконка сброса
    auto *bpmLayout = new QHBoxLayout();
    bpmLayout->setAlignment(Qt::AlignCenter);
    bpmLayout->setSpacing(10);

    auto *bpmTitle = new QLabel(QStringLiteral("Темп (BPM):"), container);
    bpmTitle->setStyleSheet(Theme::calibrationFeedbackNeutralStyle());
    bpmLayout->addWidget(bpmTitle);

    m_bpmSpinBox = new QSpinBox(container);
    m_bpmSpinBox->setRange(MIN_CALIBRATION_BPM, MAX_CALIBRATION_BPM);
    m_bpmSpinBox->setValue(DEFAULT_CALIBRATION_BPM);
    m_bpmSpinBox->setSingleStep(5);
    m_bpmSpinBox->setButtonSymbols(QAbstractSpinBox::NoButtons);
    m_bpmSpinBox->setKeyboardTracking(false);
    m_bpmSpinBox->setAlignment(Qt::AlignCenter);
    m_bpmSpinBox->setFixedSize(92, 34);
    m_bpmSpinBox->setStyleSheet(Theme::spinBoxStyle());
    m_bpmSpinBox->installEventFilter(this);
    if (auto *edit = m_bpmSpinBox->findChild<QLineEdit*>()) {
        edit->installEventFilter(this);
    }
    connect(m_bpmSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int val) {
        if (m_bpmResetBtn) {
            m_bpmResetBtn->setEnabled(val != DEFAULT_CALIBRATION_BPM);
        }
        if (val != m_bpm) {
            m_bpmApplyTimer->start(100);
        }
    });
    connect(m_bpmSpinBox, &QSpinBox::editingFinished, this, [this]() {
        if (m_bpmSpinBox) {
            if (m_bpmSpinBox->hasFocus()) {
                m_bpmSpinBox->clearFocus();
                setFocus(Qt::OtherFocusReason);
            }
            if (m_bpmApplyTimer->isActive()) {
                m_bpmApplyTimer->stop();
            }
            applyBpm(m_bpmSpinBox->value());
        }
    });
    bpmLayout->addWidget(m_bpmSpinBox);

    m_bpmResetBtn = new CalibrationResetButton(container);
    m_bpmResetBtn->setEnabled(false);
    connect(m_bpmResetBtn, &QPushButton::clicked, this, &CalibrationDialog::resetDefaultBpm);
    bpmLayout->addWidget(m_bpmResetBtn);

    innerLayout->addLayout(bpmLayout);

    auto *bpmSep = new QFrame(container);
    bpmSep->setFrameShape(QFrame::HLine);
    bpmSep->setStyleSheet(Theme::calibrationDividerStyle());
    innerLayout->addWidget(bpmSep);

    // 3. Центральный виджет вспыхивающего квадрата и шкалы попадания
    m_squareWidget = new CalibrationSquareWidget(container);
    innerLayout->addWidget(m_squareWidget);

    // Строка обратной связи: раньше/позже бита на экране
    m_tapFeedbackLabel = new QLabel(
        QStringLiteral("Нажимайте в такт звуку или подправьте стрелками"),
        container
    );
    m_tapFeedbackLabel->setAlignment(Qt::AlignCenter);
    m_tapFeedbackLabel->setFixedHeight(20);
    m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackNeutralStyle());
    innerLayout->addWidget(m_tapFeedbackLabel);

    // 4. Блок ручной регулировки задержки со стрелками
    auto *adjustLayout = new QHBoxLayout();
    adjustLayout->setAlignment(Qt::AlignCenter);
    adjustLayout->setSpacing(8);

    auto makeArrowBtn = [&](const QString &text, int delta) {
        auto *btn = new QPushButton(text, container);
        btn->setFocusPolicy(Qt::NoFocus);
        btn->setAutoDefault(false);
        btn->setDefault(false);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(Theme::secondaryButtonStyle());
        btn->setFixedHeight(36);
        btn->setMinimumWidth(delta > 1 || delta < -1 ? 72 : 54);
        btn->setAutoRepeat(true);
        btn->setAutoRepeatDelay(280);
        btn->setAutoRepeatInterval(75);
        connect(btn, &QPushButton::clicked, this, [this, delta]() {
            adjustOffset(delta);
        });
        return btn;
    };

    adjustLayout->addWidget(makeArrowBtn(QStringLiteral("◄ -5 мс"), -5));
    adjustLayout->addWidget(makeArrowBtn(QStringLiteral("-1"), -1));

    m_offsetValueLabel = new QLabel(container);
    m_offsetValueLabel->setFixedSize(130, 38);
    m_offsetValueLabel->setAlignment(Qt::AlignCenter);
    m_offsetValueLabel->setStyleSheet(Theme::calibrationOffsetValueStyle());
    adjustLayout->addWidget(m_offsetValueLabel);

    adjustLayout->addWidget(makeArrowBtn(QStringLiteral("+1"), 1));
    adjustLayout->addWidget(makeArrowBtn(QStringLiteral("+5 мс ►"), 5));
    innerLayout->addLayout(adjustLayout);

    // 5. Кнопка автоопределения задержки по нажатиям в ритм
    m_tapBtn = new CalibrationTapButton(QStringLiteral("Нажимайте в ритм звука (Пробел / Клик)"), container);
    m_tapBtn->setFixedHeight(44);
    m_tapBtn->setStyleSheet(Theme::calibrationTapButtonStyle());
    m_tapBtn->onTapPressed = [this]() {
        registerBeatTap();
    };
    innerLayout->addWidget(m_tapBtn);

    innerLayout->addStretch(1);

    // 6. Нижние кнопки: Сохранить и выйти, Отмена
    auto *bottomLayout = new QHBoxLayout();
    bottomLayout->setSpacing(14);
    bottomLayout->setAlignment(Qt::AlignCenter);

    m_saveBtn = new QPushButton(QStringLiteral("Сохранить и выйти"), container);
    m_saveBtn->setFocusPolicy(Qt::NoFocus);
    m_saveBtn->setAutoDefault(false);
    m_saveBtn->setDefault(false);
    m_saveBtn->setCursor(Qt::PointingHandCursor);
    m_saveBtn->setStyleSheet(Theme::primaryButtonStyle());
    m_saveBtn->setFixedHeight(40);
    m_saveBtn->setMinimumWidth(160);
    connect(m_saveBtn, &QPushButton::clicked, this, &CalibrationDialog::handleSaveAndExit);
    bottomLayout->addWidget(m_saveBtn);

    m_cancelBtn = new QPushButton(QStringLiteral("Отмена"), container);
    m_cancelBtn->setFocusPolicy(Qt::NoFocus);
    m_cancelBtn->setAutoDefault(false);
    m_cancelBtn->setDefault(false);
    m_cancelBtn->setCursor(Qt::PointingHandCursor);
    m_cancelBtn->setStyleSheet(Theme::secondaryButtonStyle());
    m_cancelBtn->setFixedHeight(40);
    m_cancelBtn->setMinimumWidth(120);
    connect(m_cancelBtn, &QPushButton::clicked, this, &CalibrationDialog::handleCancelOrClose);
    bottomLayout->addWidget(m_cancelBtn);

    innerLayout->addLayout(bottomLayout);
    outerLayout->addWidget(container);

    setOffsetValue(m_currentOffsetMs);
}

void CalibrationDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    setFocus(Qt::OtherFocusReason);
}

void CalibrationDialog::setOffsetValue(int offsetMs)
{
    m_currentOffsetMs = qBound(
        SettingsManager::MIN_AUDIO_OFFSET_MS,
        offsetMs,
        SettingsManager::MAX_AUDIO_OFFSET_MS
    );

    QString sign = (m_currentOffsetMs > 0) ? QStringLiteral("+") : QString();
    if (m_offsetValueLabel) {
        m_offsetValueLabel->setText(QStringLiteral("%1%2 мс").arg(sign).arg(m_currentOffsetMs));
    }
}

void CalibrationDialog::adjustOffset(int deltaMs)
{
    setOffsetValue(m_currentOffsetMs + deltaMs);
    resetTapCalibration();
}

double CalibrationDialog::beatIntervalMs() const
{
    return 60000.0 / static_cast<double>(qBound(MIN_CALIBRATION_BPM, m_bpm, MAX_CALIBRATION_BPM));
}

void CalibrationDialog::resetDefaultBpm()
{
    if (m_bpmApplyTimer) {
        m_bpmApplyTimer->stop();
    }
    if (m_bpmSpinBox) {
        const QSignalBlocker blocker(m_bpmSpinBox);
        m_bpmSpinBox->setValue(DEFAULT_CALIBRATION_BPM);
        m_bpmSpinBox->clearFocus();
    }
    setFocus(Qt::OtherFocusReason);
    applyBpm(DEFAULT_CALIBRATION_BPM);
}

void CalibrationDialog::applyBpm(int bpm)
{
    int clamped = qBound(MIN_CALIBRATION_BPM, bpm, MAX_CALIBRATION_BPM);
    if (m_bpmResetBtn) {
        m_bpmResetBtn->setEnabled(clamped != DEFAULT_CALIBRATION_BPM);
    }
    if (clamped == m_bpm) {
        return;
    }

    m_bpm = clamped;
    resetTapCalibration();
    startBeatAudio(m_bpm);
}

void CalibrationDialog::resetTapCalibration()
{
    m_tapSamples.clear();
    m_lastTapElapsed.invalidate();
    m_hasTapMarker = false;
    m_lastTapDeltaMs = 0;
    m_tapMarkerOpacity = 0.0;
    if (m_tapBtn) {
        m_tapBtn->setText(QStringLiteral("Нажимайте в ритм звука (Пробел / Клик)"));
    }
    if (m_tapFeedbackLabel) {
        m_tapFeedbackLabel->setText(QStringLiteral("Нажимайте в такт звуку или подправьте стрелками"));
        m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackNeutralStyle());
    }
}

int CalibrationDialog::wrapToHalfBeatMs(double deltaMs, double periodMs)
{
    const double half = periodMs * 0.5;
    double wrapped = std::fmod(deltaMs, periodMs);
    if (wrapped > half) {
        wrapped -= periodMs;
    }
    if (wrapped <= -half) {
        wrapped += periodMs;
    }
    return qRound(wrapped);
}

qint64 CalibrationDialog::currentAudioPositionMs()
{
    if (!m_player || m_player->playbackState() != QMediaPlayer::PlayingState) {
        return 0;
    }

    qint64 pos = m_player->position();
    if (pos > 0) {
        m_audioActive = true;
    }

    if (!m_audioActive) {
        return 0;
    }

    if (pos == m_lastAudioPos && m_audioClock.isValid()) {
        pos += qMin<qint64>(m_audioClock.elapsed(), 450);
    } else {
        m_lastAudioPos = pos;
        m_audioClock.restart();
    }

    return pos;
}

void CalibrationDialog::registerBeatTap()
{
    // Если пользователь вводил BPM вручную и сразу нажал по кнопке ритма — фиксируем BPM сначала
    if (m_bpmSpinBox && m_bpmSpinBox->hasFocus()) {
        m_bpmSpinBox->interpretText();
        int typedBpm = m_bpmSpinBox->value();
        m_bpmSpinBox->clearFocus();
        setFocus(Qt::OtherFocusReason);
        if (m_bpmApplyTimer && m_bpmApplyTimer->isActive()) {
            m_bpmApplyTimer->stop();
        }
        if (typedBpm != m_bpm) {
            applyBpm(typedBpm);
            return;
        }
    } else if (m_bpmApplyTimer && m_bpmApplyTimer->isActive()) {
        m_bpmApplyTimer->stop();
        if (m_bpmSpinBox) {
            applyBpm(m_bpmSpinBox->value());
        }
        return;
    }

    if (!m_player || m_player->playbackState() != QMediaPlayer::PlayingState) {
        return;
    }

    qint64 tapPosMs = currentAudioPositionMs();
    if (!m_audioActive) {
        return;
    }

    const double periodMs = beatIntervalMs();
    const int tapDebounceMs = qBound(80, qRound(periodMs * 0.40), 180);
    const int tapResetPauseMs = qMax(1800, qRound(periodMs * 2.6));

    if (m_tapDebounceTimer.isValid() && m_tapDebounceTimer.elapsed() < tapDebounceMs) {
        return;
    }
    m_tapDebounceTimer.restart();

    // Визуальная вспышка кнопки при ударе
    if (m_tapBtn) {
        m_tapBtn->setStyleSheet(Theme::calibrationTapActiveButtonStyle());
        m_tapFlashTimer->start(110);
    }

    // При долгой паузе между ударами начинаем новую серию замеров
    if (m_lastTapElapsed.isValid() && m_lastTapElapsed.elapsed() > tapResetPauseMs) {
        m_tapSamples.clear();
    }
    m_lastTapElapsed.restart();

    const int oldOffset = m_currentOffsetMs;
    const int screenDeltaMs = wrapToHalfBeatMs(static_cast<double>(tapPosMs - oldOffset), periodMs);

    m_hasTapMarker = true;
    m_lastTapDeltaMs = screenDeltaMs;
    m_tapMarkerOpacity = 1.0;

    m_tapSamples.append(tapPosMs);
    while (m_tapSamples.size() > MAX_TAP_SAMPLES) {
        m_tapSamples.removeFirst();
    }

    if (m_tapSamples.size() < MIN_TAPS_FOR_ESTIMATE) {
        if (m_tapBtn) {
            m_tapBtn->setText(QStringLiteral("Считаем ритм: %1 / %2...")
                .arg(m_tapSamples.size())
                .arg(MIN_TAPS_FOR_ESTIMATE));
        }
        if (m_tapFeedbackLabel) {
            int remaining = MIN_TAPS_FOR_ESTIMATE - m_tapSamples.size();
            if (qAbs(screenDeltaMs) <= 15) {
                QString sign = (screenDeltaMs > 0) ? QStringLiteral("+") : QString();
                m_tapFeedbackLabel->setText(QStringLiteral("В такт с экраном (%1%2 мс) • Еще %3 уд.")
                    .arg(sign).arg(screenDeltaMs).arg(remaining));
                m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackSyncStyle());
            } else if (screenDeltaMs > 15) {
                m_tapFeedbackLabel->setText(QStringLiteral("Позже бита на экране (+%1 мс) — звук отстает • Еще %2 уд.")
                    .arg(screenDeltaMs).arg(remaining));
                m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackShiftStyle());
            } else {
                m_tapFeedbackLabel->setText(QStringLiteral("Раньше бита на экране (%1 мс) — экран отстает • Еще %2 уд.")
                    .arg(screenDeltaMs).arg(remaining));
                m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackShiftStyle());
            }
        }
        return;
    }

    int estimatedOffset = calculateOffsetFromTaps(m_tapSamples, m_bpm);
    setOffsetValue(estimatedOffset);

    if (m_tapBtn) {
        QString sign = (m_currentOffsetMs > 0) ? QStringLiteral("+") : QString();
        m_tapBtn->setText(QStringLiteral("Нажимайте в ритм • Ударов: %1 (%2%3 мс)")
            .arg(m_tapSamples.size())
            .arg(sign)
            .arg(m_currentOffsetMs));
    }

    if (m_tapFeedbackLabel) {
        const int deltaAfter = wrapToHalfBeatMs(static_cast<double>(tapPosMs - m_currentOffsetMs), periodMs);
        QString offSign = (m_currentOffsetMs > 0) ? QStringLiteral("+") : QString();
        if (qAbs(m_currentOffsetMs - oldOffset) >= 12) {
            m_tapFeedbackLabel->setText(QStringLiteral("Экран сдвинут к звуку (%1%2 мс) — продолжайте для точности")
                .arg(offSign).arg(m_currentOffsetMs));
            m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackShiftStyle());
        } else if (qAbs(deltaAfter) <= 15) {
            QString dSign = (deltaAfter > 0) ? QStringLiteral("+") : QString();
            m_tapFeedbackLabel->setText(QStringLiteral("Звук и экран совпадают (%1%2 мс)")
                .arg(dSign).arg(deltaAfter));
            m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackSyncStyle());
        } else if (deltaAfter > 15) {
            m_tapFeedbackLabel->setText(QStringLiteral("Удар позже экрана (+%1 мс) • Усреднено по %2 уд.")
                .arg(deltaAfter).arg(m_tapSamples.size()));
            m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackShiftStyle());
        } else {
            m_tapFeedbackLabel->setText(QStringLiteral("Удар раньше экрана (%1 мс) • Усреднено по %2 уд.")
                .arg(deltaAfter).arg(m_tapSamples.size()));
            m_tapFeedbackLabel->setStyleSheet(Theme::calibrationFeedbackShiftStyle());
        }
    }
}

int CalibrationDialog::calculateOffsetFromTaps(const QVector<qint64> &tapPositionsMs, int bpm)
{
    if (tapPositionsMs.isEmpty()) {
        return 0;
    }

    const double period = 60000.0 / static_cast<double>(qBound(MIN_CALIBRATION_BPM, bpm, MAX_CALIBRATION_BPM));
    const double outlierThreshold = qMin(TAP_OUTLIER_THRESHOLD_MS, period * 0.35);

    QVector<double> phases;
    phases.reserve(tapPositionsMs.size());
    for (qint64 pos : tapPositionsMs) {
        double p = std::fmod(static_cast<double>(pos), period);
        if (p < 0.0) {
            p += period;
        }
        phases.append(p);
    }

    auto wrapSignedHalfPeriod = [period](double delta) -> double {
        const double half = period * 0.5;
        while (delta > half) delta -= period;
        while (delta <= -half) delta += period;
        return delta;
    };

    // Опорный удар (медоид), минимизирующий круговое расстояние до остальных ударов
    double anchorPhase = phases.first();
    if (phases.size() >= 3) {
        double bestTotalDist = std::numeric_limits<double>::max();
        for (int i = 0; i < phases.size(); ++i) {
            double totalDist = 0.0;
            for (int j = 0; j < phases.size(); ++j) {
                totalDist += std::abs(wrapSignedHalfPeriod(phases[j] - phases[i]));
            }
            if (totalDist < bestTotalDist) {
                bestTotalDist = totalDist;
                anchorPhase = phases[i];
            }
        }
    }

    // Отбрасываем случайные сбои дальше порога от опорного ритма
    QVector<double> inliers;
    inliers.reserve(phases.size());
    for (double p : phases) {
        if (std::abs(wrapSignedHalfPeriod(p - anchorPhase)) <= outlierThreshold) {
            inliers.append(p);
        }
    }
    if (inliers.isEmpty()) {
        inliers = phases;
    }

    // Круговое среднее корректно работает даже на границе +-половины доли
    double sumSin = 0.0;
    double sumCos = 0.0;
    for (double p : inliers) {
        double angle = (p / period) * (2.0 * M_PI);
        sumSin += std::sin(angle);
        sumCos += std::cos(angle);
    }

    double meanPhase = anchorPhase;
    if (std::hypot(sumSin, sumCos) > 1e-6) {
        double meanAngle = std::atan2(sumSin, sumCos);
        if (meanAngle < 0.0) {
            meanAngle += 2.0 * M_PI;
        }
        meanPhase = (meanAngle / (2.0 * M_PI)) * period;
    }

    int offsetMs = wrapToHalfBeatMs(meanPhase, period);
    return qBound(SettingsManager::MIN_AUDIO_OFFSET_MS, offsetMs, SettingsManager::MAX_AUDIO_OFFSET_MS);
}

void CalibrationDialog::onTick()
{
    qint64 pos = currentAudioPositionMs();
    const double beatMs = beatIntervalMs();
    const double loopMs = static_cast<double>(loopBeatCountForBpm(m_bpm)) * beatMs;

    // Смещение компенсирует задержку с плавающим остатком (точно при любом BPM)
    double adjustedMs = std::fmod(static_cast<double>(pos) - static_cast<double>(m_currentOffsetMs), loopMs);
    if (adjustedMs < 0.0) {
        adjustedMs += loopMs;
    }

    double phaseMs = std::fmod(adjustedMs, beatMs);
    m_currentBeatIdx = static_cast<int>(adjustedMs / beatMs) % 4;

    // Вспышка квадрата адаптирована к темпу (до 95 мс)
    const double flashDurationMs = qMin(95.0, beatMs * 0.45);
    if (m_audioActive && phaseMs < flashDurationMs) {
        m_flashRatio = 1.0 - (phaseMs / flashDurationMs);
    } else {
        m_flashRatio = 0.0;
    }

    if (m_hasTapMarker && m_tapMarkerOpacity > 0.35) {
        m_tapMarkerOpacity = qMax(0.35, m_tapMarkerOpacity - 0.015);
    }

    if (m_squareWidget) {
        const qreal barScaleMs = qBound(120.0, beatMs * 0.46, 220.0);
        m_squareWidget->setState(m_flashRatio, m_currentBeatIdx, m_hasTapMarker, m_lastTapDeltaMs, m_tapMarkerOpacity, barScaleMs);
    }
}

void CalibrationDialog::handleSaveAndExit()
{
    SettingsManager::instance().setAudioOffsetMs(m_currentOffsetMs);
    SettingsManager::instance().saveSettings();
    accept();
}

void CalibrationDialog::handleCancelOrClose()
{
    if (m_currentOffsetMs != m_initialOffsetMs) {
        SavePromptDialog dlg(
            this,
            QStringLiteral("Калибровка задержки"),
            QStringLiteral("Смещение задержки было изменено.\nСохранить новое значение перед выходом?")
        );
        dlg.exec();

        if (dlg.promptResult() == SavePromptDialog::Result::Save) {
            handleSaveAndExit();
            return;
        } else if (dlg.promptResult() == SavePromptDialog::Result::Discard) {
            m_currentOffsetMs = m_initialOffsetMs;
            reject();
            return;
        } else {
            // Cancel -> остаемся в диалоге калибровки
            return;
        }
    }

    reject();
}

bool CalibrationDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (m_bpmSpinBox && (watched == m_bpmSpinBox || watched == m_bpmSpinBox->findChild<QLineEdit*>())) {
        if (event->type() == QEvent::KeyPress) {
            auto *keyEvent = static_cast<QKeyEvent*>(event);
            const int key = keyEvent->key();
            const bool isDigit = (key >= Qt::Key_0 && key <= Qt::Key_9);
            const Qt::Key primary = SettingsManager::instance().primaryKey();
            const Qt::Key secondary = SettingsManager::instance().secondaryKey();

            if (key == Qt::Key_Escape) {
                m_bpmSpinBox->interpretText();
                m_bpmSpinBox->clearFocus();
                setFocus(Qt::OtherFocusReason);
                if (!keyEvent->isAutoRepeat()) {
                    handleCancelOrClose();
                }
                return true;
            }

            if (key == Qt::Key_Space ||
                (!isDigit && (SettingsManager::isKeyMatching(keyEvent, primary) ||
                              SettingsManager::isKeyMatching(keyEvent, secondary)))) {
                m_bpmSpinBox->interpretText();
                int typedBpm = m_bpmSpinBox->value();
                m_bpmSpinBox->clearFocus();
                setFocus(Qt::OtherFocusReason);
                if (m_bpmApplyTimer && m_bpmApplyTimer->isActive()) {
                    m_bpmApplyTimer->stop();
                }
                if (typedBpm != m_bpm) {
                    applyBpm(typedBpm);
                    return true;
                }
                if (!keyEvent->isAutoRepeat()) {
                    registerBeatTap();
                }
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

void CalibrationDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        if (!event->isAutoRepeat()) {
            handleCancelOrClose();
        }
        event->accept();
        return;
    }

    const Qt::Key primary = SettingsManager::instance().primaryKey();
    const Qt::Key secondary = SettingsManager::instance().secondaryKey();

    if (event->key() == Qt::Key_Space ||
        SettingsManager::isKeyMatching(event, primary) ||
        SettingsManager::isKeyMatching(event, secondary)) {
        if (!event->isAutoRepeat()) {
            registerBeatTap();
        }
        event->accept();
        return;
    }

    // Стрелки влево/вправо/вверх/вниз для изменения задержки
    if (event->key() == Qt::Key_Left) {
        adjustOffset(-5);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Right) {
        adjustOffset(5);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Down) {
        adjustOffset(-1);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Up) {
        adjustOffset(1);
        event->accept();
        return;
    }

    QDialog::keyPressEvent(event);
}

void CalibrationDialog::closeEvent(QCloseEvent *event)
{
    event->ignore();
    handleCancelOrClose();
}
