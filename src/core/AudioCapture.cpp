#include "AudioCapture.h"
#include "AudioFilters.h"
#include <QDebug>
#include <QTimer>
#include <cmath>

namespace Core {

// --- Platform-Specific Impl Definition (Non-Apple Only) ---

#ifndef __APPLE__
// Stub implementation for non-Apple platforms
class AudioCapture::Impl {
public:
    void start() {}
    void stop() {}
    QByteArray captureSamples(int sampleCount, int channels) {
        // Generate a 440Hz sine wave for testing (A4 tone)
        QByteArray data(sampleCount * channels * sizeof(int16_t), 0);
        int16_t* samples = reinterpret_cast<int16_t*>(data.data());
        
        static double phase = 0;
        const double frequency = 440.0;
        const double sampleRate = 48000.0;
        const double amplitude = 8000.0;
        const double phaseStep = 2.0 * M_PI * frequency / sampleRate;

        for (int i = 0; i < sampleCount; ++i) {
            int16_t val = static_cast<int16_t>(std::sin(phase) * amplitude);
            for (int c = 0; c < channels; ++c) {
                samples[i * channels + c] = val;
            }
            phase += phaseStep;
            if (phase > 2.0 * M_PI) phase -= 2.0 * M_PI;
        }
        return data;
    }
};

// Constructor/Destructor for non-Apple platforms
AudioCapture::AudioCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
    ensureBroadcastDefaultFilters();
}

AudioCapture::~AudioCapture() {
    stop();
}

// Device enumeration for non-Apple platforms
QList<AudioCapture::DeviceInfo> AudioCapture::getAvailableDevices() {
    QList<DeviceInfo> devices;
    
    // Stub devices for testing UI on non-Apple platforms
    devices.append({ "default", "Built-in Microphone (Stub)", 2, 48000 });
    devices.append({ "external", "External USB Mic (Stub)", 2, 48000 });
    
    return devices;
}

// Start/Stop for non-Apple platforms
bool AudioCapture::start(const QString& deviceId, int sampleRate, int channels) {
    if (m_isCapturing) {
        qWarning() << "AudioCapture already capturing";
        return false;
    }
    
    // 1. Setup state
    m_currentDevice = deviceId;
    m_sampleRate = sampleRate;
    m_channels = channels;
    
    qDebug() << "AudioCapture (Stub) started:" << deviceId 
             << sampleRate << "Hz" << channels << "channels";
    
    // 2. Start platform-specific hardware
    m_impl->start();
    m_isCapturing = true;
    
    // 3. Setup timer (FIXED: Now properly managed via m_captureTimer)
    if (m_captureTimer) {
        m_captureTimer->stop();
        m_captureTimer->deleteLater();
    }
    m_captureTimer = new QTimer(this);
    
    const int chunkMs = 10;
    const int samplesPerChunk = (sampleRate * chunkMs) / 1000;
    
    connect(m_captureTimer, &QTimer::timeout, this, [this, samplesPerChunk]() {
        if (!m_isCapturing) return;
        
        // Generate stub data
        QByteArray data = m_impl->captureSamples(samplesPerChunk, m_channels);
        if (data.isEmpty()) return;
        
        int16_t* samples = reinterpret_cast<int16_t*>(data.data());
        int sampleCount = samplesPerChunk;
        
        // CRITICAL FIX: Process filters (was missing!)
        processFilters(samples, sampleCount);
        
        // Calculate peak level and apply volume/mute
        float peak = 0.0f;
        int totalSamples = sampleCount * m_channels;
        float volMultiplier = m_muted ? 0.0f : (m_volume / 100.0f);
        
        for (int i = 0; i < totalSamples; ++i) {
            // Safe absolute value
            float val = (samples[i] == -32768) ? 1.0f : (std::abs(samples[i]) / 32768.0f);
            if (val > peak) peak = val;
            
            // Apply volume
            samples[i] = static_cast<int16_t>(samples[i] * volMultiplier);
        }
        
        emit levelReady(peak);
        emit audioReady(data, sampleCount);
    });
    
    m_captureTimer->start(chunkMs);
    return true;
}

void AudioCapture::stop() {
    if (!m_isCapturing) return;
    
    m_isCapturing = false;
    
    // CRITICAL FIX: Stop and delete the timer
    if (m_captureTimer) {
        m_captureTimer->stop();
        m_captureTimer->deleteLater();
        m_captureTimer = nullptr;
    }
    
    m_impl->stop();
    qDebug() << "AudioCapture stopped";
}
#endif

// --- Shared Filter Setup (Available on all platforms) ---

void AudioCapture::ensureBroadcastDefaultFilters() {
    if (!m_filters.empty()) return;

    // Broadcast-quality chain: clean, crisp, no noise
    // Order: Noise Gate -> EQ -> Dynamics -> Gain
    
    auto noise = std::make_shared<NoiseFilter>();
    noise->setThreshold(-45.0f);  // -45 dB gate: cuts room noise, keeps voice
    noise->setHoldTime(120.0f);   // 120 ms hold
    addFilter(noise);

    auto eq = std::make_shared<EQFilter>();
    eq->setLowGain(0.0f);    // Flat lows
    eq->setMidGain(2.0f);    // Boost presence
    eq->setHighGain(1.5f);   // Air/clarity
    addFilter(eq);

    auto dyn = std::make_shared<DynamicsFilter>();
    dyn->setThreshold(-18.0f);   // -18 dB: gentle compression for consistent level
    dyn->setRatio(3.0f);         // 3:1
    dyn->setAttack(5.0f);
    dyn->setRelease(80.0f);
    dyn->setLimiterEnabled(true);  // Prevent clipping
    addFilter(dyn);

    auto gain = std::make_shared<GainFilter>();
    gain->setInputGain(2.0f);  // Makeup gain
    addFilter(gain);

    auto pan = std::make_shared<PanFilter>();
    pan->setPan(0.0f);  // Center
    addFilter(pan);
}

} // namespace Core
