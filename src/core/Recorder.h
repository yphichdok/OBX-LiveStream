#pragma once

#include <QObject>
#include <QString>
#include <QImage>
#include <QByteArray>
#include <QElapsedTimer>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <atomic>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
#include <libavutil/audio_fifo.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

namespace Core {

/**
 * @brief FFmpeg-based video/audio encoder and recorder
 * 
 * Encodes video frames and audio samples using FFmpeg,
 * with hardware acceleration support (VideoToolbox on macOS).
 */
class Recorder : public QObject {
    Q_OBJECT

public:
    enum class Codec {
        H264,               // H.264 (hardware-first, fallback libx264)
        H265,               // H.265/HEVC (hardware-first, fallback libx265)
        AV1,                // AV1 (VideoToolbox on M3+, else SVT-AV1)
        H264_VIDEOTOOLBOX,  // H.264 VideoToolbox only (legacy)
        H265_VIDEOTOOLBOX,  // H.265 VideoToolbox only (legacy)
        H264_SOFTWARE,      // H.264 libx264 only
        H265_SOFTWARE,      // H.265 libx265 only
        AV1_SVT,            // AV1 SVT-AV1 only (legacy)
        PRORES_422          // ProRes 422 HQ (Apple pro format)
    };

    struct Settings {
        QString outputPath;
        int width = 1920;
        int height = 1080;
        int fps = 30;
        int videoBitrate = 10000000; // 10 Mbps default for high quality
        Codec codec = Codec::H264;
        
        int audioSampleRate = 48000;
        int audioChannels = 2;
        int audioBitrate = 256000;   // 256 kbps broadcast default
        QString audioInputDeviceId;  // Microphone device ID; empty means "default"
        int actualAudioInputRate = 0;  // If set, input audio is at this rate (e.g. device-native 44100); recorder resamples to audioSampleRate
    };

    explicit Recorder(QObject* parent = nullptr);
    ~Recorder();

    /**
     * @brief Start recording with specified settings (synchronous; blocks until init done).
     */
    bool start(const Settings& settings);

    /**
     * @brief Start recording asynchronously so main thread keeps processing mic/mixer.
     * Emits started() when ready; audio/video during init are buffered (pre-roll).
     */
    void startAsync(const Settings& settings);

    /**
     * @brief Stop recording and finalize file
     */
    void stop();

    /**
     * @brief Check if currently recording
     */
    bool isRecording() const { return m_isRecording; }

    /**
     * @brief Add a video frame to the recording
     * @param frame Video frame to encode
     * @param timestamp Frame timestamp in milliseconds
     */
    void addVideoFrame(const QImage& frame, qint64 timestamp);

    /**
     * @brief Add audio data to the recording (expects 48 kHz stereo S16 from mixer).
     */
    void addAudioData(const QByteArray& data, int samples, qint64 timestamp);

    /**
     * @brief Add raw mic audio at any sample rate; resampled to 48k stereo for encoding.
     * Use this as a direct mic path when mixer path fails.
     */
    void addRawAudio(const QByteArray& data, int samples, int sampleRate, int channels, qint64 timestamp);

    /**
     * @brief Get current recording duration
     */
    qint64 duration() const { return m_duration; }

    /**
     * @brief Get current recording file size
     */
    qint64 fileSize() const;

signals:
    void started();
    void stopped();
    void durationChanged(qint64 durationMs);
    void error(const QString& message);

private:
    bool m_isRecording = false;
    bool m_starting = false;  // true while startAsync init is in progress; accept pre-roll
    std::atomic<bool> m_initComplete{false};  // set true only after codec contexts are written (async start)
    Settings m_settings;
    qint64 m_duration = 0;
    qint64 m_startTime = 0;
    QElapsedTimer m_recordClock;
    
    // FFmpeg contexts
    AVFormatContext* m_formatCtx = nullptr;
    AVCodecContext* m_videoCodecCtx = nullptr;
    AVCodecContext* m_audioCodecCtx = nullptr;
    AVStream* m_videoStream = nullptr;
    AVStream* m_audioStream = nullptr;
    SwsContext* m_swsCtx = nullptr;
    int m_swsSrcW = 0;
    int m_swsSrcH = 0;
    int m_swsDstW = 0;
    int m_swsDstH = 0;
    SwrContext* m_swrCtx = nullptr;
    SwrContext* m_swrRaw = nullptr;  // raw mic (any rate) -> 48k stereo S16
    int m_rawInRate = 0;
    int m_rawChannels = 0;
    AVFrame* m_videoFrame = nullptr;
    AVFrame* m_audioFrame = nullptr;
    AVAudioFifo* m_audioFifo = nullptr;
    
    qint64 m_videoFrameCount = 0;
    qint64 m_submittedFrameCount = 0;
    qint64 m_audioSampleCount = 0;
    qint64 m_lastDurationEmitMs = -1;

    // Single time base for A/V sync: origin = min(first video PTS, first audio PTS)
    qint64 m_firstVideoPts = -1;
    qint64 m_firstAudioPts = -1;
    qint64 m_firstPts = -1;
    
    // Initialization
    bool initFFmpeg();
    bool initVideoEncoder();
    bool initAudioEncoder();
    
    // Encoding
    bool encodeVideoFrame(const QImage& frame, qint64 pts);
    bool encodeAudioSamples(const QByteArray& data, int samples, qint64 pts);
    
    // Encoding thread
    void processEncoding();
    void emitDurationIfNeeded(qint64 durationMs);
    void updateFirstPts();
    
    struct VideoFrame {
        QImage image;
        qint64 pts;
    };
    
    struct AudioFrame {
        QByteArray data;
        int samples;
        qint64 pts;
    };
    
    std::thread m_encodingThread;
    std::atomic<bool> m_stopThread{false};
    std::mutex m_queueMutex;
    std::condition_variable m_queueCond;
    std::queue<VideoFrame> m_videoQueue;
    std::queue<AudioFrame> m_audioQueue;
    std::mutex m_writeMutex;

    // Pre-roll: buffer audio/video during async start so none is lost
    std::mutex m_preRollMutex;
    std::queue<VideoFrame> m_preRollVideo;
    std::queue<AudioFrame> m_preRollAudio;
    static constexpr size_t kMaxPreRollVideoFrames = 90;   // ~3 sec at 30 fps
    static constexpr size_t kMaxPreRollAudioChunks = 300;  // ~3 sec at 10 ms
    void flushPreRollToQueues();

    // Cleanup
    void cleanup();
};

} // namespace Core
