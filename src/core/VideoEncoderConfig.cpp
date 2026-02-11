#include "VideoEncoderConfig.h"
#include <QDebug>

namespace Core {

QVector<VideoEncoderConfig::EncoderCandidate> VideoEncoderConfig::getCandidates(Codec codec) {
    QVector<EncoderCandidate> candidates;

    switch (codec) {
    case Codec::H264:
#ifdef PLATFORM_MACOS
        candidates.append({"h264_videotoolbox", EncoderType::Hardware, Codec::H264});
#endif
        candidates.append({"libx264", EncoderType::Software, Codec::H264});
        break;

    case Codec::H265:
#ifdef PLATFORM_MACOS
        candidates.append({"hevc_videotoolbox", EncoderType::Hardware, Codec::H265});
#endif
        candidates.append({"libx265", EncoderType::Software, Codec::H265});
        break;

    case Codec::AV1:
#ifdef PLATFORM_MACOS
        if (isAV1VideoToolboxAvailable()) {
            candidates.append({"av1_videotoolbox", EncoderType::Hardware, Codec::AV1});
        }
#endif
        candidates.append({"libsvtav1", EncoderType::Software, Codec::AV1});
        candidates.append({"libaom-av1", EncoderType::Software, Codec::AV1});
        break;

    case Codec::ProRes422:
#ifdef PLATFORM_MACOS
        candidates.append({"prores_ks", EncoderType::Software, Codec::ProRes422});
        candidates.append({"prores", EncoderType::Software, Codec::ProRes422});
#endif
        break;
    }

    return candidates;
}

const AVCodec* VideoEncoderConfig::findBestEncoder(Codec codec) {
    const auto candidates = getCandidates(codec);
    for (const auto& c : candidates) {
        const AVCodec* codecPtr = avcodec_find_encoder_by_name(c.ffmpegName);
        if (codecPtr) {
            qDebug() << "VideoEncoderConfig: Selected" << c.ffmpegName
                     << (c.type == EncoderType::Hardware ? "(hardware)" : "(software)");
            return codecPtr;
        }
    }
    return nullptr;
}

bool VideoEncoderConfig::isAV1VideoToolboxAvailable() {
#ifdef PLATFORM_MACOS
    const AVCodec* c = avcodec_find_encoder_by_name("av1_videotoolbox");
    return c != nullptr;
#else
    return false;
#endif
}

bool VideoEncoderConfig::isVideoToolboxAvailable(const char* encoderName) {
    const AVCodec* c = avcodec_find_encoder_by_name(encoderName);
    return c != nullptr;
}

} // namespace Core
