#include "AudioMixer.h"
#include <QDebug>
#include <cstring>
extern "C" {
#include <libavutil/channel_layout.h>
}

namespace Core {

AudioMixer::AudioMixer(QObject* parent)
    : QObject(parent)
{
}

AudioMixer::~AudioMixer() {
    stop();
    for (auto& s : m_sources) {
        if (s.swr) swr_free(&s.swr);
    }
}

void AudioMixer::pushAudio(const QString& sourceId, const QByteArray& data, int samples,
                           int sampleRate, int channels) {
    if (data.isEmpty() || samples <= 0) return;

    std::lock_guard<std::mutex> lock(m_mutex);
    SourceState& src = m_sources[sourceId];
    src.sampleRate = sampleRate;
    src.channels = channels;

    if (src.sampleRate == kOutputRate && src.channels == kOutputChannels) {
        src.buffer.append(data);
    } else {
        if (!src.swr) {
            AVChannelLayout outLayout, inLayout;
            av_channel_layout_from_mask(&outLayout, AV_CH_LAYOUT_STEREO);
            av_channel_layout_from_mask(&inLayout, channels == 2 ? AV_CH_LAYOUT_STEREO : AV_CH_LAYOUT_MONO);
            int ret = swr_alloc_set_opts2(&src.swr, &outLayout, AV_SAMPLE_FMT_S16, kOutputRate,
                                          &inLayout, AV_SAMPLE_FMT_S16, sampleRate, 0, nullptr);
            av_channel_layout_uninit(&outLayout);
            av_channel_layout_uninit(&inLayout);
            if (ret < 0 || !src.swr || swr_init(src.swr) < 0) {
                if (src.swr) { swr_free(&src.swr); src.swr = nullptr; }
                return;
            }
        }
        const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
        int outSamples = swr_get_out_samples(src.swr, samples);
        if (outSamples > 0) {
            QByteArray resampled(outSamples * kOutputChannels * 2, 0);
            uint8_t* out[] = { reinterpret_cast<uint8_t*>(resampled.data()) };
            int converted = swr_convert(src.swr, out, outSamples, in, samples);
            if (converted > 0) resampled.resize(converted * kOutputChannels * 2);
            src.buffer.append(resampled);
        }
    }
    processMix();
}

void AudioMixer::setSourceSyncOffset(const QString& sourceId, int offsetMs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_sources.contains(sourceId)) {
        int samples = (offsetMs * kOutputRate * kOutputChannels) / 1000;
        m_sources[sourceId].syncOffsetSamples = qMax(0, samples);
    }
}

qint64 AudioMixer::getCurrentPtsMs() const {
    return (m_totalSamplesOutput.load() / kOutputChannels) * 1000 / kOutputRate;
}

qint64 AudioMixer::getTotalSamplesOutput() const {
    return m_totalSamplesOutput.load();
}

void AudioMixer::start() {
    m_running.store(true);
    m_totalSamplesOutput.store(0);
}

void AudioMixer::stop() {
    m_running.store(false);
}

void AudioMixer::processMix() {
    if (!m_running.load()) return;

    const int blockBytes = kBlockSamples * kOutputChannels * sizeof(int16_t);

    // Process all available full blocks from at least one source, or generate silence if needed to keep time moving
    // For a master clock, we should ideally trigger off a high-resolution timer or the audio device callback.
    // Here, since we are push-driven, we'll process as long as at least one source has data OR we need to catch up.
    // But to fix the "stall" issue: we iterate based on the primary source or just keep processing if any source has data.
    
    // Better approach for "Audio Master": valid sources contribute, invalid ones contribute silence.
    // We process ONE block at a time until no sources have enough data for a full block.
    
    while (true) {
        // specific check: do ANY sources have enough data?
        bool anySourceHasData = false;
        for (auto it = m_sources.begin(); it != m_sources.end(); ++it) {
            const SourceState& src = it.value();
            int skip = src.syncOffsetSamples * sizeof(int16_t);
            if (src.buffer.size() >= skip + blockBytes) {
                anySourceHasData = true;
                break;
            }
        }
        
        // If NO source has 10ms of data, we stop mixing and wait for more data.
        // This prevents busy-looping on empty buffers.
        // Note: If a source is dead, it just won't contribute. The mix continues as long as *someone* has data.
        // If *all* are dead, the clock stops (which is expected, as we are pushed by audio devices).
        if (!anySourceHasData) break;

        QByteArray mixed(blockBytes, 0);
        int16_t* dst = reinterpret_cast<int16_t*>(mixed.data());
        // Initialize with silence (already 0 from QByteArray constructor, but being explicit is good)
        std::memset(dst, 0, blockBytes);

        for (auto it = m_sources.begin(); it != m_sources.end(); ++it) {
            SourceState& src = it.value();
            int skip = src.syncOffsetSamples * sizeof(int16_t);
            
            // If this source does NOT have enough data, it contributes silence (nothing to add)
            // We just skip it for this block.
            if (src.buffer.size() < skip + blockBytes) {
                // Warning rate limiter could go here if needed
                continue; 
            }

            if (skip > 0) {
                src.buffer.remove(0, skip);
                src.syncOffsetSamples = 0;
                skip = 0;
            }

            const int16_t* s = reinterpret_cast<const int16_t*>(src.buffer.constData());
            int count = kBlockSamples * kOutputChannels;
            for (int i = 0; i < count; ++i) {
                int32_t v = (int32_t)dst[i] + (int32_t)s[i];
                dst[i] = (int16_t)qBound(-32768, v, 32767);
            }
            src.buffer.remove(0, blockBytes);
        }

        qint64 startPtsMs = (m_totalSamplesOutput.load() / kOutputChannels) * 1000 / kOutputRate;
        m_totalSamplesOutput.fetch_add(kBlockSamples);
        emit mixedAudioReady(mixed, kBlockSamples, startPtsMs);
    }
}

} // namespace Core
