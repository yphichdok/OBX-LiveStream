#include "CaptureManager.h"
#include "VideoFrameProcessor.h"
#include <QDebug>
#include <QUuid>
#include <mutex>

namespace Core {

CaptureManager::CaptureManager(QObject* parent)
    : QObject(parent)
{
    m_videoProcessingThread = new QThread(this);
    m_videoProcessor = new VideoFrameProcessor();
    m_videoProcessor->m_captureManager = this;
    m_videoProcessor->moveToThread(m_videoProcessingThread);
    m_videoProcessingThread->start();
}

CaptureManager::~CaptureManager() {
    if (m_videoProcessingThread && m_videoProcessingThread->isRunning()) {
        m_videoProcessingThread->quit();
        m_videoProcessingThread->wait(2000);
    }
    // Force-stop all captures regardless of shared reference count.
    while (!m_captures.isEmpty()) {
        const QString id = m_captures.firstKey();
        m_captures[id].refCount = 1;
        stopCapture(id);
    }
}

QString CaptureManager::startVideoCapture(const QString& deviceId, int width, int height, int fps) {
    // Reuse an existing identical capture to avoid opening the same camera multiple times.
    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        auto& existing = it.value();
        if (existing.type == CaptureInfo::Video &&
            existing.sourceId == deviceId &&
            existing.width == width &&
            existing.height == height &&
            existing.fps == fps) {
            existing.refCount++;
            qDebug() << "CaptureManager: Reusing video capture" << it.key()
                     << "for device" << deviceId << "(refCount =" << existing.refCount << ")";
            return it.key();
        }
    }

    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Video;
    info.sourceId = deviceId;
    info.width = width;
    info.height = height;
    info.fps = fps;
    info.refCount = 1;
    info.videoCapture = std::make_shared<VideoCapture>();
    
    // Initialize filters
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    info.specialFilter = std::make_shared<SpecialEffectsFilter>();
    info.qualityFilter = std::make_shared<QualityEnhanceFilter>();
    
    // Connect frame updates
    connect(info.videoCapture.get(), &VideoCapture::frameReady, m_videoProcessor, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_videoProcessor->processFrame(captureId, frame);
        }
    }, Qt::QueuedConnection);
    
    // Start capture
    if (info.videoCapture->start(deviceId, width, height, fps)) {
        CaptureInfo& stored = m_captures[captureId] = std::move(info);
        m_videoProcessor->registerCapture(captureId, stored.skinFilter, stored.colorFilter,
            stored.lightFilter, stored.specialFilter, stored.qualityFilter);
        emit captureStarted(captureId);
        qDebug() << "CaptureManager: Started video capture" << captureId << "for device" << deviceId;
        return captureId;
    } else {
        qWarning() << "CaptureManager: Failed to start video capture for device" << deviceId;
        return QString();
    }
}

QString CaptureManager::startScreenCapture(int displayId, const QRect& region, int fps) {
    // Reuse an existing identical screen capture when possible.
    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        auto& existing = it.value();
        if (existing.type == CaptureInfo::Screen &&
            existing.sourceId == QString::number(displayId) &&
            existing.region == region &&
            existing.fps == fps) {
            existing.refCount++;
            qDebug() << "CaptureManager: Reusing screen capture" << it.key()
                     << "for display" << displayId << "(refCount =" << existing.refCount << ")";
            return it.key();
        }
    }

    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Screen;
    info.sourceId = QString::number(displayId);
    info.region = region;
    info.fps = fps;
    info.refCount = 1;
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    // Initialize filters
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    info.qualityFilter = std::make_shared<QualityEnhanceFilter>();
    
    // Connect updates
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, m_videoProcessor, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_videoProcessor->processFrame(captureId, frame);
        }
    }, Qt::QueuedConnection);

    connect(info.screenCapture.get(), &ScreenCapture::hardwareFrameReady, this, [this, captureId](void* pixelBuffer) {
        if (m_captures.contains(captureId)) {
            auto& cpInfo = m_captures[captureId];
            { std::lock_guard<std::mutex> lock(m_frameMutex); cpInfo.lastHardwareFrame = pixelBuffer; }
            emit hardwareFrameUpdated(captureId, pixelBuffer);
        }
    });

    connect(info.screenCapture.get(), &ScreenCapture::audioReady, this, [this, captureId](const QByteArray& data, int sampleCount) {
        if (m_captures.contains(captureId)) {
            emit audioUpdated(captureId, data, sampleCount);
        }
    });
    
    // Start capture (sync - can block; prefer startScreenCaptureAsync)
    if (info.screenCapture->start(displayId, region, fps)) {
        CaptureInfo& stored = m_captures[captureId] = std::move(info);
        m_videoProcessor->registerCapture(captureId, stored.skinFilter, stored.colorFilter,
            stored.lightFilter, nullptr, stored.qualityFilter);
        emit captureStarted(captureId);
        qDebug() << "CaptureManager: Started screen capture" << captureId << "for display" << displayId;
        return captureId;
    } else {
        qWarning() << "CaptureManager: Failed to start screen capture for display" << displayId;
        return QString();
    }
}

void CaptureManager::startScreenCaptureAsync(int displayId, const QRect& region, int fps, std::function<void(QString)> callback) {
    // Reuse an existing identical screen capture when possible.
    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        auto& existing = it.value();
        if (existing.type == CaptureInfo::Screen &&
            existing.sourceId == QString::number(displayId) &&
            existing.region == region &&
            existing.fps == fps) {
            existing.refCount++;
            qDebug() << "CaptureManager: Reusing screen capture (async)" << it.key()
                     << "for display" << displayId << "(refCount =" << existing.refCount << ")";
            if (callback) callback(it.key());
            return;
        }
    }

    QString captureId = generateCaptureId();
    
    CaptureInfo info;
    info.type = CaptureInfo::Screen;
    info.sourceId = QString::number(displayId);
    info.region = region;
    info.fps = fps;
    info.refCount = 1;
    info.screenCapture = std::make_shared<ScreenCapture>();
    
    info.skinFilter = std::make_shared<SkinSmoothFilter>();
    info.colorFilter = std::make_shared<ColorGradingFilter>();
    info.lightFilter = std::make_shared<LightingFilter>();
    info.qualityFilter = std::make_shared<QualityEnhanceFilter>();
    
    connect(info.screenCapture.get(), &ScreenCapture::frameReady, m_videoProcessor, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            m_videoProcessor->processFrame(captureId, frame);
        }
    }, Qt::QueuedConnection);

    connect(info.screenCapture.get(), &ScreenCapture::hardwareFrameReady, this, [this, captureId](void* pixelBuffer) {
        if (m_captures.contains(captureId)) {
            auto& cpInfo = m_captures[captureId];
            { std::lock_guard<std::mutex> lock(m_frameMutex); cpInfo.lastHardwareFrame = pixelBuffer; }
            emit hardwareFrameUpdated(captureId, pixelBuffer);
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
            CaptureInfo& stored = mgr->m_captures[captureId] = std::move(info);
            mgr->m_videoProcessor->registerCapture(captureId, stored.skinFilter, stored.colorFilter,
                stored.lightFilter, nullptr, stored.qualityFilter);
            emit mgr->captureStarted(captureId);
            qDebug() << "CaptureManager: Started screen capture (async)" << captureId;
            if (callback) callback(captureId);
        } else {
            if (callback) callback(QString());
        }
    });
}

QString CaptureManager::startMediaPlayback(const QString& path, bool loop) {
    if (path.isEmpty()) return QString();

    for (auto it = m_captures.begin(); it != m_captures.end(); ++it) {
        auto& existing = it.value();
        if (existing.type == CaptureInfo::Media && existing.sourceId == path) {
            existing.refCount++;
            qDebug() << "CaptureManager: Reusing media capture" << it.key()
                     << "for path" << path << "(refCount =" << existing.refCount << ")";
            return it.key();
        }
    }

    QString captureId = generateCaptureId();
    CaptureInfo info;
    info.type = CaptureInfo::Media;
    info.sourceId = path;
    info.refCount = 1;
    info.mediaCapture = std::make_shared<MediaCapture>(this);

    info.mediaCapture->setLoop(loop);
    connect(info.mediaCapture.get(), &MediaCapture::frameReady, this, [this, captureId](const QImage& frame) {
        if (m_captures.contains(captureId)) {
            { std::lock_guard<std::mutex> lock(m_frameMutex); m_captures[captureId].lastFrame = frame; }
            emit frameUpdated(captureId);
        }
    });

    if (info.mediaCapture->start(path)) {
        m_captures[captureId] = std::move(info);
        emit captureStarted(captureId);
        qDebug() << "CaptureManager: Started media playback" << captureId;
        return captureId;
    }
    qWarning() << "CaptureManager: Failed to start media playback" << path;
    return QString();
}

void CaptureManager::stopCapture(const QString& captureId) {
    if (!m_captures.contains(captureId)) {
        return;
    }
    
    CaptureInfo& info = m_captures[captureId];
    if (info.refCount > 1) {
        info.refCount--;
        qDebug() << "CaptureManager: Released shared capture" << captureId
                 << "(refCount =" << info.refCount << ")";
        return;
    }
    
    if (info.videoCapture) {
        info.videoCapture->stop();
    }
    if (info.screenCapture) {
        info.screenCapture->stop();
    }
    if (info.mediaCapture) {
        info.mediaCapture->stop();
    }

    m_videoProcessor->unregisterCapture(captureId);
    m_captures.remove(captureId);
    emit captureStopped(captureId);
    
    qDebug() << "CaptureManager: Stopped capture" << captureId;
}

void CaptureManager::setLastFrame(const QString& captureId, const QImage& frame) {
    if (!m_captures.contains(captureId)) return;
    {
        std::lock_guard<std::mutex> lock(m_frameMutex);
        m_captures[captureId].lastFrame = frame;
    }
    emit frameUpdated(captureId);
}

QImage CaptureManager::getFrame(const QString& captureId) const {
    if (!m_captures.contains(captureId)) {
        return QImage();
    }
    std::lock_guard<std::mutex> lock(m_frameMutex);
    return m_captures[captureId].lastFrame;
}

void* CaptureManager::getHardwareFrame(const QString& captureId) const {
    if (!m_captures.contains(captureId)) {
        return nullptr;
    }
    std::lock_guard<std::mutex> lock(m_frameMutex);
    return m_captures[captureId].lastHardwareFrame;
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
    if (info.mediaCapture) {
        return info.mediaCapture->isPlaying();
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

void CaptureManager::setQualityEnhance(const QString& captureId, int strength, int lowLightBoost) {
    if (m_captures.contains(captureId)) {
        auto& info = m_captures[captureId];
        if (info.qualityFilter) {
            info.qualityFilter->setStrength(strength);
            info.qualityFilter->setLowLightBoost(lowLightBoost);
        }
    }
}

} // namespace Core
