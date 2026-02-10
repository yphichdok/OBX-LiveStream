#pragma once

#include <QImage>
#include <QString>

namespace Core {

/**
 * @brief Base class for video processing filters
 */
class VideoFilter {
public:
    virtual ~VideoFilter() = default;
    virtual QString name() const = 0;
    
    virtual void process(QImage& image) = 0;
    
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }

protected:
    bool m_enabled = true;
};

} // namespace Core
