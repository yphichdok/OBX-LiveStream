#pragma once

#include <QString>
#include <QList>
#include <QImage>
#include <QRect>
#include <QVariant>
#include <QMap>
#include <memory>
#include <cstdint>

namespace Core {

class VideoFilter;
class AudioFilter;

/**
 * @brief Step 7: Filter chain architecture
 *
 * Each source supports a stack of filters that are:
 * - Modular: add/remove/reorder filters
 * - Order-dependent: applied in sequence
 * - GPU-accelerated when possible (VideoFilter::supportsGPU)
 */
class FilterChain {
public:
    FilterChain() = default;

    // Video filter chain
    void appendVideoFilter(std::shared_ptr<VideoFilter> filter);
    void insertVideoFilter(int index, std::shared_ptr<VideoFilter> filter);
    void removeVideoFilterAt(int index);
    void moveVideoFilter(int from, int to);
    void clearVideoFilters();
    QList<std::shared_ptr<VideoFilter>> videoFilters() const { return m_videoFilters; }
    QImage applyVideoFilters(QImage input) const;

    // Audio filter chain
    void appendAudioFilter(std::shared_ptr<AudioFilter> filter);
    void insertAudioFilter(int index, std::shared_ptr<AudioFilter> filter);
    void removeAudioFilterAt(int index);
    void moveAudioFilter(int from, int to);
    void clearAudioFilters();
    QList<std::shared_ptr<AudioFilter>> audioFilters() const { return m_audioFilters; }
    void applyAudioFilters(int16_t* samples, int sampleCount, int channels, int sampleRate) const;

private:
    QList<std::shared_ptr<VideoFilter>> m_videoFilters;
    QList<std::shared_ptr<AudioFilter>> m_audioFilters;
};

/**
 * @brief Filter type IDs for factory/registry (enables plugins)
 */
namespace FilterType {
    constexpr const char* Crop = "crop";
    constexpr const char* ColorCorrection = "color_correction";
    constexpr const char* LUT = "lut";
    constexpr const char* Sharpen = "sharpen";
    constexpr const char* ChromaKey = "chroma_key";
    constexpr const char* Blur = "blur";
}

/**
 * @brief Factory for creating filters by type (enables plugins)
 */
class FilterFactory {
public:
    static std::shared_ptr<VideoFilter> createVideoFilter(const QString& typeId);
};

} // namespace Core
