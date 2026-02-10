#pragma once

#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QImage>
#include <QTimer>
#include <memory>

namespace Core { class SceneCompositor; }

namespace UI {

/**
 * @brief OpenGL-based preview widget for real-time scene rendering
 * 
 * Displays the composited scene output in real-time with
 * hardware acceleration.
 */
class PreviewWidget : public QOpenGLWidget, protected QOpenGLFunctions {
    Q_OBJECT

public:
    explicit PreviewWidget(QWidget* parent = nullptr);
    ~PreviewWidget();

    /**
     * @brief Update the preview with a new frame
     */
    void updateFrame(const QImage& frame);

    /**
     * @brief Set preview frame rate
     */
    void setFrameRate(int fps);
    int frameRate() const { return m_fps; }

    /**
     * @brief Enable/disable aspect ratio preservation
     */
    void setKeepAspectRatio(bool keep) { m_keepAspectRatio = keep; update(); }
    bool keepsAspectRatio() const { return m_keepAspectRatio; }

    /**
     * @brief Show FPS counter
     */
    void setShowFPS(bool show) { m_showFPS = show; }
    bool showsFPS() const { return m_showFPS; }

    /**
     * @brief Get current rendering FPS
     */
    double currentFPS() const { return m_currentFPS; }

signals:
    void fpsChanged(double fps);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    
    QImage m_currentFrame;
    QRect calculateDrawRect() const;

private:
    int m_fps = 30;
    bool m_keepAspectRatio = true;
    bool m_showFPS = false;
    
    // FPS tracking
    double m_currentFPS = 0.0;
    qint64 m_lastFrameTime = 0;
    int m_frameCount = 0;
    qint64 m_fpsUpdateTime = 0;
    
    // OpenGL resources
    GLuint m_texture = 0;
    GLuint m_vao = 0;
    GLuint m_vbo = 0;
    GLuint m_shaderProgram = 0;
    
    void setupShaders();
    void setupGeometry();
    void uploadTexture();
    void drawFrame();
    void drawFPS();
    void updateFPS();

    std::shared_ptr<Core::SceneCompositor> m_compositor;

public:
    void setCompositor(std::shared_ptr<Core::SceneCompositor> compositor);
};

} // namespace UI
