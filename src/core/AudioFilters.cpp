#include "AudioFilters.h"
#include <algorithm>

namespace Core {

//=============================================================================
// GainFilter
//=============================================================================
QString GainFilter::name() const { return "Gain/Volume"; }

void GainFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    float multiplier = m_inputGain * m_outputVolume;
    int total = sampleCount * channels;
    for (int i = 0; i < total; ++i) {
        samples[i] = static_cast<int16_t>(std::clamp(samples[i] * multiplier, -32768.0f, 32767.0f));
    }
}

//=============================================================================
// EQFilter (Simplified 3-band)
//=============================================================================
QString EQFilter::name() const { return "Equalizer"; }

void EQFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    // TODO: Implement proper Biquad coefficients for Low/Mid/High shelving
    // For now, this is a placeholder that applies gain to frequency ranges
    // A real implementation would use DSP filters.
    
    // Simple mock: just apply the mid gain as it's the most common
    float gain = std::pow(10.0f, m_midGain / 20.0f);
    int total = sampleCount * channels;
    for (int i = 0; i < total; ++i) {
        samples[i] = static_cast<int16_t>(std::clamp(samples[i] * gain, -32768.0f, 32767.0f));
    }
}

//=============================================================================
// DynamicsFilter
//=============================================================================
QString DynamicsFilter::name() const { return "Dynamics"; }

void DynamicsFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    int total = sampleCount * channels;
    float attackCoef = std::exp(-1.0f / (sampleRate * m_attack / 1000.0f));
    float releaseCoef = std::exp(-1.0f / (sampleRate * m_release / 1000.0f));

    for (int i = 0; i < total; ++i) {
        float input = std::abs(samples[i]) / 32768.0f;
        
        // Envelope follower
        if (input > m_envelope) {
            m_envelope = attackCoef * m_envelope + (1.0f - attackCoef) * input;
        } else {
            m_envelope = releaseCoef * m_envelope + (1.0f - releaseCoef) * input;
        }

        float gain = 1.0f;
        if (m_envelope > m_threshold) {
            float desiredGain = m_threshold + (m_envelope - m_threshold) / m_ratio;
            gain = desiredGain / m_envelope;
        }

        // Limiter (hard ceiling)
        if (m_limiterEnabled && input * gain > 0.99f) {
            gain = 0.99f / input;
        }

        samples[i] = static_cast<int16_t>(samples[i] * gain);
    }
}

//=============================================================================
// NoiseFilter
//=============================================================================
QString NoiseFilter::name() const { return "Noise Gate"; }

void NoiseFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    int total = sampleCount * channels;
    float maxAmp = 0.0f;
    for (int i = 0; i < total; ++i) {
        maxAmp = std::max(maxAmp, std::abs(samples[i]) / 32768.0f);
    }

    if (maxAmp > m_threshold) {
        m_gateOpen = true;
        m_currentHold = m_holdTime;
    } else {
        if (m_currentHold > 0) {
            m_currentHold -= (sampleCount * 1000.0f / sampleRate);
        } else {
            m_gateOpen = false;
        }
    }

    if (!m_gateOpen) {
        std::fill(samples, samples + total, 0);
    }
}

//=============================================================================
// PanFilter
//=============================================================================
QString PanFilter::name() const { return "Balance"; }

void PanFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled || channels < 2) return;

    float leftGain = std::min(1.0f, 1.0f - m_pan);
    float rightGain = std::min(1.0f, 1.0f + m_pan);

    for (int i = 0; i < sampleCount; ++i) {
        samples[i * 2] = static_cast<int16_t>(samples[i * 2] * leftGain);
        samples[i * 2 + 1] = static_cast<int16_t>(samples[i * 2 + 1] * rightGain);
    }
}

} // namespace Core
