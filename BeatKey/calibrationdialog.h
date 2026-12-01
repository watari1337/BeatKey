#ifndef CALIBRATIONDIALOG_H
#define CALIBRATIONDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QElapsedTimer>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QSpinBox>
#include <QStringList>
#include <QVector>

class CalibrationSquareWidget;
class CalibrationTapButton;

/**
 * @brief CalibrationDialog provides interactive audio latency (Audio Offset) calibration.
 * Features an animated central square flashing in sync with a procedurally generated 8-bit rhythm track,
 * fine-tuning arrow buttons (+-5ms, +-1ms), adjustable tempo (BPM) with reset to default,
 * tap-to-beat auto-detection, and clean save/exit confirmation.
 */
class CalibrationDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CalibrationDialog(QWidget *parent = nullptr);
    ~CalibrationDialog() override;

    int calibratedOffsetMs() const { return m_currentOffsetMs; }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onTick();
    void adjustOffset(int deltaMs);
    void resetDefaultBpm();
    void applyBpm(int bpm);
    void registerBeatTap();
    void handleSaveAndExit();
    void handleCancelOrClose();

private:
    static constexpr int DEFAULT_CALIBRATION_BPM = 120;
    static constexpr int MIN_CALIBRATION_BPM = 10;
    static constexpr int MAX_CALIBRATION_BPM = 240;
    static constexpr int MIN_TAPS_FOR_ESTIMATE = 3;
    static constexpr int MAX_TAP_SAMPLES = 10;
    static constexpr double TAP_OUTLIER_THRESHOLD_MS = 90.0;

    void setupUi();
    void setOffsetValue(int offsetMs);
    void resetTapCalibration();
    void startBeatAudio(int bpm);
    double beatIntervalMs() const;
    qint64 currentAudioPositionMs();
    static int loopBeatCountForBpm(int bpm);
    static int wrapToHalfBeatMs(double deltaMs, double periodMs);
    static int calculateOffsetFromTaps(const QVector<qint64> &tapPositionsMs, int bpm);
    static QString generate8BitBeatFile(int bpm, int generation);

    int m_initialOffsetMs = 0;
    int m_currentOffsetMs = 0;
    int m_bpm = DEFAULT_CALIBRATION_BPM;
    int m_beatFileGeneration = 0;
    QString m_currentBeatFilePath;
    QStringList m_tempBeatFiles;

    // Аудиоплеер и таймер синхронизации
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    QTimer *m_syncTimer = nullptr;
    QTimer *m_bpmApplyTimer = nullptr;
    QElapsedTimer m_audioClock;
    qint64 m_lastAudioPos = 0;
    bool m_audioActive = false;
    bool m_wasMusicPlaying = false;

    // Калибровка по нажатиям в ритм
    QVector<qint64> m_tapSamples;
    QElapsedTimer m_lastTapElapsed;
    QElapsedTimer m_tapDebounceTimer;
    QTimer *m_tapFlashTimer = nullptr;

    // Визуальное состояние
    qreal m_flashRatio = 0.0;
    int m_currentBeatIdx = 0;
    bool m_hasTapMarker = false;
    int m_lastTapDeltaMs = 0;
    qreal m_tapMarkerOpacity = 0.0;

    // UI Виджеты
    CalibrationSquareWidget *m_squareWidget = nullptr;
    QLabel *m_tapFeedbackLabel = nullptr;
    QLabel *m_offsetValueLabel = nullptr;
    CalibrationTapButton *m_tapBtn = nullptr;
    QSpinBox *m_bpmSpinBox = nullptr;
    QPushButton *m_bpmResetBtn = nullptr;
    QPushButton *m_saveBtn = nullptr;
    QPushButton *m_cancelBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;
};

#endif // CALIBRATIONDIALOG_H
