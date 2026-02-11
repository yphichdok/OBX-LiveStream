#include "ScreenCapture.h"
#include <QDebug>
#include <QThread>

namespace Core {

class ScreenCapture::Impl {
public:
    void stop() {}
};

ScreenCapture::ScreenCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

ScreenCapture::~ScreenCapture() {
    stop();
}

QList<ScreenCapture::DisplayInfo> ScreenCapture::getAvailableDisplays() {
    qWarning() << "ScreenCapture: getAvailableDisplays not implemented on this platform";
    return {};
}

QList<ScreenCapture::ApplicationInfo> ScreenCapture::getRunningApplications() {
    qWarning() << "ScreenCapture: getRunningApplications not implemented on this platform";
    return {};
}

QList<ScreenCapture::WindowInfo> ScreenCapture::getWindows(const QString& bundleId) {
    Q_UNUSED(bundleId);
    qWarning() << "ScreenCapture: getWindows not implemented on this platform";
    return {};
}

bool ScreenCapture::start(int displayId, const QRect& captureRect, int fps) {
    Q_UNUSED(displayId);
    Q_UNUSED(captureRect);
    Q_UNUSED(fps);
    qWarning() << "ScreenCapture: start (display) not implemented on this platform";
    return false;
}

void ScreenCapture::startAsync(int displayId, const QRect& captureRect, int fps, std::function<void(bool)> callback) {
    // Simulate async failure
    QThread::create([callback]() {
        if (callback) callback(false);
    })->start();
}

bool ScreenCapture::startWindowCapture(int windowId, int fps) {
    Q_UNUSED(windowId);
    Q_UNUSED(fps);
    qWarning() << "ScreenCapture: startWindowCapture not implemented on this platform";
    return false;
}

bool ScreenCapture::startApplicationCapture(const QString& bundleId, int fps) {
    Q_UNUSED(bundleId);
    Q_UNUSED(fps);
    qWarning() << "ScreenCapture: startApplicationCapture not implemented on this platform";
    return false;
}

void ScreenCapture::stop() {
    m_isCapturing = false;
    if (m_impl) {
        m_impl->stop();
    }
}

void ScreenCapture::captureLoop() {
    // No-op
}

} // namespace Core
