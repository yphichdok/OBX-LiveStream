#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QByteArray>
#include <QTimer>
#include <QElapsedTimer>
#include <memory>
#include <vector> // Added missing include

#ifdef Q_OS_MAC
#include <CoreAudio/CoreAudio.h>
#include <AudioToolbox/AudioToolbox.h>
#endif

namespace Core {

// Forward declaration
class AudioFilter;

/**
 * @brief Handles audio input capture with processing chain.
 * * Architecture:
 * - Uses PIMPL (Pointer to Implementation) to switch between CoreAudio (Mac), WASAPI (Windows), or Stub.
 * - Runs a high-priority background thread/timer for audio fetching.
 * - Applies a chain of DSP filters (Gate, EQ, Compressor).
 * - Emits signals for UI visualization and broadcasting.
 */
class AudioCapture : public QObject {
    Q_OBJECT

public:
    struct DeviceInfo {
        QString id;
        QString name;
        int channels;
        int sampleRate;
    };

    explicit AudioCapture(QObject* parent = nullptr);
    ~AudioCapture();

    /**
     * @brief Get list of available audio input devices
     */
    static QList<DeviceInfo> getAvailableDevices();

    /**
     * @brief Start capturing from specified device
     * @param deviceId Device identifier (use "default" for system default)
     * @param sampleRate Target sample rate (default 48000 Hz)
     * @param channels Target channels (1=mono, 2=stereo)
     * @return true if hardware started successfully
     */
    Q_INVOKABLE bool start(const QString& deviceId, int sampleRate = 48000, int channels = 2);

    /**
     * @brief Stop capturing and release hardware resources
     */
    Q_INVOKABLE void stop();

    /**
     * @brief Set digital output volume (0-100)
     */
    Q_INVOKABLE void setVolume(int volume) { m_volume = volume; }
    int volume() const { return m_volume; }

    /**
     * @brief Mute/unmute processing
     */
    Q_INVOKABLE void setMuted(bool muted) { m_muted = muted; }
    bool isMuted() const { return m_muted; }
    
    /**
     * @brief Manually push audio data (useful for testing or loopback)
     * This data will be processed by filters and emitted via audioReady.
     */
    Q_INVOKABLE void pushAudioData(const QByteArray& data, int sampleCount);

    /**
     * @brief Add a DSP filter to the processing chain
     */
    void addFilter(std::shared_ptr<AudioFilter> filter);
    
    /**
     * @brief Clear all active filters
     */
    void clearFilters();

    /**
     * @brief Apply default broadcast chain (Gate -> EQ -> Compressor)
     * Idempotent: Does nothing if filters are already present.
     */
    Q_INVOKABLE void ensureBroadcastDefaultFilters();

    /**
     * @brief Access active filters (e.g. for UI visualization)
     */
    const std::vector<std::shared_ptr<AudioFilter>>& filters() const { return m_filters; }

    bool isCapturing() const { return m_isCapturing; }
    int sampleRate() const { return m_sampleRate; }
    int channels() const { return m_channels; }

signals:
    /**
     * @brief Emitted when a chunk of processed audio is ready
     * @param data Raw PCM audio data (16-bit signed, interleaved)
     * @param samples Number of samples per channel
     */
    void audioReady(const QByteArray& data, int samples);

    /**
     * @brief Emitted with current peak level for UI meters (0.0 - 1.0)
     */
    void levelReady(float level);

    /**
     * @brief Emitted on critical capture error
     */
    void error(const QString& message);

private:
    bool m_isCapturing = false;
    QString m_currentDevice;
    int m_sampleRate = 48000;
    int m_channels = 2;
    int m_volume = 100;
    bool m_muted = false;

    QTimer* m_captureTimer = nullptr;
    
    // Drift correction: track expected vs actual samples
    QElapsedTimer m_captureStart;
    qint64 m_totalSamplesGenerated = 0;

    // PIMPL: Hides OS-specific headers from this header
    class Impl;
    std::unique_ptr<Impl> m_impl;

    // Filter chain
    std::vector<std::shared_ptr<AudioFilter>> m_filters;
    void processFilters(int16_t* samples, int sampleCount);

    // Internal loop called by timer
    void captureLoop();

#ifdef Q_OS_MAC
    // Allow the C-style CoreAudio callback to access private Impl
    // Note: This friend declaration assumes the callback is defined inside namespace Core
    friend OSStatus audioCaptureInputCallback(void* inRefCon, 
                                              AudioUnitRenderActionFlags* ioActionFlags, 
                                              const AudioTimeStamp* inTimeStamp, 
                                              UInt32 inBusNumber, 
                                              UInt32 inNumberFrames, 
                                              AudioBufferList* ioData);
#endif
};

} // namespace Core