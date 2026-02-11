#include "PluginHost.h"
#include "Source.h"
#include "VideoFilter.h"
#include "AudioFilter.h"
#include <QDebug>

namespace Core {

//=============================================================================
// PluginRegistry
//=============================================================================

PluginRegistry& PluginRegistry::instance() {
    static PluginRegistry reg;
    return reg;
}

void PluginRegistry::registerSourceType(const QString& typeId, IPluginHost::SourceFactoryFn factory) {
    if (factory) {
        m_sourceFactories[typeId] = std::move(factory);
    }
}

void PluginRegistry::registerVideoFilter(const QString& typeId, IPluginHost::VideoFilterFactoryFn factory) {
    if (factory) {
        m_videoFilterFactories[typeId] = std::move(factory);
    }
}

void PluginRegistry::registerAudioFilter(const QString& typeId, IPluginHost::AudioFilterFactoryFn factory) {
    if (factory) {
        m_audioFilterFactories[typeId] = std::move(factory);
    }
}

std::shared_ptr<Source> PluginRegistry::createSource(const QString& typeId, const QString& name,
                                                    const QMap<QString, QVariant>& data) {
    auto it = m_sourceFactories.find(typeId);
    if (it != m_sourceFactories.end() && it.value()) {
        return it.value()(name, data);
    }
    return nullptr;
}

std::shared_ptr<VideoFilter> PluginRegistry::createVideoFilter(const QString& typeId) {
    auto it = m_videoFilterFactories.find(typeId);
    if (it != m_videoFilterFactories.end() && it.value()) {
        return it.value()();
    }
    return nullptr;
}

std::shared_ptr<AudioFilter> PluginRegistry::createAudioFilter(const QString& typeId) {
    auto it = m_audioFilterFactories.find(typeId);
    if (it != m_audioFilterFactories.end() && it.value()) {
        return it.value()();
    }
    return nullptr;
}

bool PluginRegistry::hasSourceType(const QString& typeId) const {
    return m_sourceFactories.contains(typeId);
}

bool PluginRegistry::hasVideoFilter(const QString& typeId) const {
    return m_videoFilterFactories.contains(typeId);
}

bool PluginRegistry::hasAudioFilter(const QString& typeId) const {
    return m_audioFilterFactories.contains(typeId);
}

void PluginRegistry::subscribe(const QString& event, IPluginHost::EventCallback cb) {
    if (cb) {
        m_eventSubscribers[event].push_back(std::move(cb));
    }
}

void PluginRegistry::emitEvent(const QString& event, const QMap<QString, QVariant>& data) {
    auto it = m_eventSubscribers.find(event);
    if (it != m_eventSubscribers.end()) {
        for (const auto& cb : it.value()) {
            if (cb) cb(data);
        }
    }
}

void PluginRegistry::addPlugin(std::unique_ptr<IPlugin> plugin) {
    if (plugin) {
        m_plugins.push_back(std::move(plugin));
    }
}

void PluginRegistry::initPlugins() {
    struct HostAdapter : IPluginHost {
        PluginRegistry* reg = nullptr;
        void registerSourceType(const QString& typeId, SourceFactoryFn factory) override {
            if (reg) reg->registerSourceType(typeId, std::move(factory));
        }
        void registerVideoFilter(const QString& typeId, VideoFilterFactoryFn factory) override {
            if (reg) reg->registerVideoFilter(typeId, std::move(factory));
        }
        void registerAudioFilter(const QString& typeId, AudioFilterFactoryFn factory) override {
            if (reg) reg->registerAudioFilter(typeId, std::move(factory));
        }
        void subscribe(const QString& event, EventCallback cb) override {
            if (reg) reg->subscribe(event, std::move(cb));
        }
        void emitEvent(const QString& event, const QMap<QString, QVariant>& data) override {
            if (reg) reg->emitEvent(event, data);
        }
    };
    HostAdapter host;
    host.reg = this;
    for (auto& p : m_plugins) {
        if (p) {
            p->init(&host);
            qDebug() << "Plugin initialized:" << p->name() << p->version();
        }
    }
}

void PluginRegistry::shutdownPlugins() {
    for (auto& p : m_plugins) {
        if (p) p->shutdown();
    }
}

} // namespace Core
