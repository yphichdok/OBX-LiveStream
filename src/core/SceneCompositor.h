#pragma once

#include <QObject>
#include <QImage>
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QScopedPointer>
#include <memory>
#include "Scene.h"

namespace Core {

/**
 * @brief GPU-accelerated scene compositor
 * 
 * Composites multiple sources from a scene into a single output frame
 * using OpenGL for hardware acceleration.
 */
class SceneCompositorPrivate;

class SceneCompositor : public QObject, public QOpenGLFunctions {
    Q_OBJECT
    Q_DISABLE_COPY(SceneCompositor)

public:
    explicit SceneCompositor(QObject* parent = nullptr);
    ~SceneCompositor();

    /**
     * @brief Set the current scene to composite
     */
    void setScene(std::shared_ptr<Scene> scene);

    /**
     * @brief Get current scene
     */
    std::shared_ptr<Scene> currentScene() const { return m_currentScene; }

    /**
     * @brief Composite the current scene into a single frame
     * @return Composited output image
     */
    QImage composite(class CaptureManager* captureManager = nullptr);

    /**
     * @brief Set output resolution
     */
    void setOutputSize(const QSize& size);
    QSize outputSize() const { return m_outputSize; }

    /**
     * @brief Set background color
     */
    void setBackgroundColor(const QColor& color) { m_backgroundColor = color; }
    QColor backgroundColor() const { return m_backgroundColor; }

    /**
     * @brief Enable/disable GPU acceleration
     */
    void setUseGPU(bool enable) { m_useGPU = enable; }
    bool usesGPU() const { return m_useGPU; }

signals:
    void frameComposited(const QImage& frame);
    void error(const QString& message);

private:
    std::shared_ptr<Scene> m_currentScene;
    QSize m_outputSize{1920, 1080};
    QColor m_backgroundColor{Qt::black};
    bool m_useGPU = true;
    
    // Reusable buffer for CPU compositing
    QImage m_compositionBuffer;
    
    // GPU resources (optional; currently compositing is CPU)
    SceneCompositorPrivate* m_d;
    
    // Composite methods
    QImage compositeCPU(class CaptureManager* captureManager = nullptr);
    QImage compositeGPU(class CaptureManager* captureManager = nullptr);
    
    void initializeGL();
    void cleanupGL();
};

} // namespace Core
