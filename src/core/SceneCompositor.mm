#if !defined(__APPLE__)
#error This file must be compiled on macOS
#endif

#import <CoreVideo/CoreVideo.h>
#import <IOSurface/IOSurface.h>
#import <OpenGL/OpenGL.h>
#include "SceneCompositor.h"
#include "SceneCompositorMetal.h"
#include "Source.h"
#include <QPainter>
#include <QPainterPath>
#include <QDebug>

#include <QOpenGLContext>
#include <QOffscreenSurface>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLFramebufferObject>
#include <QMatrix4x4>
#include "CaptureManager.h"

namespace Core {

class SceneCompositorPrivate {
public:
    QOpenGLContext* context = nullptr;
    QOffscreenSurface* surface = nullptr;
    QOpenGLShaderProgram* shader = nullptr;
    QOpenGLBuffer* vbo = nullptr;
    QOpenGLVertexArrayObject* vao = nullptr;
    QOpenGLFramebufferObject* fbo = nullptr;
    
    // Texture cache for sources
    struct TextureInfo {
        uint textureId;
        QSize size;
    };
    QMap<QString, TextureInfo> textureCache;

    void initialize(QOpenGLFunctions* f) {
        if (shader) return;

        shader = new QOpenGLShaderProgram();
        shader->addShaderFromSourceCode(QOpenGLShader::Vertex, 
            "#version 330 core\n"
            "layout (location = 0) in vec3 aPos;\n"
            "layout (location = 1) in vec2 aTexCoord;\n"
            "out vec2 TexCoord;\n"
            "uniform mat4 projection;\n"
            "uniform mat4 model;\n"
            "void main() {\n"
            "    gl_Position = projection * model * vec4(aPos, 1.0);\n"
            "    TexCoord = aTexCoord;\n"
            "}\n"
        );
        shader->addShaderFromSourceCode(QOpenGLShader::Fragment,
            "#version 330 core\n"
            "out vec4 FragColor;\n"
            "in vec2 TexCoord;\n"
            "uniform sampler2D sourceTexture;\n"
            "uniform float opacity;\n"
            "uniform vec3 colorBrightnessContrastSaturation;\n"
            "vec3 adjustColor(vec3 c) {\n"
            "    float b = colorBrightnessContrastSaturation.x;\n"
            "    float k = colorBrightnessContrastSaturation.y;\n"
            "    float s = colorBrightnessContrastSaturation.z;\n"
            "    c = (c - 0.5) * k + 0.5 + b;\n"
            "    float l = dot(c, vec3(0.299, 0.587, 0.114));\n"
            "    c = mix(vec3(l), c, s);\n"
            "    return clamp(c, 0.0, 1.0);\n"
            "}\n"
            "void main() {\n"
            "    vec4 texColor = texture(sourceTexture, TexCoord);\n"
            "    texColor.rgb = adjustColor(texColor.rgb);\n"
            "    FragColor = vec4(texColor.rgb, texColor.a * opacity);\n"
            "}\n"
        );
        shader->link();

        float vertices[] = {
             0.0f, 1.0f, 0.0f,  0.0f, 0.0f, // Top Left
             1.0f, 1.0f, 0.0f,  1.0f, 0.0f, // Top Right
             1.0f, 0.0f, 0.0f,  1.0f, 1.0f, // Bottom Right
             0.0f, 0.0f, 0.0f,  0.0f, 1.0f  // Bottom Left
        };

        vao = new QOpenGLVertexArrayObject();
        vao->create();
        vao->bind();

        vbo = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
        vbo->create();
        vbo->bind();
        vbo->allocate(vertices, sizeof(vertices));

        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
        f->glEnableVertexAttribArray(1);
        f->glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), reinterpret_cast<void*>(3 * sizeof(float)));

        vao->release();
    }

    void cleanup() {
        delete fbo; fbo = nullptr;
        delete vao; vao = nullptr;
        delete vbo; vbo = nullptr;
        delete shader; shader = nullptr;
        for (auto& info : textureCache) {
            if (context) {
                QOpenGLFunctions* f = context->functions();
                f->glDeleteTextures(1, &info.textureId);
            }
        }
        textureCache.clear();
        if (context) {
            delete context;
            context = nullptr;
        }
        if (surface) {
            delete surface;
            surface = nullptr;
        }
    }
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

static bool sceneHasNonRectFrameShapes(std::shared_ptr<Scene> scene) {
    if (!scene) return false;
    for (const auto& source : scene->sources()) {
        if (!source->isVisible()) continue;
        QString shape = source->data("frameShape").toString();
        int cornerRadius = source->data("frameCornerRadius").toInt();
        if (shape == "ellipse" || shape == "circle") return true;
        if (shape == "rounded" && cornerRadius > 0) return true;
    }
    return false;
}

QImage SceneCompositor::composite(CaptureManager* captureManager) {
    if (!m_currentScene) {
        QImage frame(m_outputSize, QImage::Format_RGB888);
        frame.fill(m_backgroundColor);
        return frame;
    }
    // Frame shapes (circle, ellipse, rounded) only supported in CPU path
    bool needsCpuShape = sceneHasNonRectFrameShapes(m_currentScene);
    // Step 3: Metal preferred on macOS, then OpenGL, then CPU
    if (m_useGPU && !needsCpuShape && metalCompositorInitialize()) {
        QImage metalFrame = metalCompositorComposite(m_currentScene, m_outputSize, m_backgroundColor, captureManager);
        if (!metalFrame.isNull()) {
            emit frameComposited(metalFrame);
            return metalFrame;
        }
    }
    if (m_useGPU && !needsCpuShape) {
        return compositeGPU(captureManager);
    }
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
    
    // Render each source in order (bottom to top) — high-quality rendering
    QPainter painter(&m_compositionBuffer);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::TextAntialiasing);
    
    const auto sources = m_currentScene->sources();
    for (const auto& source : sources) {
        if (!source->isVisible()) continue;
        source->update(captureManager, 0);  // Step 6: lifecycle Update before Render
        QImage sourceImage = source->render(captureManager);
        sourceImage = source->videoFilterChain().applyVideoFilters(sourceImage);  // Step 7: filter chain
        // VideoCapture: flip in compositor (flipVertical ON = fix upside-down camera)
        if (source->type() == Core::SourceType::VideoCapture && !sourceImage.isNull()) {
            bool shouldFlip = !source->data("flipVertical").isValid() || source->data("flipVertical").toBool();
            // Ellipse/circle/rounded use clip path; flip is inverted vs rect due to drawImage+clipPath coordinate handling
            QString shape = source->data("frameShape").toString();
            int cornerRadius = source->data("frameCornerRadius").toInt();
            bool isNonRectShape = (shape == "ellipse" || shape == "circle" || (shape == "rounded" && cornerRadius > 0));
            if (isNonRectShape) shouldFlip = !shouldFlip;
            if (shouldFlip) {
                sourceImage = sourceImage.flipped(Qt::Vertical);
            }
        }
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
        float zoomFactor = source->data("zoom").toFloat();
        if (zoomFactor < 0.01f) zoomFactor = 1.0f;
        
        QRect sourceRect(0, 0, sourceImage.width(), sourceImage.height());
        QRect destRect = bounds;
        if (!sourceImage.isNull()) {
            if (zoomFactor > 1.0f) {
                int sw = qMax(1, static_cast<int>(sourceImage.width() / zoomFactor));
                int sh = qMax(1, static_cast<int>(sourceImage.height() / zoomFactor));
                int sx = (sourceImage.width() - sw) / 2;
                int sy = (sourceImage.height() - sh) / 2;
                sourceRect = QRect(sx, sy, sw, sh);
                destRect = bounds;
            } else if (zoomFactor < 1.0f) {
                sourceRect = QRect(0, 0, sourceImage.width(), sourceImage.height());
                int dw = qMax(1, static_cast<int>(bounds.width() * zoomFactor));
                int dh = qMax(1, static_cast<int>(bounds.height() * zoomFactor));
                destRect = QRect(bounds.center().x() - dw / 2, bounds.center().y() - dh / 2, dw, dh);
            }
        }
        
        painter.save();
        
        if (frameShape == "ellipse") {
            QPainterPath path;
            path.addEllipse(bounds);
            painter.setClipPath(path);
            painter.drawImage(destRect, sourceImage, sourceRect);
        } else if (frameShape == "circle") {
            int side = qMin(bounds.width(), bounds.height());
            int cx = bounds.center().x(), cy = bounds.center().y();
            QRect circleRect(cx - side / 2, cy - side / 2, side, side);
            QPainterPath path;
            path.addEllipse(circleRect);
            painter.setClipPath(path);
            painter.drawImage(destRect, sourceImage, sourceRect);
        } else if (frameShape == "rounded" && cornerRadius > 0) {
            int r = qMin(cornerRadius, qMin(bounds.width(), bounds.height()) / 2);
            QPainterPath path;
            path.addRoundedRect(bounds, r, r);
            painter.setClipPath(path);
            painter.drawImage(destRect, sourceImage, sourceRect);
        } else {
            painter.drawImage(destRect, sourceImage, sourceRect);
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

QImage SceneCompositor::compositeGPU(CaptureManager* captureManager) {
    if (!m_useGPU) {
        return compositeCPU(captureManager);
    }
    
    initializeGL();
    if (!m_d->context || !m_d->context->makeCurrent(m_d->surface)) {
        return compositeCPU(captureManager);
    }
    
    // Ensure FBO matches output size
    if (!m_d->fbo || m_d->fbo->size() != m_outputSize) {
        delete m_d->fbo;
        m_d->fbo = new QOpenGLFramebufferObject(m_outputSize, QOpenGLFramebufferObject::CombinedDepthStencil);
    }
    
    m_d->fbo->bind();
    glViewport(0, 0, m_outputSize.width(), m_outputSize.height());
    glClearColor(m_backgroundColor.redF(), m_backgroundColor.greenF(), m_backgroundColor.blueF(), m_backgroundColor.alphaF());
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    if (m_currentScene) {
        m_d->shader->bind();
        m_d->vao->bind();
        
        QMatrix4x4 projection;
        projection.ortho(0, m_outputSize.width(), m_outputSize.height(), 0, -1, 1);
        m_d->shader->setUniformValue("projection", projection);
        
        const auto sources = m_currentScene->sources();
        for (const auto& source : sources) {
            if (!source->isVisible()) continue;
            source->update(captureManager, 0);  // Step 6: lifecycle Update
            // Render/Get frame
            bool hasFilters = !source->videoFilterChain().videoFilters().isEmpty();
            QString captureId = source->data("captureId").toString();
            void* hwFrame = (!hasFilters && captureManager && !captureId.isEmpty()) ? captureManager->getHardwareFrame(captureId) : nullptr;
            
            if (hwFrame) {
                // HARDWARE PATH (Zero-copy)
                CVPixelBufferRef pixelBuffer = (CVPixelBufferRef)hwFrame;
                IOSurfaceRef ioSurface = CVPixelBufferGetIOSurface(pixelBuffer);
                
                if (ioSurface) {
                    QString sourceId = source->id();
                    if (!m_d->textureCache.contains(sourceId)) {
                        uint tex;
                        glGenTextures(1, &tex);
                        m_d->textureCache[sourceId] = {tex, QSize((int)IOSurfaceGetWidth(ioSurface), (int)IOSurfaceGetHeight(ioSurface))};
                    }
                    
                    uint textureId = m_d->textureCache[sourceId].textureId;
                    glBindTexture(GL_TEXTURE_2D, textureId);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    
                    CGLContextObj cglContext = CGLGetCurrentContext();
                    CGLTexImageIOSurface2D(cglContext, GL_TEXTURE_2D, GL_RGBA, 
                        (GLsizei)IOSurfaceGetWidth(ioSurface), (GLsizei)IOSurfaceGetHeight(ioSurface), 
                        GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, ioSurface, 0);
                }
            } else {
                // SOFTWARE PATH (Fallback)
                QImage img = source->render(captureManager);
                img = source->videoFilterChain().applyVideoFilters(img);
                if (source->type() == Core::SourceType::VideoCapture && !img.isNull()) {
                    bool shouldFlip = !source->data("flipVertical").isValid() || source->data("flipVertical").toBool();
                    if (shouldFlip) img = img.flipped(Qt::Vertical);
                }
                if (img.isNull()) continue;
                
                QString sourceId = source->id();
                if (!m_d->textureCache.contains(sourceId) || m_d->textureCache[sourceId].size != img.size()) {
                    if (m_d->textureCache.contains(sourceId)) {
                        glDeleteTextures(1, &m_d->textureCache[sourceId].textureId);
                    }
                    uint tex;
                    glGenTextures(1, &tex);
                    glBindTexture(GL_TEXTURE_2D, tex);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    m_d->textureCache[sourceId] = {tex, img.size()};
                }
                
                glBindTexture(GL_TEXTURE_2D, m_d->textureCache[sourceId].textureId);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.width(), img.height(), 0, GL_BGRA, GL_UNSIGNED_BYTE, img.bits());
            }
            
            // Draw quad
            QRect b = source->bounds();
            QMatrix4x4 model;
            model.translate(b.x(), b.y());
            model.scale(b.width(), b.height());
            
            m_d->shader->setUniformValue("model", model);
            m_d->shader->setUniformValue("opacity", source->opacity());
            m_d->shader->setUniformValue("colorBrightnessContrastSaturation", QVector3D(0.0f, 1.0f, 1.0f));
            
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
        }
        
        m_d->vao->release();
        m_d->shader->release();
    }
    
    m_d->fbo->release();
    
    // Read frame back from GPU (optimized: using QImage directly from FBO)
    QImage frame = m_d->fbo->toImage();
    
    emit frameComposited(frame);
    return frame;
}

void SceneCompositor::initializeGL() {
    if (m_d->context) return;
    
    m_d->context = new QOpenGLContext();
    m_d->context->setFormat(QSurfaceFormat::defaultFormat());
    m_d->context->create();
    
    m_d->surface = new QOffscreenSurface();
    m_d->surface->setFormat(m_d->context->format());
    m_d->surface->create();
    
    if (m_d->context->makeCurrent(m_d->surface)) {
        initializeOpenGLFunctions();
        m_d->initialize(this);
    }
    qDebug() << "Compositor: GPU initialized (Offscreen)";
}

void SceneCompositor::cleanupGL() {
    m_d->cleanup();
}

} // namespace Core
