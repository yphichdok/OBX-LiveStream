#include "Scene.h"
#include "Source.h"
#include "CaptureManager.h"
#include <QUuid>
#include <QDebug>

namespace Core {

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
    if (!source) return;
    source->init(m_captureManager);
    m_sources.append(source);
    emit sourceAdded(source);
    qDebug() << "Added source" << source->name() << "to scene" << m_name;
}

void Scene::removeSource(const QString& sourceId) {
    for (int i = 0; i < m_sources.size(); ++i) {
        if (m_sources[i]->id() == sourceId) {
            m_sources[i]->destroy(m_captureManager);
            m_sources.removeAt(i);
            emit sourceRemoved(sourceId);
            qDebug() << "Removed source" << sourceId << "from scene" << m_name;
            return;
        }
    }
}

std::shared_ptr<Source> Scene::getSource(const QString& sourceId) const {
    for (const auto& source : m_sources) {
        if (source->id() == sourceId) return source;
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
        if (source) newOrder.append(source);
    }
    if (!newOrder.isEmpty() && newOrder.size() == m_sources.size()) {
        m_sources = newOrder;
        emit sourcesReordered();
    }
}

} // namespace Core
