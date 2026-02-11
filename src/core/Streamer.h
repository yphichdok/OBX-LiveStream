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
 * @brief RTMP/FLV live stream output via FFmpeg
 *
 * Streams the same program output (video + audio) to Facebook, YouTube,
 * Twitch, or any RTMP server. Uses FLV format over RTMP.
 */
class Streamer : public QObject {
    Q_OBJECT

public:
    struct Settings {
        QString streamUrl;       // Full RTMP URL (e.g. rtmp://a.rtmp.youtube.com/live2/STREAM_KEY)
        int width = 1920;
        int height = 1080;
        int fps = 30;
        int videoBitrate = 4500000;  // 4.5 Mbps typical for live
        int audioSampleRate = 48000;
        int audioChannels = 2;
        int audioBitrate = 256000;
        QString audioInputDeviceId;
    };

    explicit Streamer(QObject* parent = nullptr);
    ~Streamer();

    bool start(const Settings& settings);
    void stop();
    bool isStreaming() const { return m_isStreaming; }

    void addVideoFrame(const QImage& frame, qint64 timestamp);
    void addAudioData(const QByteArray& data, int samples, qint64 timestamp);

    qint64 duration() const { return m_duration; }

signals:
    void started();
    void stopped();
    void reconnecting(int attempt);
    void durationChanged(qint64 durationMs);
    void error(const QString& message);

private:
    bool m_isStreaming = false;
    Settings m_settings;
    qint64 m_duration = 0;
    qint64 m_startTime = 0;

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

    bool initFFmpeg();
    bool initVideoEncoder();
    bool initAudioEncoder();
    bool encodeVideoFrame(const QImage& frame, qint64 pts);
    bool encodeAudioSamples(const QByteArray& data, int samples, qint64 pts);

    void processEncoding();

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
    AVAudioFifo* m_audioFifo = nullptr;

    std::atomic<bool> m_reconnecting{false};
    int m_maxReconnectAttempts = 10;
    int m_reconnectAttempts = 0;
    qint64 m_lastReconnectTime = 0;

    void cleanup();
    void triggerReconnection();
};

} // namespace Core
