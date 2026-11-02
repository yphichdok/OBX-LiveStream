#pragma once

#include <QObject>
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QTimer>
#include <QElapsedTimer>
#include <mutex>
#include <atomic>
#include <memory>
#include <vector>
#include <unordered_map>

extern "C" {
#include <libswresample/swresample.h>
}

namespace Core {

/**
 * @brief Step 5: Audio engine with sample-accurate sync
 *
 * Architecture:
 * 1. Sources PUSH data into thread-safe Ring Buffers.
 * 2. An internal QTimer (Heartbeat) ticks every 10ms.
 * 3. The Mixer PULLS 480 samples from all buffers, mixes them, and emits.
 * 4. Audio is the MASTER CLOCK: Video frames sync to `getCurrentPtsMs()`.
 */
class AudioMixer : public QObject {
    Q_OBJECT

public:
    // Broadcast Standards
    static constexpr int kOutputRate = 48000;
    static constexpr int kOutputChannels = 2; // Stereo
    static constexpr int kBlockMs = 10;
    static constexpr int kBlockSamples = 480; // (48000 * 10) / 1000

    explicit AudioMixer(QObject* parent = nullptr);
    ~AudioMixer();

    /**
     * @brief Push audio from a source (Thread-Safe)
     * Resampling happens here (or in the mix loop) to match kOutputRate.
     */
    void pushAudio(const QString& sourceId, const QByteArray& data, int samples,
                   int sampleRate, int channels);

    /**
     * @brief Adjust sync offset (Lip-sync correction)
     * @param offsetMs Positive = Delay audio (video is ahead), Negative = Advance audio
     */
    void setSourceSyncOffset(const QString& sourceId, int offsetMs);
    void removeSource(const QString& sourceId);

    /**
     * @brief Master Clock: Current playback position in milliseconds.
     * Video renderers call this to know which frame to show.
     */
    qint64 getCurrentPtsMs() const;

    /**
     * @brief Master Clock: Exact sample count for precision math.
     */
    qint64 getTotalSamplesOutput() const;

    /**
     * @brief Start the 10ms mixing heartbeat
     */
    void start();
    void stop();
    bool isRunning() const { return m_running.load(); }

signals:
    /**
     * @brief Emitted every 10ms with mixed audio.
     * @param startPtsMs The Presentation Timestamp for the START of this block.
     */
    void mixedAudioReady(const QByteArray& data, int samples, qint64 startPtsMs);

    // Diagnostics
    void bufferUnderrun(const QString& sourceId);
    void bufferOverrun(const QString& sourceId);

private:
    // Internal loop called by m_mixTimer
    void processMixBlock();

    // RAII Wrapper for SwrContext to prevent leaks
    struct SwrContextDeleter {
        void operator()(SwrContext* ctx) const {
            if (ctx) swr_free(&ctx);
        }
    };
    using SwrPtr = std::unique_ptr<SwrContext, SwrContextDeleter>;

    struct SourceState {
        // Input format tracking (to detect changes)
        int inputRate = 0;
        int inputChannels = 0;
        
        // Resampler context
        SwrPtr swr; 
        
        // FIFO Queue (Ring Buffer concept implemented via QByteArray or std::deque)
        // Stores RESAMPLED audio ready for mixing
        QByteArray audioQueue; 
        
        int syncOffsetSamples = 0;
        bool active = true;
        
        // Move semantics (required because SwrPtr is non-copyable)
        SourceState() = default;
        SourceState(SourceState&&) = default;
        SourceState& operator=(SourceState&&) = default;
        
        // Delete copy operations
        SourceState(const SourceState&) = delete;
        SourceState& operator=(const SourceState&) = delete;
    };

    std::unordered_map<QString, SourceState> m_sources;
    mutable std::mutex m_mutex;

    QTimer* m_mixTimer = nullptr;
    QElapsedTimer m_startTime;
    std::atomic<bool> m_running{false};
    
    // The Master Clock Counter
    std::atomic<qint64> m_totalSamplesOutput{0};
};

} // namespace Core