#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QByteArray>
#include <QTimer>
#include <memory>

#ifdef Q_OS_MAC
#include <CoreAudio/CoreAudio.h>
#include <AudioToolbox/AudioToolbox.h>
#endif

namespace Core {

class AudioFilter;

/**
 * @brief Handles audio input capture
 * 
 * Captures microphone audio using platform-specific APIs.
 * On macOS: CoreAudio/AudioToolbox
 * On Windows: WASAPI
 * On Linux: ALSA/PulseAudio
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
     * @brief Start capturing from specified device (Q_INVOKABLE for cross-thread call)
     * @param deviceId Device identifier
     * @param sampleRate Sample rate (default 48000 Hz)
     * @param channels Number of channels (1=mono, 2=stereo)
     * @return true if started successfully
     */
    Q_INVOKABLE bool start(const QString& deviceId, int sampleRate = 48000, int channels = 2);

    /**
     * @brief Stop capturing (Q_INVOKABLE for cross-thread call)
     */
    Q_INVOKABLE void stop();

    /**
     * @brief Set volume (0-100)
     */
    void setVolume(int volume) { m_volume = volume; }
    int volume() const { return m_volume; }

    /**
     * @brief Mute/unmute audio
     */
    void setMuted(bool muted) { m_muted = muted; }
    bool isMuted() const { return m_muted; }
    
    /**
     * @brief Feed external audio data into the filter chain and volume control (Q_INVOKABLE for cross-thread call)
     */
    Q_INVOKABLE void pushAudioData(const QByteArray& data, int sampleCount);

    /**
     * @brief Add an audio filter to the chain
     */
    void addFilter(std::shared_ptr<AudioFilter> filter);
    
    /**
     * @brief Remove all filters
     */
    void clearFilters();

    /**
     * @brief Ensure broadcast-quality default filters are in the chain (noise gate, light compression, clarity). Idempotent if filters already exist.
     */
    void ensureBroadcastDefaultFilters();

    /**
     * @brief Get active filters
     */
    const std::vector<std::shared_ptr<AudioFilter>>& filters() const { return m_filters; }

    /**
     * @brief Check if currently capturing
     */
    bool isCapturing() const { return m_isCapturing; }

    /**
     * @brief Get current audio format info
     */
    int sampleRate() const { return m_sampleRate; }
    int channels() const { return m_channels; }

signals:
    /**
     * @brief Emitted when audio data is available
     * @param data Raw PCM audio data (16-bit signed, interleaved)
     * @param samples Number of samples per channel
     */
    void audioReady(const QByteArray& data, int samples);

    /**
     * @brief Emitted with current audio level for meters (0.0 - 1.0)
     */
    void levelReady(float level);

    /**
     * @brief Emitted on capture error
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

    // Platform-specific implementation pointer
    class Impl;
    std::unique_ptr<Impl> m_impl;

    // Filter chain
    std::vector<std::shared_ptr<AudioFilter>> m_filters;
    void processFilters(int16_t* samples, int sampleCount);

    void captureLoop();

#ifdef Q_OS_MAC
    friend OSStatus audioCaptureInputCallback(void* inRefCon, AudioUnitRenderActionFlags* ioActionFlags, const AudioTimeStamp* inTimeStamp, UInt32 inBusNumber, UInt32 inNumberFrames, AudioBufferList* ioData);
#endif
};

} // namespace Core
