#include "AudioCapture.h"
#include <QDebug>
#include <QTimer>
#include <cmath>

#ifdef __APPLE__
// TODO: Implement CoreAudio capture
#endif

namespace Core {

#ifndef __APPLE__
// Platform-specific implementation (stub for now)
class AudioCapture::Impl {
public:
    void start() {}
    void stop() {}
    QByteArray captureSamples(int sampleCount, int channels) {
        // Placeholder: generate silence
        QByteArray data(sampleCount * channels * 2, 0); // 16-bit samples
        return data;
    }
};
#endif

#ifndef __APPLE__
AudioCapture::AudioCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

AudioCapture::~AudioCapture() {
    stop();
}
#endif

#ifndef __APPLE__
QList<AudioCapture::DeviceInfo> AudioCapture::getAvailableDevices() {
    QList<DeviceInfo> devices;
    
    // Placeholder: return dummy devices
    DeviceInfo device1;
    device1.id = "default";
    device1.name = "Built-in Microphone";
    device1.channels = 2;
    device1.sampleRate = 48000;
    devices.append(device1);
    
    DeviceInfo device2;
    device2.id = "external";
    device2.name = "External Microphone";
    device2.channels = 2;
    device2.sampleRate = 48000;
    devices.append(device2);
    
    return devices;
}
#endif

#ifndef __APPLE__
bool AudioCapture::start(const QString& deviceId, int sampleRate, int channels) {
    if (m_isCapturing) {
        qWarning() << "AudioCapture already capturing";
        return false;
    }
    
    m_currentDevice = deviceId;
    m_sampleRate = sampleRate;
    m_channels = channels;
    m_isCapturing = true;
    
    qDebug() << "AudioCapture started:" << deviceId 
             << sampleRate << "Hz" << channels << "channels";
    
    m_impl->start();
    
    // Emit audio data periodically (e.g., 10ms chunks)
    const int chunkMs = 10;
    const int samplesPerChunk = (sampleRate * chunkMs) / 1000;
    
    QTimer* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this, samplesPerChunk]() {
        if (m_isCapturing) {
            QByteArray data = m_impl->captureSamples(samplesPerChunk, m_channels);
            
            // Calculate peak level and apply volume/mute
            float peak = 0.0f;
            int16_t* samples = reinterpret_cast<int16_t*>(data.data());
            int totalSamples = samplesPerChunk * m_channels;
            
            float volMultiplier = m_muted ? 0.0f : (m_volume / 100.0f);
            
            for (int i = 0; i < totalSamples; ++i) {
                // Get absolute value and update peak
                float val = std::abs(samples[i]) / 32768.0f;
                if (val > peak) peak = val;
                
                // Apply volume
                samples[i] = static_cast<int16_t>(samples[i] * volMultiplier);
            }
            
            emit levelReady(peak);
            emit audioReady(data, samplesPerChunk);
        }
    });
    timer->start(chunkMs);
    
    return true;
}

void AudioCapture::stop() {
    if (!m_isCapturing) {
        return;
    }
    
    m_isCapturing = false;
    m_impl->stop();
    
    qDebug() << "AudioCapture stopped";
}
#endif

} // namespace Core
