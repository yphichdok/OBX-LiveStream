#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QThread>
#include <QImage>
#include <QRect>
#include <memory>
#include <functional>
#include "VideoCapture.h"
#include "ScreenCapture.h"
#include "AudioCapture.h"
#include "VideoFilters.h"
#include "MediaCapture.h"
#include <mutex>

namespace Core {

class VideoFrameProcessor;

/**
 * @brief Manages all capture devices (cameras, screens, audio)
 * 
 * Centralized manager that:
 * - Starts/stops capture devices
 * - Caches captured frames
 * - Provides frames to sources
 */
class CaptureManager : public QObject {
    Q_OBJECT

public:
    explicit CaptureManager(QObject* parent = nullptr);
    ~CaptureManager();

    /**
     * @brief Start capturing from a video device
     * @return Capture ID for retrieving frames
     */
    QString startVideoCapture(const QString& deviceId, int width = 1920, int height = 1080, int fps = 30);

    /**
     * @brief Start capturing from a screen (synchronous; can block on permission dialog)
     * @return Capture ID for retrieving frames
     */
    QString startScreenCapture(int displayId, const QRect& region = QRect(), int fps = 30);

    /**
     * @brief Start playing a media file (video) and provide frames for composition
     * @return Capture ID for retrieving frames
     */
    QString startMediaPlayback(const QString& path, bool loop = true);

    /**
     * @brief Start screen capture asynchronously (recommended; avoids main-thread block / crash when permission not granted)
     * @param callback Called on main thread with captureId if started, empty QString if failed
     */
    void startScreenCaptureAsync(int displayId, const QRect& region, int fps, std::function<void(QString)> callback);

    /**
     * @brief Stop a capture by ID
     */
    void stopCapture(const QString& captureId);

    /**
     * @brief Get latest frame from a capture
     */
    QImage getFrame(const QString& captureId) const;

    /**
     * @brief Get latest hardware-accelerated frame (macOS: CVPixelBufferRef)
     */
    void* getHardwareFrame(const QString& captureId) const;

    /**
     * @brief Check if capture is active
     */
    bool isCapturing(const QString& captureId) const;

    /**
     * @brief Get list of all active capture IDs
     */
    QStringList captureIds() const { return m_captures.keys(); }

    /**
     * @brief Thread-safe: set last frame for a capture (called by VideoFrameProcessor)
     */
    void setLastFrame(const QString& captureId, const QImage& frame);

    // Video Filter controls (applied per capture source)
    void setSkinSmoothing(const QString& captureId, int intensity);
    void setColorGrading(const QString& captureId, int brightness, int contrast, int saturation);
    void setLighting(const QString& captureId, int exposure, int gamma);
    void setSpecialEffects(const QString& captureId, int pink, int cinematic, bool mono, int grind);
    void setQualityEnhance(const QString& captureId, int strength, int lowLightBoost);

signals:
    void captureStarted(const QString& captureId);
    void captureStopped(const QString& captureId);
    void frameUpdated(const QString& captureId);
    void hardwareFrameUpdated(const QString& captureId, void* pixelBuffer);
    void audioUpdated(const QString& captureId, const QByteArray& data, int sampleCount);

private:
    struct CaptureInfo {
        enum Type { Video, Screen, Audio, Media };
        Type type;
        QString sourceId; // deviceId for Video, displayId (as string) for Screen
        int width = 0;
        int height = 0;
        int fps = 0;
        QRect region;
        int refCount = 1; // Shared by multiple scene sources when they use same capture settings
        std::shared_ptr<VideoCapture> videoCapture;
        std::shared_ptr<ScreenCapture> screenCapture;
        std::shared_ptr<MediaCapture> mediaCapture;
        QImage lastFrame;
        void* lastHardwareFrame = nullptr; // Retained CVPixelBufferRef or similar
        
        // Video Filters (Shared pointers to allow struct copying in QMap)
        std::shared_ptr<SkinSmoothFilter> skinFilter;
        std::shared_ptr<ColorGradingFilter> colorFilter;
        std::shared_ptr<LightingFilter> lightFilter;
        std::shared_ptr<SpecialEffectsFilter> specialFilter;
        std::shared_ptr<QualityEnhanceFilter> qualityFilter;
    };

    QString findCaptureIdByDeviceId(const QString& deviceId) const;
    QString findCaptureIdByDisplayId(int displayId) const;

    QMap<QString, CaptureInfo> m_captures;
    int m_nextCaptureId = 0;
    mutable std::mutex m_frameMutex;  // Protects lastFrame/lastHardwareFrame for render-thread reads

    QThread* m_videoProcessingThread = nullptr;
    VideoFrameProcessor* m_videoProcessor = nullptr;

    QString generateCaptureId();
};

} // namespace Core
