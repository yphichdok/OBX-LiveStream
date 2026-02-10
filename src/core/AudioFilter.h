#pragma once

#include <cstdint>
#include <vector>
#include <QString>

namespace Core {

/**
 * @brief Base class for real-time audio filters
 */
class AudioFilter {
public:
    virtual ~AudioFilter() = default;

    /**
     * @brief Process audio samples in-place
     * @param samples Pointer to 16-bit signed interleaved samples
     * @param sampleCount Number of samples per channel
     * @param channels Number of channels
     * @param sampleRate Current sample rate
     */
    virtual void process(int16_t* samples, int sampleCount, int channels, int sampleRate) = 0;

    /**
     * @brief Unique name for the filter
     */
    virtual QString name() const = 0;

    /**
     * @brief Enable/disable the filter
     */
    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool isEnabled() const { return m_enabled; }

protected:
    bool m_enabled = true;
};

} // namespace Core
