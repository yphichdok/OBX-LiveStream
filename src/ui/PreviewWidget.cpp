#define GL_SILENCE_DEPRECATION
#include "PreviewWidget.h"
#include "../core/SceneCompositor.h"
#include <QPainter>
#include <QDateTime>
#include <QDebug>

namespace UI {

PreviewWidget::PreviewWidget(QWidget* parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(640, 360);
    
    m_currentFrame = QImage(1920, 1080, QImage::Format_RGB888);
    m_currentFrame.fill(QColor(15, 17, 26)); // theme base #0f111a
    QPainter painter(&m_currentFrame);
    painter.setPen(QColor(122, 162, 247));   // theme accent #7aa2f7
    painter.setFont(QFont("Arial", 48));
    painter.drawText(m_currentFrame.rect(), Qt::AlignCenter, "Preview");
}

PreviewWidget::~PreviewWidget() {
    if (!isValid()) return;
    makeCurrent();
    if (m_texture) {
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
    if (m_vao) {
        glDeleteVertexArrays(1, &m_vao);
        m_vao = 0;
    }
    if (m_vbo) {
        glDeleteBuffers(1, &m_vbo);
        m_vbo = 0;
    }
    if (m_shaderProgram) {
        glDeleteProgram(m_shaderProgram);
        m_shaderProgram = 0;
    }
    doneCurrent();
}

void PreviewWidget::updateFrame(const QImage& frame) {
    if (frame.isNull() || frame.width() <= 0 || frame.height() <= 0) {
        return;
    }
    
    m_currentFrame = frame;
    updateFPS();
    updateFPS();
    update();
}

void PreviewWidget::setCompositor(std::shared_ptr<Core::SceneCompositor> compositor) {
    m_compositor = compositor;
    // If we had a compositor-based render loop, we'd connect signals here
}

void PreviewWidget::setFrameRate(int fps) {
    m_fps = fps;
}

void PreviewWidget::initializeGL() {
    initializeOpenGLFunctions();
    
    glClearColor(0.06f, 0.07f, 0.1f, 1.0f); // Match #0f111a
    
    // Setup shaders (simple passthrough for now)
    setupShaders();
    setupGeometry();
    
    // Generate texture
    glGenTextures(1, &m_texture);
    
    qDebug() << "PreviewWidget: OpenGL initialized";
    qDebug() << "  Version:" << reinterpret_cast<const char*>(glGetString(GL_VERSION));
    qDebug() << "  Renderer:" << reinterpret_cast<const char*>(glGetString(GL_RENDERER));
}

void PreviewWidget::resizeGL(int w, int h) {
    glViewport(0, 0, w, h);
}

void PreviewWidget::paintGL() {
    if (!isValid()) return;
    glClear(GL_COLOR_BUFFER_BIT);
    
    if (m_currentFrame.isNull() || m_currentFrame.width() <= 0 || m_currentFrame.height() <= 0) {
        return;
    }
    
    // Simple CPU-based rendering for now
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    
    QRect drawRect = calculateDrawRect();
    painter.drawImage(drawRect, m_currentFrame);
    
    if (m_showFPS) {
        drawFPS();
    }
    
    painter.end();
}

void PreviewWidget::setupShaders() {
    // TODO: Implement shader-based rendering
    // For now, using QPainter for simplicity
}

void PreviewWidget::setupGeometry() {
    // TODO: Setup VAO/VBO for textured quad
}

void PreviewWidget::uploadTexture() {
    // TODO: Upload texture to GPU
}

void PreviewWidget::drawFrame() {
    // TODO: Draw using OpenGL shaders
}

void PreviewWidget::drawFPS() {
    QPainter painter(this);
    painter.setPen(Qt::white);
    painter.setFont(QFont("Monospace", 10));
    
    QString fpsText = QString("FPS: %1").arg(m_currentFPS, 0, 'f', 1);
    QRect textRect = painter.fontMetrics().boundingRect(fpsText);
    textRect.moveTopLeft(QPoint(10, 10));
    textRect.adjust(-5, -2, 5, 2);
    
    painter.fillRect(textRect, QColor(0, 0, 0, 180));
    painter.drawText(textRect, Qt::AlignCenter, fpsText);
}

void PreviewWidget::updateFPS() {
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    
    if (m_lastFrameTime == 0) {
        m_lastFrameTime = currentTime;
        m_fpsUpdateTime = currentTime;
        return;
    }
    
    m_frameCount++;
    
    qint64 elapsed = currentTime - m_fpsUpdateTime;
    if (elapsed >= 1000) {
        m_currentFPS = (m_frameCount * 1000.0) / elapsed;
        m_frameCount = 0;
        m_fpsUpdateTime = currentTime;
        emit fpsChanged(m_currentFPS);
    }
    
    m_lastFrameTime = currentTime;
}

QRect PreviewWidget::calculateDrawRect() const {
    if (!m_keepAspectRatio) {
        return rect();
    }
    
    QSize frameSize = m_currentFrame.size();
    QSize widgetSize = size();
    
    float frameAspect = static_cast<float>(frameSize.width()) / frameSize.height();
    float widgetAspect = static_cast<float>(widgetSize.width()) / widgetSize.height();
    
    QRect drawRect;
    
    if (widgetAspect > frameAspect) {
        // Widget is wider than frame
        int drawHeight = widgetSize.height();
        int drawWidth = static_cast<int>(drawHeight * frameAspect);
        int offsetX = (widgetSize.width() - drawWidth) / 2;
        drawRect = QRect(offsetX, 0, drawWidth, drawHeight);
    } else {
        // Widget is taller than frame
        int drawWidth = widgetSize.width();
        int drawHeight = static_cast<int>(drawWidth / frameAspect);
        int offsetY = (widgetSize.height() - drawHeight) / 2;
        drawRect = QRect(0, offsetY, drawWidth, drawHeight);
    }
    
    return drawRect;
}

} // namespace UI
