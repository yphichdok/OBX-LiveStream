#include "Scene.h"
#include "CaptureManager.h"
#include <QUuid>
#include <QPainter>
#include <QFont>
#include <QColor>
#include <QDebug>

namespace Core {

//=============================================================================
// Source Implementation
//=============================================================================

Source::Source(SourceType type, const QString& name)
    : m_type(type)
    , m_name(name)
    , m_id(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

void Source::setData(const QString& key, const QVariant& value) {
    m_data[key] = value;
}

QVariant Source::data(const QString& key) const {
    return m_data.value(key);
}

QImage Source::render(CaptureManager* captureManager) const {
    // Base image
    QImage image(m_bounds.size(), QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    
    if (!m_visible || m_opacity <= 0.0f) {
        return image;
    }
    
    QPainter painter(&image);
    painter.setOpacity(m_opacity);
    
    switch (m_type) {
        case SourceType::VideoCapture: {
            // Try to get actual captured frame
            QString captureId = m_data.value("captureId").toString();
            if (captureManager && !captureId.isEmpty()) {
                QImage frame = captureManager->getFrame(captureId);
                if (!frame.isNull()) {
                    // Draw camera frame to fill bounds (scale to cover, crop overflow — fills landscape)
                    QRect destRect = image.rect();
                    QSize frameSize = frame.size();
                    if (frameSize.width() > 0 && frameSize.height() > 0) {
                        float scale = qMax(static_cast<float>(destRect.width()) / frameSize.width(),
                                          static_cast<float>(destRect.height()) / frameSize.height());
                        int srcW = static_cast<int>(destRect.width() / scale);
                        int srcH = static_cast<int>(destRect.height() / scale);
                        int srcX = (frameSize.width() - srcW) / 2;
                        int srcY = (frameSize.height() - srcH) / 2;
                        QRect srcRect(srcX, srcY, srcW, srcH);
                        srcRect = srcRect.intersected(frame.rect());
                        painter.setRenderHint(QPainter::SmoothPixmapTransform);
                        painter.drawImage(destRect, frame, srcRect);
                    } else {
                        painter.drawImage(image.rect(), frame);
                    }
                    break;
                }
            }
            
            // Fallback: placeholder
            painter.fillRect(image.rect(), QColor(100, 100, 200));
            painter.setPen(Qt::white);
            painter.setFont(QFont("Arial", 14));
            painter.drawText(image.rect(), Qt::AlignCenter, "Camera\n" + m_name + "\n(Starting...)");
            break;
        }
            
        case SourceType::ScreenCapture: {
            // Try to get actual screen capture
            QString captureId = m_data.value("captureId").toString();
            if (captureManager && !captureId.isEmpty()) {
                QImage frame = captureManager->getFrame(captureId);
                if (!frame.isNull()) {
                    // Preserve aspect ratio when drawing
                    QRect destRect = image.rect();
                    QSize frameSize = frame.size();
                    if (frameSize.width() > 0 && frameSize.height() > 0) {
                        float frameAspect = static_cast<float>(frameSize.width()) / frameSize.height();
                        float boundsAspect = static_cast<float>(destRect.width()) / destRect.height();
                        if (boundsAspect > frameAspect) {
                            int w = static_cast<int>(destRect.height() * frameAspect);
                            int x = destRect.x() + (destRect.width() - w) / 2;
                            destRect = QRect(x, destRect.y(), w, destRect.height());
                        } else {
                            int h = static_cast<int>(destRect.width() / frameAspect);
                            int y = destRect.y() + (destRect.height() - h) / 2;
                            destRect = QRect(destRect.x(), y, destRect.width(), h);
                        }
                        painter.setRenderHint(QPainter::SmoothPixmapTransform);
                        painter.drawImage(destRect, frame);
                    } else {
                        painter.drawImage(image.rect(), frame);
                    }
                    break;
                }
            }
            
            // Fallback: placeholder
            painter.fillRect(image.rect(), QColor(100, 200, 100));
            painter.setPen(Qt::white);
            painter.setFont(QFont("Arial", 14));
            painter.drawText(image.rect(), Qt::AlignCenter, "Screen\n" + m_name);
            break;
        }
            
        case SourceType::Image:
            painter.fillRect(image.rect(), QColor(200, 200, 100));
            painter.setPen(Qt::black);
            painter.drawText(image.rect(), Qt::AlignCenter, "Image\n" + m_name);
            break;
            
        case SourceType::Text: {
            QFont font = m_data.value("font").value<QFont>();
            if (font.family().isEmpty()) font = QFont("Arial", 24);
            int fontSize = m_data.value("fontSize").toInt();
            if (fontSize > 0) font.setPixelSize(fontSize);
            else if (font.pixelSize() <= 0) font.setPixelSize(24);
            painter.setFont(font);
            QColor textColor = m_data.value("color").value<QColor>();
            if (textColor.isValid()) painter.setPen(textColor);
            else painter.setPen(Qt::white);
            painter.drawText(image.rect(), Qt::AlignLeft | Qt::AlignTop,
                             m_data.value("text", "Text").toString());
            break;
        }
            
        case SourceType::Color:
            painter.fillRect(image.rect(), 
                           m_data.value("color", QColor(Qt::black)).value<QColor>());
            break;
    }
    
    return image;
}

//=============================================================================
// Scene Implementation
//=============================================================================

Scene::Scene(const QString& name, QObject* parent)
    : QObject(parent)
    , m_id(QUuid::createUuid().toString(QUuid::WithoutBraces))
    , m_name(name)
{
}

Scene::~Scene() = default;

void Scene::setName(const QString& name) {
    if (m_name != name) {
        m_name = name;
        emit nameChanged(name);
    }
}

void Scene::addSource(std::shared_ptr<Source> source) {
    if (!source) {
        return;
    }
    
    m_sources.append(source);
    emit sourceAdded(source);
    
    qDebug() << "Added source" << source->name() << "to scene" << m_name;
}

void Scene::removeSource(const QString& sourceId) {
    for (int i = 0; i < m_sources.size(); ++i) {
        if (m_sources[i]->id() == sourceId) {
            m_sources.removeAt(i);
            emit sourceRemoved(sourceId);
            qDebug() << "Removed source" << sourceId << "from scene" << m_name;
            return;
        }
    }
}

std::shared_ptr<Source> Scene::getSource(const QString& sourceId) const {
    for (const auto& source : m_sources) {
        if (source->id() == sourceId) {
            return source;
        }
    }
    return nullptr;
}

void Scene::moveSourceUp(const QString& sourceId) {
    for (int i = 1; i < m_sources.size(); ++i) {
        if (m_sources[i]->id() == sourceId) {
            m_sources.swapItemsAt(i, i - 1);
            emit sourcesReordered();
            return;
        }
    }
}

void Scene::moveSourceDown(const QString& sourceId) {
    for (int i = 0; i < m_sources.size() - 1; ++i) {
        if (m_sources[i]->id() == sourceId) {
            m_sources.swapItemsAt(i, i + 1);
            emit sourcesReordered();
            return;
        }
    }
}

void Scene::reorderSources(const QStringList& sourceIds) {
    QList<std::shared_ptr<Source>> newOrder;
    for (const QString& id : sourceIds) {
        auto source = getSource(id);
        if (source) {
            newOrder.append(source);
        }
    }
    
    // Safety check: if some sources were missing (e.g. invalid IDs), 
    // don't update to avoid data loss.
    if (!newOrder.isEmpty() && newOrder.size() == m_sources.size()) {
        m_sources = newOrder;
        emit sourcesReordered();
    }
}

} // namespace Core
