#include "CaptureManager.h"
#include <QDebug>
#include <QUuid>

namespace Core {

CaptureManager::CaptureManager(QObject* parent)
    : QObject(parent)
{
}

CaptureManager::~CaptureManager() {
    // Stop all captures
    for (const QString& id : m_captures.keys()) {
        stopCapture(id);
    }
}

QString CaptureManager::startVideoCapture(const QString& deviceId, int width, int height, int fps) {
    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Video;
    info.videoCapture = std::make_shared<VideoCapture>();
    
    // Connect frame updates
    connect(info.videoCapture.get(), &VideoCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_captures[captureId].lastFrame = frame;
            emit frameUpdated(captureId);
        }
    });
    
    // Start capture
    if (info.videoCapture->start(deviceId, width, height, fps)) {
        m_captures[captureId] = info;
        emit captureStarted(captureId);
        qDebug() << "CaptureManager: Started video capture" << captureId << "for device" << deviceId;
        return captureId;
    } else {
        qWarning() << "CaptureManager: Failed to start video capture for device" << deviceId;
        return QString();
    }
}

QString CaptureManager::startScreenCapture(int displayId, const QRect& region, int fps) {
    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Screen;
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    // Connect frame updates
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_captures[captureId].lastFrame = frame;
            emit frameUpdated(captureId);
        }
    });
    
    // Start capture (sync - can block; prefer startScreenCaptureAsync)
    if (info.screenCapture->start(displayId, region, fps)) {
        m_captures[captureId] = info;
        emit captureStarted(captureId);
        qDebug() << "CaptureManager: Started screen capture" << captureId << "for display" << displayId;
        return captureId;
    } else {
        qWarning() << "CaptureManager: Failed to start screen capture for display" << displayId;
        return QString();
    }
}

void CaptureManager::startScreenCaptureAsync(int displayId, const QRect& region, int fps, std::function<void(QString)> callback) {
    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Screen;
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_captures[captureId].lastFrame = frame;
            emit frameUpdated(captureId);
        }
    });
    
    CaptureManager* mgr = this;
    info.screenCapture->startAsync(displayId, region, fps, [mgr, captureId, info, callback](bool ok) mutable {
        if (ok) {
            mgr->m_captures[captureId] = info;
            emit mgr->captureStarted(captureId);
            qDebug() << "CaptureManager: Started screen capture (async)" << captureId;
            if (callback) callback(captureId);
        } else {
            if (callback) callback(QString());
        }
    });
}

void CaptureManager::stopCapture(const QString& captureId) {
    if (!m_captures.contains(captureId)) {
        return;
    }
    
    CaptureInfo& info = m_captures[captureId];
    
    if (info.videoCapture) {
        info.videoCapture->stop();
    }
    if (info.screenCapture) {
        info.screenCapture->stop();
    }
    
    m_captures.remove(captureId);
    emit captureStopped(captureId);
    
    qDebug() << "CaptureManager: Stopped capture" << captureId;
}

QImage CaptureManager::getFrame(const QString& captureId) const {
    if (!m_captures.contains(captureId)) {
        return QImage();
    }
    
    return m_captures[captureId].lastFrame;
}

bool CaptureManager::isCapturing(const QString& captureId) const {
    if (!m_captures.contains(captureId)) {
        return false;
    }
    
    const CaptureInfo& info = m_captures[captureId];
    
    if (info.videoCapture) {
        return info.videoCapture->isCapturing();
    }
    if (info.screenCapture) {
        return info.screenCapture->isCapturing();
    }
    
    return false;
}

QString CaptureManager::generateCaptureId() {
    return QString("capture_%1").arg(m_nextCaptureId++);
}

} // namespace Core
