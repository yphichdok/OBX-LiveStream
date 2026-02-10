#pragma once

#include <QObject>
#include <QImage>
#include <QString>
#include <QList>
#include <memory>

namespace Core {

/**
 * @brief Represents a video capture device (webcam)
 * 
 * Handles webcam enumeration and frame capture using platform-specific APIs.
 * On macOS: AVFoundation
 * On Windows: DirectShow/Media Foundation
 * On Linux: V4L2
 */
class VideoCapture : public QObject {
    Q_OBJECT

public:
    struct DeviceInfo {
        QString id;
        QString name;
        QString description;
    };

    explicit VideoCapture(QObject* parent = nullptr);
    ~VideoCapture();

    /**
     * @brief Get list of available video capture devices
     */
    static QList<DeviceInfo> getAvailableDevices();

    /**
     * @brief Start capturing from specified device
     * @param deviceId Device identifier
     * @param width Desired width
     * @param height Desired height
     * @param fps Desired frame rate
     * @return true if started successfully
     */
    bool start(const QString& deviceId, int width = 1920, int height = 1080, int fps = 30);

    /**
     * @brief Stop capturing
     */
    void stop();

    /**
     * @brief Check if currently capturing
     */
    bool isCapturing() const { return m_isCapturing; }

    /**
     * @brief Get current frame dimensions
     */
    QSize frameSize() const { return m_frameSize; }

signals:
    /**
     * @brief Emitted when a new frame is available
     */
    void frameReady(const QImage& frame);

    /**
     * @brief Emitted on capture error
     */
    void error(const QString& message);

private:
    bool m_isCapturing = false;
    QSize m_frameSize;
    QString m_currentDevice;
    
    // Platform-specific implementation pointer
    class Impl;
    std::unique_ptr<Impl> m_impl;

    void captureLoop();
};

} // namespace Core
