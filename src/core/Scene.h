#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QSize>
#include <memory>
#include "Source.h"

namespace Core {

class CaptureManager;

/**
 * @brief Represents a scene containing multiple sources (scene graph "DOM")
 *
 * A scene is a collection of sources (cameras, screens, images, text)
 * arranged in layers with transforms and effects.
 * Step 6: Sources use Init/Update/Render/Destroy lifecycle.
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
     * @brief Set capture manager for source init/destroy lifecycle
     */
    void setCaptureManager(CaptureManager* cm) { m_captureManager = cm; }
    CaptureManager* captureManager() const { return m_captureManager; }

    /**
     * @brief Add a source to the scene (calls source->init)
     */
    void addSource(std::shared_ptr<Source> source);

    /**
     * @brief Remove a source by ID (calls source->destroy)
     */
    void removeSource(const QString& sourceId);

    std::shared_ptr<Source> getSource(const QString& sourceId) const;
    QList<std::shared_ptr<Source>> sources() const { return m_sources; }

    void moveSourceUp(const QString& sourceId);
    void moveSourceDown(const QString& sourceId);
    void reorderSources(const QStringList& sourceIds);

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
    CaptureManager* m_captureManager = nullptr;
    QString generateId() const;
};

} // namespace Core
