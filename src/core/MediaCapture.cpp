#include "MediaCapture.h"
#include <QMediaPlayer>
#include <QVideoSink>
#include <QVideoFrame>
#include <QFileInfo>
#include <QDebug>

namespace Core {

MediaCapture::MediaCapture(QObject* parent)
    : QObject(parent)
{
    m_sink = std::make_unique<QVideoSink>(this);
    m_player = std::make_unique<QMediaPlayer>(this);

    m_player->setVideoSink(m_sink.get());

    connect(m_sink.get(), &QVideoSink::videoFrameChanged,
            this, &MediaCapture::onVideoFrameChanged);
}

MediaCapture::~MediaCapture() {
    stop();
}

bool MediaCapture::start(const QString& path) {
    if (path.isEmpty()) return false;

    QUrl url;
    if (QFileInfo::exists(path)) {
        url = QUrl::fromLocalFile(path);
    } else {
        url = QUrl(path);
    }

    m_player->setSource(url);
    m_player->setLoops(m_loop ? QMediaPlayer::Infinite : QMediaPlayer::Once);
    m_player->play();

    qDebug() << "MediaCapture: started" << path;
    return true;
}

void MediaCapture::stop() {
    m_player->stop();
    m_lastFrame = QImage();
}

QImage MediaCapture::getFrame() const {
    return m_lastFrame;
}

bool MediaCapture::isPlaying() const {
    return m_player->playbackState() == QMediaPlayer::PlayingState;
}

void MediaCapture::setLoop(bool loop) {
    m_loop = loop;
    if (m_player->source().isValid()) {
        m_player->setLoops(m_loop ? QMediaPlayer::Infinite : QMediaPlayer::Once);
    }
}

void MediaCapture::setPlaybackRate(qreal rate) {
    m_player->setPlaybackRate(rate);
}

void MediaCapture::onVideoFrameChanged(const QVideoFrame& frame) {
    if (!frame.isValid()) return;
    QImage img = frame.toImage();
    if (!img.isNull()) {
        m_lastFrame = img;
        emit frameReady(img);
    }
}

} // namespace Core
