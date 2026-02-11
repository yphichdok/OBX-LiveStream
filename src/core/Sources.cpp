#include "Source.h"
#include "CaptureManager.h"
#include "PluginHost.h"
#include <QUuid>
#include <QPainter>
#include <QPixmap>
#include <QFont>
#include <QColor>
#include <QDebug>

namespace Core {

//=============================================================================
// Base Source - default lifecycle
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

void Source::init(CaptureManager* captureManager) {
    Q_UNUSED(captureManager);
}

void Source::update(CaptureManager* captureManager, qint64 dtMs) {
    Q_UNUSED(captureManager);
    Q_UNUSED(dtMs);
}

void Source::destroy(CaptureManager* captureManager) {
    Q_UNUSED(captureManager);
}

//=============================================================================
// VideoCaptureSource
//=============================================================================

class VideoCaptureSource : public Source {
public:
    VideoCaptureSource(const QString& name) : Source(SourceType::VideoCapture, name) {}

    void init(CaptureManager* cm) override {
        if (!cm) return;
        QString deviceId = m_data.value("deviceId").toString();
        if (deviceId.isEmpty()) return;
        QSize res = m_data.value("resolution", QSize(1920, 1080)).toSize();
        int fps = m_data.value("fps", 30).toInt();
        QString captureId = cm->startVideoCapture(deviceId, res.width(), res.height(), fps);
        if (!captureId.isEmpty()) m_data["captureId"] = captureId;
    }

    void destroy(CaptureManager* cm) override {
        if (cm) {
            QString captureId = m_data.value("captureId").toString();
            if (!captureId.isEmpty()) cm->stopCapture(captureId);
        }
        m_data.remove("captureId");
    }

    QImage render(CaptureManager* cm) const override {
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
        QString captureId = m_data.value("captureId").toString();
        if (cm && !captureId.isEmpty()) {
            QImage frame = cm->getFrame(captureId);
            if (!frame.isNull()) {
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
                return image;
            }
        }
        painter.fillRect(image.rect(), QColor(100, 100, 200));
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", 14));
        painter.drawText(image.rect(), Qt::AlignCenter, "Camera\n" + m_name + "\n(Starting...)");
        return image;
    }
};

//=============================================================================
// ScreenCaptureSource
//=============================================================================

class ScreenCaptureSource : public Source {
public:
    ScreenCaptureSource(const QString& name) : Source(SourceType::ScreenCapture, name) {}

    void init(CaptureManager* cm) override {
        if (!cm) return;
        int displayId = m_data.value("displayId").toInt();
        QRect region = m_data.value("geometry").toRect();
        int fps = m_data.value("fps", 30).toInt();
        cm->startScreenCaptureAsync(displayId, region, fps, [this](const QString& captureId) {
            if (!captureId.isEmpty()) m_data["captureId"] = captureId;
        });
    }

    void destroy(CaptureManager* cm) override {
        if (cm) {
            QString captureId = m_data.value("captureId").toString();
            if (!captureId.isEmpty()) cm->stopCapture(captureId);
        }
        m_data.remove("captureId");
    }

    QImage render(CaptureManager* cm) const override {
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
        QString captureId = m_data.value("captureId").toString();
        if (cm && !captureId.isEmpty()) {
            QImage frame = cm->getFrame(captureId);
            if (!frame.isNull()) {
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
                return image;
            }
        }
        painter.fillRect(image.rect(), QColor(100, 200, 100));
        painter.setPen(Qt::white);
        painter.setFont(QFont("Arial", 14));
        painter.drawText(image.rect(), Qt::AlignCenter, "Screen\n" + m_name);
        return image;
    }
};

//=============================================================================
// ImageSource
//=============================================================================

class ImageSource : public Source {
public:
    ImageSource(const QString& name) : Source(SourceType::Image, name) {}

    QImage render(CaptureManager* cm) const override {
        Q_UNUSED(cm);
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
        QString path = m_data.value("imagePath").toString();
        QPixmap pixmap(path);
        if (!pixmap.isNull()) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            painter.drawPixmap(image.rect(), pixmap.scaled(image.rect().size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        } else {
            painter.fillRect(image.rect(), QColor(60, 60, 80));
            painter.setPen(Qt::lightGray);
            painter.setFont(QFont("Arial", 12));
            painter.drawText(image.rect(), Qt::AlignCenter, m_name + "\n(Image not found)");
        }
        return image;
    }
};

//=============================================================================
// MediaSource
//=============================================================================

class MediaSource : public Source {
public:
    MediaSource(const QString& name) : Source(SourceType::Media, name) {}

    void init(CaptureManager* cm) override {
        if (!cm) return;
        QString path = m_data.value("mediaPath").toString();
        if (path.isEmpty()) return;
        bool loop = m_data.value("loop", true).toBool();
        QString captureId = cm->startMediaPlayback(path, loop);
        if (!captureId.isEmpty()) m_data["captureId"] = captureId;
    }

    void destroy(CaptureManager* cm) override {
        if (cm) {
            QString captureId = m_data.value("captureId").toString();
            if (!captureId.isEmpty()) cm->stopCapture(captureId);
        }
        m_data.remove("captureId");
    }

    QImage render(CaptureManager* cm) const override {
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
        QString captureId = m_data.value("captureId").toString();
        if (cm && !captureId.isEmpty()) {
            QImage frame = cm->getFrame(captureId);
            if (!frame.isNull()) {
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
                }
                return image;
            }
        }
        painter.fillRect(image.rect(), QColor(40, 40, 60));
        painter.setPen(Qt::lightGray);
        painter.setFont(QFont("Arial", 12));
        painter.drawText(image.rect(), Qt::AlignCenter, m_name + "\n(Video loading...)");
        return image;
    }
};

//=============================================================================
// TextSource
//=============================================================================

class TextSource : public Source {
public:
    TextSource(const QString& name) : Source(SourceType::Text, name) {}

    QImage render(CaptureManager* cm) const override {
        Q_UNUSED(cm);
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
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
        return image;
    }
};

//=============================================================================
// ColorSource
//=============================================================================

class ColorSource : public Source {
public:
    ColorSource(const QString& name) : Source(SourceType::Color, name) {}

    QImage render(CaptureManager* cm) const override {
        Q_UNUSED(cm);
        QImage image(m_bounds.size(), QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        if (!m_visible || m_opacity <= 0.0f) return image;

        QPainter painter(&image);
        painter.setOpacity(m_opacity);
        painter.fillRect(image.rect(), m_data.value("color", QColor(Qt::black)).value<QColor>());
        return image;
    }
};

//=============================================================================
// SourceFactory
//=============================================================================

std::shared_ptr<Source> SourceFactory::create(SourceType type, const QString& name,
                                              const QMap<QString, QVariant>& data) {
    std::shared_ptr<Source> src;
    switch (type) {
        case SourceType::VideoCapture:   src = std::make_shared<VideoCaptureSource>(name); break;
        case SourceType::ScreenCapture:   src = std::make_shared<ScreenCaptureSource>(name); break;
        case SourceType::Image:           src = std::make_shared<ImageSource>(name); break;
        case SourceType::Media:          src = std::make_shared<MediaSource>(name); break;
        case SourceType::Text:            src = std::make_shared<TextSource>(name); break;
        case SourceType::Color:           src = std::make_shared<ColorSource>(name); break;
    }
    if (src) {
        for (auto it = data.begin(); it != data.end(); ++it)
            src->setData(it.key(), it.value());
    }
    return src;
}

std::shared_ptr<Source> SourceFactory::createFromTypeId(const QString& typeId, const QString& name,
                                                        const QMap<QString, QVariant>& data) {
    auto src = PluginRegistry::instance().createSource(typeId, name, data);
    if (src) {
        for (auto it = data.begin(); it != data.end(); ++it)
            src->setData(it.key(), it.value());
    }
    return src;
}

} // namespace Core
