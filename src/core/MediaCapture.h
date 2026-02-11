#pragma once

#include <QObject>
#include <QImage>
#include <QUrl>
#include <memory>

QT_FORWARD_DECLARE_CLASS(QMediaPlayer)
QT_FORWARD_DECLARE_CLASS(QVideoSink)
QT_FORWARD_DECLARE_CLASS(QVideoFrame)

namespace Core {

/**
 * @brief Captures video frames from a media file (MP4, MOV, etc.)
 *
 * Uses Qt Multimedia to decode and play video files, providing
 * frames for composition. Supports loop and optional audio (muted for capture).
 */
class MediaCapture : public QObject {
    Q_OBJECT

public:
    explicit MediaCapture(QObject* parent = nullptr);
    ~MediaCapture();

    /**
     * @brief Start playback from file path or URL
     */
    bool start(const QString& path);

    /**
     * @brief Stop playback
     */
    void stop();

    /**
     * @brief Get the latest video frame
     */
    QImage getFrame() const;

    /**
     * @brief Check if playing
     */
    bool isPlaying() const;

    /**
     * @brief Set loop mode
     */
    void setLoop(bool loop);

    /**
     * @brief Set playback rate (1.0 = normal)
     */
    void setPlaybackRate(qreal rate);

signals:
    void frameReady(const QImage& frame);

private slots:
    void onVideoFrameChanged(const QVideoFrame& frame);

private:
    std::unique_ptr<QMediaPlayer> m_player;
    std::unique_ptr<QVideoSink> m_sink;
    mutable QImage m_lastFrame;
    bool m_loop = true;
};

} // namespace Core
