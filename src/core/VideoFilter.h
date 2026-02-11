#pragma once

#include <QImage>
#include <QString>
#include <QMap>
#include <QVariant>

namespace Core {

/**
 * @brief Base class for video processing filters (Step 7: filter chain)
 * GPU-accelerated when possible; CPU fallback.
 */
class VideoFilter {
public:
    virtual ~VideoFilter() = default;
    virtual QString name() const = 0;
    virtual QString typeId() const { return QString(); }

    virtual void process(QImage& image) = 0;
    virtual bool supportsGPU() const { return false; }
    virtual void processGPU(void* /*context*/, void* /*textureIn*/, void* /*textureOut*/) {}
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    virtual QMap<QString, QVariant> parameters() const { return {}; }
    virtual void setParameters(const QMap<QString, QVariant>&) {}

protected:
    bool m_enabled = true;
};

} // namespace Core
