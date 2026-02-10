#include "SceneCompositor.h"
#include <QPainter>
#include <QPainterPath>
#include <QDebug>

namespace Core {

// Optional GPU resources holder (forward declared in header)
class SceneCompositorPrivate {
public:
    void initialize() {}
    void cleanup() {}
};

SceneCompositor::SceneCompositor(QObject* parent)
    : QObject(parent)
    , m_d(new SceneCompositorPrivate())
{
}

SceneCompositor::~SceneCompositor() {
    cleanupGL();
    delete m_d;
}

void SceneCompositor::setScene(std::shared_ptr<Scene> scene) {
    m_currentScene = scene;
    qDebug() << "Compositor: scene set to" << (scene ? scene->name() : "null");
}

void SceneCompositor::setOutputSize(const QSize& size) {
    m_outputSize = size;
    qDebug() << "Compositor: output size set to" << size;
}

QImage SceneCompositor::composite(CaptureManager* captureManager) {
    if (!m_currentScene) {
        // No scene, return black frame
        QImage frame(m_outputSize, QImage::Format_RGB888);
        frame.fill(m_backgroundColor);
        return frame;
    }
    
    // Use CPU or GPU compositing based on setting
    // Pass captureManager to compositeCPU
    return compositeCPU(captureManager);
}

QImage SceneCompositor::compositeCPU(CaptureManager* captureManager) {
    // Reuse buffer if size matches, otherwise recreate
    if (m_compositionBuffer.size() != m_outputSize || m_compositionBuffer.format() != QImage::Format_ARGB32) {
        m_compositionBuffer = QImage(m_outputSize, QImage::Format_ARGB32);
    }
    
    // Clear buffer
    m_compositionBuffer.fill(m_backgroundColor);
    
    if (!m_currentScene) {
        return m_compositionBuffer;
    }
    
    // Render each source in order (bottom to top)
    QPainter painter(&m_compositionBuffer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    
    const auto sources = m_currentScene->sources();
    for (const auto& source : sources) {
        if (!source->isVisible()) {
            continue;
        }
        
        // Render source with capture manager
        QImage sourceImage = source->render(captureManager);
        
        // Apply crop if specified
        QRect cropRect = source->data("cropRect").toRect();
        if (!cropRect.isEmpty() && !sourceImage.isNull()) {
            // Ensure crop rect is within image bounds
            QRect imageBounds(0, 0, sourceImage.width(), sourceImage.height());
            QRect validCrop = cropRect.intersected(imageBounds);
            if (!validCrop.isEmpty()) {
                sourceImage = sourceImage.copy(validCrop);
            }
        }
        
        // Apply opacity
        painter.setOpacity(source->opacity());
        
        const QRect bounds = source->bounds();
        QString frameShape = source->data("frameShape").toString();
        int cornerRadius = source->data("frameCornerRadius").toInt();
        
        painter.save();
        
        if (frameShape == "ellipse") {
            QPainterPath path;
            path.addEllipse(bounds);
            painter.setClipPath(path);
            painter.drawImage(bounds, sourceImage);
        } else if (frameShape == "circle") {
            int side = qMin(bounds.width(), bounds.height());
            int cx = bounds.center().x(), cy = bounds.center().y();
            QRect circleRect(cx - side / 2, cy - side / 2, side, side);
            QPainterPath path;
            path.addEllipse(circleRect);
            painter.setClipPath(path);
            painter.drawImage(circleRect, sourceImage);
        } else if (frameShape == "rounded" && cornerRadius > 0) {
            int r = qMin(cornerRadius, qMin(bounds.width(), bounds.height()) / 2);
            QPainterPath path;
            path.addRoundedRect(bounds, r, r);
            painter.setClipPath(path);
            painter.drawImage(bounds, sourceImage);
        } else {
            painter.drawImage(bounds, sourceImage);
        }
        
        painter.restore();
    }
    
    painter.end();
    
    // Convert to RGB if needed
    // Note: optimization - we keep ARGB internally for composition, but could convert here if needed
    // keeping ARGB is faster if the consumer supports it
    
    emit frameComposited(m_compositionBuffer);
    return m_compositionBuffer;
}

QImage SceneCompositor::compositeGPU() {
    // TODO: Implement OpenGL-accelerated compositing
    // For now, fall back to CPU
    return compositeCPU();
}

void SceneCompositor::initializeGL() {
    // No GL context when used as QObject; GPU path not used yet
    m_d->initialize();
    qDebug() << "Compositor: initialized";
}

void SceneCompositor::cleanupGL() {
    m_d->cleanup();
}

} // namespace Core
