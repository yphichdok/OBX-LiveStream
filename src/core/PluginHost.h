#pragma once

#include <QString>
#include <QMap>
#include <QVariant>
#include <functional>
#include <memory>
#include <vector>

namespace Core {

class Source;
class VideoFilter;
class AudioFilter;

/**
 * @brief Step 9: Plugin system - host interface for plugins
 *
 * Plugins implement IPlugin and receive IPluginHost to register
 * custom sources, filters, and subscribe to events.
 */
class IPluginHost {
public:
    virtual ~IPluginHost() = default;

    using SourceFactoryFn = std::function<std::shared_ptr<Source>(const QString&, const QMap<QString, QVariant>&)>;
    using VideoFilterFactoryFn = std::function<std::shared_ptr<VideoFilter>()>;
    using AudioFilterFactoryFn = std::function<std::shared_ptr<AudioFilter>()>;
    using EventCallback = std::function<void(const QMap<QString, QVariant>&)>;

    virtual void registerSourceType(const QString& typeId, SourceFactoryFn factory) = 0;
    virtual void registerVideoFilter(const QString& typeId, VideoFilterFactoryFn factory) = 0;
    virtual void registerAudioFilter(const QString& typeId, AudioFilterFactoryFn factory) = 0;
    virtual void subscribe(const QString& event, EventCallback cb) = 0;
    virtual void emitEvent(const QString& event, const QMap<QString, QVariant>& data) = 0;
};

/**
 * @brief Plugin interface - implement this for dynamic plugins
 *
 * Entry point for dynamically loaded plugins:
 *   extern "C" IPlugin* obx_create_plugin();
 */
class IPlugin {
public:
    virtual ~IPlugin() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString version() const = 0;
    virtual void init(IPluginHost* host) = 0;
    virtual void shutdown() = 0;
};

/**
 * @brief Central plugin registry - used by SourceFactory and FilterFactory
 *
 * Stores plugin-registered source and filter factories.
 * Built-in types are handled first; registry is checked for custom types.
 */
class PluginRegistry {
public:
    static PluginRegistry& instance();

    void registerSourceType(const QString& typeId, IPluginHost::SourceFactoryFn factory);
    void registerVideoFilter(const QString& typeId, IPluginHost::VideoFilterFactoryFn factory);
    void registerAudioFilter(const QString& typeId, IPluginHost::AudioFilterFactoryFn factory);

    std::shared_ptr<Source> createSource(const QString& typeId, const QString& name,
                                        const QMap<QString, QVariant>& data);
    std::shared_ptr<VideoFilter> createVideoFilter(const QString& typeId);
    std::shared_ptr<AudioFilter> createAudioFilter(const QString& typeId);

    bool hasSourceType(const QString& typeId) const;
    bool hasVideoFilter(const QString& typeId) const;
    bool hasAudioFilter(const QString& typeId) const;

    void subscribe(const QString& event, IPluginHost::EventCallback cb);
    void emitEvent(const QString& event, const QMap<QString, QVariant>& data);

    void addPlugin(std::unique_ptr<IPlugin> plugin);
    void initPlugins();
    void shutdownPlugins();

private:
    PluginRegistry() = default;
    QMap<QString, IPluginHost::SourceFactoryFn> m_sourceFactories;
    QMap<QString, IPluginHost::VideoFilterFactoryFn> m_videoFilterFactories;
    QMap<QString, IPluginHost::AudioFilterFactoryFn> m_audioFilterFactories;
    QMap<QString, std::vector<IPluginHost::EventCallback>> m_eventSubscribers;
    std::vector<std::unique_ptr<IPlugin>> m_plugins;
};

} // namespace Core
