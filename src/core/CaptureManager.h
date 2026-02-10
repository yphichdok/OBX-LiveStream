#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QImage>
#include <QRect>
#include <memory>
#include <functional>
#include "VideoCapture.h"
#include "ScreenCapture.h"
#include "AudioCapture.h"

namespace Core {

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
     * @brief Check if capture is active
     */
    bool isCapturing(const QString& captureId) const;

signals:
    void captureStarted(const QString& captureId);
    void captureStopped(const QString& captureId);
    void frameUpdated(const QString& captureId);

private:
    struct CaptureInfo {
        enum Type { Video, Screen, Audio };
        Type type;
        std::shared_ptr<VideoCapture> videoCapture;
        std::shared_ptr<ScreenCapture> screenCapture;
        QImage lastFrame;
    };

    QMap<QString, CaptureInfo> m_captures;
    int m_nextCaptureId = 0;

    QString generateCaptureId();
};

} // namespace Core
