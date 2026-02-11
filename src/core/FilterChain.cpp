#include "FilterChain.h"
#include "VideoFilter.h"
#include "AudioFilter.h"
#include "VideoFilters.h"
#include "PluginHost.h"
#include <QDebug>

namespace Core {

void FilterChain::appendVideoFilter(std::shared_ptr<VideoFilter> filter) {
    if (filter) m_videoFilters.append(std::move(filter));
}

void FilterChain::insertVideoFilter(int index, std::shared_ptr<VideoFilter> filter) {
    if (filter && index >= 0 && index <= m_videoFilters.size())
        m_videoFilters.insert(index, std::move(filter));
}

void FilterChain::removeVideoFilterAt(int index) {
    if (index >= 0 && index < m_videoFilters.size()) m_videoFilters.removeAt(index);
}

void FilterChain::moveVideoFilter(int from, int to) {
    if (from >= 0 && from < m_videoFilters.size() && to >= 0 && to < m_videoFilters.size()) {
        m_videoFilters.move(from, to);
    }
}

void FilterChain::clearVideoFilters() {
    m_videoFilters.clear();
}

QImage FilterChain::applyVideoFilters(QImage input) const {
    if (input.isNull()) return input;
    QImage current = input;
    for (const auto& filter : m_videoFilters) {
        if (filter && filter->isEnabled()) {
            filter->process(current);
        }
    }
    return current;
}

void FilterChain::appendAudioFilter(std::shared_ptr<AudioFilter> filter) {
    if (filter) m_audioFilters.append(std::move(filter));
}

void FilterChain::insertAudioFilter(int index, std::shared_ptr<AudioFilter> filter) {
    if (filter && index >= 0 && index <= m_audioFilters.size())
        m_audioFilters.insert(index, std::move(filter));
}

void FilterChain::removeAudioFilterAt(int index) {
    if (index >= 0 && index < m_audioFilters.size()) m_audioFilters.removeAt(index);
}

void FilterChain::moveAudioFilter(int from, int to) {
    if (from >= 0 && from < m_audioFilters.size() && to >= 0 && to < m_audioFilters.size()) {
        m_audioFilters.move(from, to);
    }
}

void FilterChain::clearAudioFilters() {
    m_audioFilters.clear();
}

void FilterChain::applyAudioFilters(int16_t* samples, int sampleCount, int channels, int sampleRate) const {
    for (const auto& filter : m_audioFilters) {
        if (filter && filter->isEnabled()) {
            filter->process(samples, sampleCount, channels, sampleRate);
        }
    }
}

std::shared_ptr<VideoFilter> FilterFactory::createVideoFilter(const QString& typeId) {
    // Step 9: Check plugin registry first
    auto pluginFilter = PluginRegistry::instance().createVideoFilter(typeId);
    if (pluginFilter) return pluginFilter;

    if (typeId == FilterType::Crop) return std::make_shared<CropFilter>();
    if (typeId == FilterType::ColorCorrection) return std::make_shared<ColorGradingFilter>();
    if (typeId == FilterType::LUT) return std::make_shared<LUTFilter>();
    if (typeId == FilterType::Sharpen) return std::make_shared<SharpenFilter>();
    if (typeId == FilterType::ChromaKey) return std::make_shared<ChromaKeyFilter>();
    if (typeId == FilterType::Blur) return std::make_shared<BlurFilter>();
    return nullptr;
}

} // namespace Core
