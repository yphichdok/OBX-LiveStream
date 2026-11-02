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
    // Note: SwrPtr is unique_ptr, automatically freed when m_sources is destroyed
}

void AudioMixer::pushAudio(const QString& sourceId, const QByteArray& data, int samples,
                           int sampleRate, int channels) {
    if (data.isEmpty() || samples <= 0) return;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        SourceState& src = m_sources[sourceId];
        src.inputRate = sampleRate;
        src.inputChannels = channels;

        if (src.inputRate == kOutputRate && src.inputChannels == kOutputChannels) {
            src.audioQueue.append(data);
        } else {
            if (!src.swr) {
                AVChannelLayout outLayout, inLayout;
                av_channel_layout_from_mask(&outLayout, AV_CH_LAYOUT_STEREO);
                av_channel_layout_from_mask(&inLayout, channels == 2 ? AV_CH_LAYOUT_STEREO : AV_CH_LAYOUT_MONO);
                
                SwrContext* rawSwr = nullptr;
                int ret = swr_alloc_set_opts2(&rawSwr, &outLayout, AV_SAMPLE_FMT_S16, kOutputRate,
                                              &inLayout, AV_SAMPLE_FMT_S16, sampleRate, 0, nullptr);
                av_channel_layout_uninit(&outLayout);
                av_channel_layout_uninit(&inLayout);
                
                if (ret < 0 || !rawSwr || swr_init(rawSwr) < 0) {
                    if (rawSwr) swr_free(&rawSwr);
                    return;
                }
                src.swr.reset(rawSwr);
            }
            const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
            int outSamples = swr_get_out_samples(src.swr.get(), samples);
            if (outSamples > 0) {
                QByteArray resampled(outSamples * kOutputChannels * 2, 0);
                uint8_t* out[] = { reinterpret_cast<uint8_t*>(resampled.data()) };
                int converted = swr_convert(src.swr.get(), out, outSamples, in, samples);
                if (converted > 0) resampled.resize(converted * kOutputChannels * 2);
                src.audioQueue.append(resampled);
            }
        }
    }

    // Trigger immediate mixing after releasing m_mutex to avoid self-deadlock.
    processMixBlock();
}

void AudioMixer::setSourceSyncOffset(const QString& sourceId, int offsetMs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_sources.contains(sourceId)) {
        int samples = (offsetMs * kOutputRate * kOutputChannels) / 1000;
        m_sources[sourceId].syncOffsetSamples = qMax(0, samples);
    }
}

qint64 AudioMixer::getCurrentPtsMs() const {
    // totalSamplesOutput is in stereo sample frames (480 per 10ms block); convert to ms
    return m_totalSamplesOutput.load() * 1000 / kOutputRate;
}

qint64 AudioMixer::getTotalSamplesOutput() const {
    return m_totalSamplesOutput.load();
}

void AudioMixer::start() {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& pair : m_sources) {
        pair.second.audioQueue.clear();
    }
    m_running.store(true);
    m_totalSamplesOutput.store(0);
    m_startTime.start();
    
    // Setup timer for 10ms heartbeat
    if (!m_mixTimer) {
        m_mixTimer = new QTimer(this);
        connect(m_mixTimer, &QTimer::timeout, this, &AudioMixer::processMixBlock);
    }
    m_mixTimer->start(kBlockMs);
}

void AudioMixer::stop() {
    m_running.store(false);
    if (m_mixTimer) {
        m_mixTimer->stop();
    }
}

void AudioMixer::processMixBlock() {
    if (!m_running.load()) return;

    const int blockBytes = kBlockSamples * kOutputChannels * sizeof(int16_t);

    // Audio is the MASTER CLOCK. To keep video and recording duration stable,
    // we MUST emit a block of audio every 10ms, even if it's just silence.
    // This loop ensures we catch up if the timer system or processing is slightly delayed.
    
    // Safety break: don't process more than 20 blocks (200ms) in one go to avoid blocking the UI thread
    int safetyCounter = 20; 
    
    // Use wall clock to determine if we are behind.
    // Audio is the master clock, so m_totalSamplesOutput should match wall time.
    qint64 wallMs = m_startTime.elapsed();
    
    while (safetyCounter-- > 0) {
        // totalSamplesOutput = stereo sample frames emitted so far (480 per 10ms block)
        qint64 currentSamples = m_totalSamplesOutput.load();
        qint64 expectedSamples = (wallMs * kOutputRate) / 1000;  // same units: sample frames at 48k
        bool needsCatchup = (currentSamples + kBlockSamples <= expectedSamples);

        // If we are NOT behind and NO source has data, we don't process more.
        bool anySourceHasData = false;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto it = m_sources.begin(); it != m_sources.end(); ++it) {
                const SourceState& src = it->second;
                int skip = src.syncOffsetSamples * sizeof(int16_t);
                if (src.audioQueue.size() >= skip + blockBytes) {
                    anySourceHasData = true;
                    break;
                }
            }
        }

        if (!anySourceHasData && !needsCatchup) break;

        QByteArray mixed(blockBytes, 0);
        int16_t* dst = reinterpret_cast<int16_t*>(mixed.data());

        {
            std::lock_guard<std::mutex> lock(m_mutex);
            for (auto it = m_sources.begin(); it != m_sources.end(); ++it) {
                SourceState& src = it->second;
                int skip = src.syncOffsetSamples * sizeof(int16_t);
                if (src.audioQueue.size() < skip + blockBytes) continue;

                if (skip > 0) {
                    src.audioQueue.remove(0, skip);
                    src.syncOffsetSamples = 0;
                    skip = 0;
                }

                const int16_t* s = reinterpret_cast<const int16_t*>(src.audioQueue.constData());
                int count = kBlockSamples * kOutputChannels;
                for (int i = 0; i < count; ++i) {
                    int32_t v = (int32_t)dst[i] + (int32_t)s[i];
                    dst[i] = (int16_t)qBound(-32768, v, 32767);
                }
                src.audioQueue.remove(0, blockBytes);
            }
        }

        qint64 startPtsMs = (currentSamples * 1000) / kOutputRate;
        m_totalSamplesOutput.fetch_add(kBlockSamples);

        // 5. Add Debugging: Calculate RMS amplitude level
        double sumSq = 0;
        int totalSamples = kBlockSamples * kOutputChannels;
        for (int i = 0; i < totalSamples; ++i) {
            double s = dst[i] / 32768.0;
            sumSq += s * s;
        }
        double rms = std::sqrt(sumSq / totalSamples);
        if (m_totalSamplesOutput.load() % (kOutputRate) == 0) { // Log once per second
            qDebug() << "Audio Mixer Heartbeat | Level (RMS):" << rms << "| PTS:" << startPtsMs << "ms" << (needsCatchup ? "(CATCHUP)" : "");
        }

        emit mixedAudioReady(mixed, kBlockSamples, startPtsMs);
    }
}

void AudioMixer::removeSource(const QString& sourceId) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_sources.erase(sourceId);
}

} // namespace Core
