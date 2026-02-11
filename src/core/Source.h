#pragma once

#include <QString>
#include <QImage>
#include <QRect>
#include <QMap>
#include <QVariant>
#include <memory>
#include "FilterChain.h"

namespace Core {

class CaptureManager;

/**
 * @brief Source types that can be added to a scene
 */
enum class SourceType {
    VideoCapture,   // Webcam
    ScreenCapture,  // Screen/window
    Image,          // Static image
    Media,          // Video file (MP4, MOV, etc.)
    Text,           // Text overlay
    Color           // Solid color
};

/**
 * @brief Step 6: Source abstraction - lifecycle for scene graph "DOM"
 *
 * Every element (camera, screen, image, text, browser source) is a Source Object with:
 * - Init:   allocate resources, start capture when added to scene
 * - Update: per-frame or periodic updates (advance media, fetch frame)
 * - Render: produce output frame
 * - Destroy: cleanup when removed from scene
 *
 * Enables: plugins, filters, reusable components, dynamic scene switching.
 */
class Source {
public:
    Source(SourceType type, const QString& name);
    virtual ~Source() = default;

    SourceType type() const { return m_type; }
    QString name() const { return m_name; }
    void setName(const QString& name) { m_name = name; }
    QString id() const { return m_id; }
    void setId(const QString& id) { m_id = id; }

    // Transform properties
    QRect bounds() const { return m_bounds; }
    void setBounds(const QRect& bounds) { m_bounds = bounds; }
    float opacity() const { return m_opacity; }
    void setOpacity(float opacity) { m_opacity = opacity; }
    bool isVisible() const { return m_visible; }
    void setVisible(bool visible) { m_visible = visible; }
    bool isLocked() const { return m_locked; }
    void setLocked(bool locked) { m_locked = locked; }

    // Source-specific data
    void setData(const QString& key, const QVariant& value);
    QVariant data(const QString& key) const;
    QMap<QString, QVariant> allData() const { return m_data; }

    // Lifecycle (scene graph)
    virtual void init(CaptureManager* captureManager);
    virtual void update(CaptureManager* captureManager, qint64 dtMs);
    virtual QImage render(CaptureManager* captureManager) const = 0;
    virtual void destroy(CaptureManager* captureManager);

    // Step 7: Filter chain per source (modular, order-dependent)
    FilterChain& videoFilterChain() { return m_videoFilterChain; }
    const FilterChain& videoFilterChain() const { return m_videoFilterChain; }
    FilterChain& audioFilterChain() { return m_audioFilterChain; }
    const FilterChain& audioFilterChain() const { return m_audioFilterChain; }

protected:
    SourceType m_type;
    QString m_id;
    QString m_name;
    QRect m_bounds{0, 0, 1920, 1080};
    float m_opacity = 1.0f;
    bool m_visible = true;
    bool m_locked = false;
    QMap<QString, QVariant> m_data;
    FilterChain m_videoFilterChain;
    FilterChain m_audioFilterChain;
};

/**
 * @brief Factory for creating sources by type (enables plugins)
 */
class SourceFactory {
public:
    static std::shared_ptr<Source> create(SourceType type, const QString& name,
                                         const QMap<QString, QVariant>& data = {});
    /// Step 9: Create source from plugin-registered typeId (returns nullptr if unknown)
    static std::shared_ptr<Source> createFromTypeId(const QString& typeId, const QString& name,
                                                   const QMap<QString, QVariant>& data = {});
};

} // namespace Core
