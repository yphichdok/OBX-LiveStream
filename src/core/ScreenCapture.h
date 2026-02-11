#pragma once

#include <QObject>
#include <QImage>
#include <QRect>
#include <QString>
#include <QList>
#include <memory>
#include <functional>

namespace Core {

/**
 * @brief Handles screen/display capture
 * 
 * Captures screen content using platform-specific APIs.
 * On macOS: CGDisplayStream
 * On Windows: DXGI Desktop Duplication
 * On Linux: X11/Wayland
 */
class ScreenCapture : public QObject {
    Q_OBJECT

public:
    enum class CaptureMode {
        Display,      // Full display or region
        Window,       // Specific window
        Application   // All windows from an app
    };

    struct DisplayInfo {
        int displayId;
        QString name;
        QRect geometry;
        bool isPrimary;
    };

    struct WindowInfo {
        int windowId;
        QString title;
        QString appName;
        QString bundleId;
        QRect bounds;
        bool isOnScreen;
    };

    struct ApplicationInfo {
        QString bundleId;
        QString name;
        int processId;
    };

    explicit ScreenCapture(QObject* parent = nullptr);
    ~ScreenCapture();

    /**
     * @brief Get list of available displays
     */
    static QList<DisplayInfo> getAvailableDisplays();

    /**
     * @brief Get list of running applications
     */
    static QList<ApplicationInfo> getRunningApplications();

    /**
     * @brief Get list of windows (optionally filtered by app)
     * @param bundleId Optional bundle ID to filter by app
     */
    static QList<WindowInfo> getWindows(const QString& bundleId = "");

    /**
     * @brief Start capturing from specified display
     * @param displayId Display identifier
     * @param captureRect Region to capture (empty = full display)
     * @param fps Desired frame rate
     * @return true if started successfully
     */
    bool start(int displayId, const QRect& captureRect = QRect(), int fps = 30);

    /**
     * @brief Start capturing from display asynchronously (avoids blocking main thread / permission dialog deadlock)
     * @param callback Called on main thread with true if started, false if failed (e.g. no permission)
     */
    void startAsync(int displayId, const QRect& captureRect, int fps, std::function<void(bool)> callback);

    /**
     * @brief Start capturing a specific window
     * @param windowId Window identifier
     * @param fps Desired frame rate
     */
    bool startWindowCapture(int windowId, int fps = 30);

    /**
     * @brief Start capturing all windows from an application
     * @param bundleId Application bundle identifier
     * @param fps Desired frame rate
     */
    bool startApplicationCapture(const QString& bundleId, int fps = 30);

    /**
     * @brief Stop capturing
     */
    void stop();

    /**
     * @brief Check if currently capturing
     */
    bool isCapturing() const { return m_isCapturing; }

    /**
     * @brief Get current capture region
     */
    QRect captureRegion() const { return m_captureRect; }

signals:
    /**
     * @brief Emitted when a new hardware-accelerated frame is available (macOS: CVPixelBufferRef)
     */
    void hardwareFrameReady(void* pixelBuffer);
    /**
     * @brief Emitted when a new frame is available
     */
    void frameReady(const QImage& frame);

    /**
     * @brief Emitted when new audio data is available
     */
    void audioReady(const QByteArray& data, int sampleCount);

    /**
     * @brief Emitted on capture error
     */
    void error(const QString& message);

private:
    bool m_isCapturing = false;
    CaptureMode m_captureMode = CaptureMode::Display;
    int m_currentDisplay = -1;
    int m_currentWindow = -1;
    QString m_currentApp;
    QRect m_captureRect;
    
    // Platform-specific implementation pointer
    class Impl;
    std::unique_ptr<Impl> m_impl;

    void captureLoop();
};

} // namespace Core
