#pragma once

#include <QObject>
#include <QString>
#include <QImage>
#include <QByteArray>
#include <memory>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/avutil.h>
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
        H264,           // H.264/AVC
        H265,           // H.265/HEVC
        H264_VIDEOTOOLBOX,  // H.264 with VideoToolbox (macOS)
        H265_VIDEOTOOLBOX   // H.265 with VideoToolbox (macOS)
    };

    struct Settings {
        QString outputPath;
        int width = 1920;
        int height = 1080;
        int fps = 30;
        int videoBitrate = 5000000;  // 5 Mbps
        Codec codec = Codec::H264;
        
        int audioSampleRate = 48000;
        int audioChannels = 2;
        int audioBitrate = 256000;   // 256 kbps broadcast default
        QString audioInputDeviceId;  // Microphone device ID; empty means "default"
    };

    explicit Recorder(QObject* parent = nullptr);
    ~Recorder();

    /**
     * @brief Start recording with specified settings
     */
    bool start(const Settings& settings);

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
     * @brief Add audio data to the recording
     * @param data PCM audio data (16-bit signed, interleaved)
     * @param samples Number of samples per channel
     * @param timestamp Audio timestamp in milliseconds
     */
    void addAudioData(const QByteArray& data, int samples, qint64 timestamp);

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
    Settings m_settings;
    qint64 m_duration = 0;
    qint64 m_startTime = 0;
    
    // FFmpeg contexts
    AVFormatContext* m_formatCtx = nullptr;
    AVCodecContext* m_videoCodecCtx = nullptr;
    AVCodecContext* m_audioCodecCtx = nullptr;
    AVStream* m_videoStream = nullptr;
    AVStream* m_audioStream = nullptr;
    SwsContext* m_swsCtx = nullptr;
    SwrContext* m_swrCtx = nullptr;
    AVFrame* m_videoFrame = nullptr;
    AVFrame* m_audioFrame = nullptr;
    
    qint64 m_videoFrameCount = 0;
    qint64 m_submittedFrameCount = 0;
    qint64 m_audioSampleCount = 0;
    
    // Initialization
    bool initFFmpeg();
    bool initVideoEncoder();
    bool initAudioEncoder();
    
    // Encoding
    bool encodeVideoFrame(const QImage& frame, qint64 pts);
    bool encodeAudioSamples(const QByteArray& data, int samples, qint64 pts);
    
    // Encoding thread
    void processEncoding();
    
    struct VideoFrame {
        QImage image;
        qint64 pts;
    };
    
    std::thread m_encodingThread;
    std::atomic<bool> m_stopThread{false};
    std::mutex m_queueMutex;
    std::condition_variable m_queueCond;
    std::queue<VideoFrame> m_videoQueue;
    std::mutex m_writeMutex;

    // Cleanup
    void cleanup();
};

} // namespace Core
