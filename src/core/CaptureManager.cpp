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
    info.sourceId = deviceId;
    info.videoCapture = std::make_shared<VideoCapture>();
    
    // Initialize filters
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    info.specialFilter = std::make_shared<SpecialEffectsFilter>();
    
    // Connect frame updates
    connect(info.videoCapture.get(), &VideoCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            QImage filteredFrame = frame;
            auto& cpInfo = m_captures[captureId];
            
            // Apply filters in order
            if (cpInfo.lightFilter) cpInfo.lightFilter->process(filteredFrame);
            if (cpInfo.colorFilter) cpInfo.colorFilter->process(filteredFrame);
            if (cpInfo.skinFilter) cpInfo.skinFilter->process(filteredFrame);
            if (cpInfo.specialFilter) cpInfo.specialFilter->process(filteredFrame);
            
            cpInfo.lastFrame = filteredFrame;
            emit frameUpdated(captureId);
        }
    });
    
    // Start capture
    if (info.videoCapture->start(deviceId, width, height, fps)) {
        m_captures[captureId] = std::move(info);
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
    info.sourceId = QString::number(displayId);
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    // Initialize filters
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    
    // Connect updates
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            QImage filteredFrame = frame;
            auto& cpInfo = m_captures[captureId];
            
            if (cpInfo.lightFilter) cpInfo.lightFilter->process(filteredFrame);
            if (cpInfo.colorFilter) cpInfo.colorFilter->process(filteredFrame);
            if (cpInfo.skinFilter) cpInfo.skinFilter->process(filteredFrame);
            
            cpInfo.lastFrame = filteredFrame;
            emit frameUpdated(captureId);
        }
    });

    connect(info.screenCapture.get(), &ScreenCapture::audioReady, this, [this, captureId](const QByteArray& data, int sampleCount) {
        if (m_captures.contains(captureId)) {
            emit audioUpdated(captureId, data, sampleCount);
        }
    });
    
    // Start capture (sync - can block; prefer startScreenCaptureAsync)
    if (info.screenCapture->start(displayId, region, fps)) {
        m_captures[captureId] = std::move(info);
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
    info.sourceId = QString::number(displayId);
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            QImage filteredFrame = frame;
            auto& cpInfo = m_captures[captureId];
            
            if (cpInfo.lightFilter) cpInfo.lightFilter->process(filteredFrame);
            if (cpInfo.colorFilter) cpInfo.colorFilter->process(filteredFrame);
            if (cpInfo.skinFilter) cpInfo.skinFilter->process(filteredFrame);
            
            cpInfo.lastFrame = filteredFrame;
            emit frameUpdated(captureId);
        }
    });
    
    connect(info.screenCapture.get(), &ScreenCapture::audioReady, this, [this, captureId](const QByteArray& data, int sampleCount) {
        if (m_captures.contains(captureId)) {
            emit audioUpdated(captureId, data, sampleCount);
        }
    });
    
    CaptureManager* mgr = this;
    info.screenCapture->startAsync(displayId, region, fps, [mgr, captureId, info = std::move(info), callback](bool ok) mutable {
        if (ok) {
            mgr->m_captures[captureId] = std::move(info);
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

QString CaptureManager::findCaptureIdByDeviceId(const QString& deviceId) const {
    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        if (it.value().type == CaptureInfo::Video && it.value().sourceId == deviceId) {
            return it.key();
        }
    }
    return QString();
}

QString CaptureManager::findCaptureIdByDisplayId(int displayId) const {
    QString idStr = QString::number(displayId);
    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        if (it.value().type == CaptureInfo::Screen && it.value().sourceId == idStr) {
            return it.key();
        }
    }
    return QString();
}

QString CaptureManager::generateCaptureId() {
    return QString("capture_%1").arg(m_nextCaptureId++);
}

void CaptureManager::setSkinSmoothing(const QString& captureId, int intensity) {
    if (m_captures.contains(captureId)) {
        auto& info = m_captures[captureId];
        if (info.skinFilter) info.skinFilter->setIntensity(intensity);
    }
}

void CaptureManager::setColorGrading(const QString& captureId, int brightness, int contrast, int saturation) {
    if (m_captures.contains(captureId)) {
        auto& info = m_captures[captureId];
        if (info.colorFilter) {
            info.colorFilter->setBrightness(brightness);
            info.colorFilter->setContrast(contrast);
            info.colorFilter->setSaturation(saturation);
        }
    }
}

void CaptureManager::setLighting(const QString& captureId, int exposure, int gamma) {
    if (m_captures.contains(captureId)) {
        auto& info = m_captures[captureId];
        if (info.lightFilter) {
            info.lightFilter->setExposure(exposure);
            info.lightFilter->setGamma(gamma);
        }
    }
}

void CaptureManager::setSpecialEffects(const QString& captureId, int pink, int cinematic, bool mono, int grind) {
    if (m_captures.contains(captureId)) {
        auto& info = m_captures[captureId];
        if (info.specialFilter) {
            info.specialFilter->setWarmPink(pink);
            info.specialFilter->setCinematic(cinematic);
            info.specialFilter->setMono(mono);
            info.specialFilter->setGrind(grind);
        }
    }
}

} // namespace Core
