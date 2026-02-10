#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QImage>
#include <QRect>
#include <QTransform>
#include <QMap>
#include <QVariant>
#include <memory>

namespace Core {

/**
 * @brief Source types that can be added to a scene
 */
enum class SourceType {
    VideoCapture,   // Webcam
    ScreenCapture,  // Screen/window
    Image,          // Static image
    Text,           // Text overlay
    Color           // Solid color
};

/**
 * @brief Represents a single source within a scene
 */
class Source {
public:
    Source(SourceType type, const QString& name);
    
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

    // Rendering
    QImage render(class CaptureManager* captureManager = nullptr) const;

private:
    SourceType m_type;
    QString m_id;
    QString m_name;
    QRect m_bounds{0, 0, 1920, 1080};
    float m_opacity = 1.0f;
    bool m_visible = true;
    bool m_locked = false;
    QMap<QString, QVariant> m_data;
};

/**
 * @brief Represents a scene containing multiple sources
 * 
 * A scene is a collection of sources (cameras, screens, images, text)
 * arranged in layers with transforms and effects.
 */
class Scene : public QObject {
    Q_OBJECT

public:
    explicit Scene(const QString& name, QObject* parent = nullptr);
    ~Scene();

    QString name() const { return m_name; }
    void setName(const QString& name);
    
    QString id() const { return m_id; }
    void setId(const QString& id) { m_id = id; }

    /**
     * @brief Add a source to the scene
     */
    void addSource(std::shared_ptr<Source> source);

    /**
     * @brief Remove a source by ID
     */
    void removeSource(const QString& sourceId);

    /**
     * @brief Get source by ID
     */
    std::shared_ptr<Source> getSource(const QString& sourceId) const;

    /**
     * @brief Get all sources in render order (bottom to top)
     */
    QList<std::shared_ptr<Source>> sources() const { return m_sources; }

    /**
     * @brief Move source up/down in layer order
     */
    void moveSourceUp(const QString& sourceId);
    void moveSourceDown(const QString& sourceId);

    /**
     * @brief Bulk reorder sources by ID list
     */
    void reorderSources(const QStringList& sourceIds);

    /**
     * @brief Set canvas size for this scene
     */
    void setCanvasSize(const QSize& size) { m_canvasSize = size; }
    QSize canvasSize() const { return m_canvasSize; }

signals:
    void nameChanged(const QString& name);
    void sourceAdded(std::shared_ptr<Source> source);
    void sourceRemoved(const QString& sourceId);
    void sourcesReordered();

private:
    QString m_id;
    QString m_name;
    QSize m_canvasSize{1920, 1080};
    QList<std::shared_ptr<Source>> m_sources;
    
    QString generateId() const;
};

} // namespace Core
