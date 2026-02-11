#pragma once

#include <QString>

extern "C" {
#include <libavcodec/avcodec.h>
}

namespace Core {

/**
 * @brief Step 4: Encoder selection with hardware-first fallback chain
 *
 * Design supports switching between:
 * - Hardware encoder (VideoToolbox on macOS)
 * - Software encoder (libx264, libx265, SVT-AV1)
 * - Future codecs (AV1 VideoToolbox on M3+)
 *
 * Benefits: low CPU usage, stable 60fps, high-quality bitrate control,
 * real-time streaming without overheating.
 */
class VideoEncoderConfig {
public:
    enum class Codec {
        H264,
        H265,
        AV1,
        ProRes422
    };

    enum class EncoderType {
        Hardware,   // VideoToolbox on macOS
        Software
    };

    struct EncoderCandidate {
        const char* ffmpegName;
        EncoderType type;
        Codec codec;
    };

    /**
     * @brief Get ordered list of encoder candidates for requested codec
     * Hardware first, then software fallback
     */
    static QVector<EncoderCandidate> getCandidates(Codec codec);

    /**
     * @brief Try to open encoder; returns codec context or nullptr
     * Tries each candidate in order until one succeeds
     */
    static const AVCodec* findBestEncoder(Codec codec);

    /**
     * @brief Check if AV1 VideoToolbox is available (M3+ Apple Silicon)
     */
    static bool isAV1VideoToolboxAvailable();

    /**
     * @brief Check if a VideoToolbox encoder is available by name
     */
    static bool isVideoToolboxAvailable(const char* encoderName);
};

} // namespace Core
