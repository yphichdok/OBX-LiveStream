#pragma once

#include <QObject>
#include <QByteArray>
#include <QMap>
#include <QString>
#include <mutex>
#include <atomic>

extern "C" {
#include <libswresample/swresample.h>
}

namespace Core {

/**
 * @brief Step 5: Audio engine with sample-accurate sync
 *
 * - Fixed output rate (48 kHz)
 * - Resampling for mismatched devices
 * - Low-latency mixing
 * - Audio is the MASTER CLOCK: video frames sync to audio
 */
class AudioMixer : public QObject {
    Q_OBJECT

public:
    static constexpr int kOutputRate = 48000;
    static constexpr int kOutputChannels = 2;
    static constexpr int kBlockSamples = 480;  // 10ms at 48kHz

    explicit AudioMixer(QObject* parent = nullptr);
    ~AudioMixer();

    /**
     * @brief Push audio from a source (e.g. mic, desktop)
     * @param sourceId Unique ID for the source
     * @param data 16-bit interleaved PCM
     * @param samples Samples per channel
     * @param sampleRate Source sample rate
     * @param channels Source channels
     */
    void pushAudio(const QString& sourceId, const QByteArray& data, int samples,
                   int sampleRate, int channels);

    /**
     * @brief Set sync offset for a source (ms; positive = delay, negative = advance)
     */
    void setSourceSyncOffset(const QString& sourceId, int offsetMs);

    /**
     * @brief Get current audio position in ms (master clock)
     * Video frames should use this for PTS
     */
    qint64 getCurrentPtsMs() const;

    /**
     * @brief Get total samples output (master clock, samples per channel)
     */
    qint64 getTotalSamplesOutput() const;

    /**
     * @brief Start/stop the mixer (starts master clock)
     */
    void start();
    void stop();
    bool isRunning() const { return m_running.load(); }

signals:
    void mixedAudioReady(const QByteArray& data, int samples, qint64 startPtsMs);

private:
    void processMix();

    struct SourceState {
        QByteArray buffer;
        int sampleRate = 48000;
        int channels = 2;
        int syncOffsetSamples = 0;  // Delay in samples (positive = delay)
        SwrContext* swr = nullptr;
    };
    QMap<QString, SourceState> m_sources;
    mutable std::mutex m_mutex;

    std::atomic<bool> m_running{false};
    std::atomic<qint64> m_totalSamplesOutput{0};
};

} // namespace Core
