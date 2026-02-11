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

// Helper to calculate Biquad coefficients (RBJ EQ)
void calculateLowShelf(float freq, float q, float dbGain, float sr, float& b0, float& b1, float& b2, float& a1, float& a2) {
    float A = std::pow(10.0f, dbGain / 40.0f);
    float w0 = 2.0f * M_PI * freq / sr;
    float alpha = std::sin(w0) / 2.0f * std::sqrt((A + 1.0f / A) * (1.0f / q - 1.0f) + 2.0f);
    float cosw0 = std::cos(w0);
    float norm = 1.0f / ((A + 1.0f) + (A - 1.0f) * cosw0 + 2.0f * std::sqrt(A) * alpha);
    b0 = A * ((A + 1.0f) - (A - 1.0f) * cosw0 + 2.0f * std::sqrt(A) * alpha) * norm;
    b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosw0) * norm;
    b2 = A * ((A + 1.0f) - (A - 1.0f) * cosw0 - 2.0f * std::sqrt(A) * alpha) * norm;
    a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * cosw0) * norm;
    a2 = ((A + 1.0f) + (A - 1.0f) * cosw0 - 2.0f * std::sqrt(A) * alpha) * norm;
}

void calculateHighShelf(float freq, float q, float dbGain, float sr, float& b0, float& b1, float& b2, float& a1, float& a2) {
    float A = std::pow(10.0f, dbGain / 40.0f);
    float w0 = 2.0f * M_PI * freq / sr;
    float alpha = std::sin(w0) / 2.0f * std::sqrt((A + 1.0f / A) * (1.0f / q - 1.0f) + 2.0f);
    float cosw0 = std::cos(w0);
    float norm = 1.0f / ((A + 1.0f) - (A - 1.0f) * cosw0 + 2.0f * std::sqrt(A) * alpha);
    b0 = A * ((A + 1.0f) + (A - 1.0f) * cosw0 + 2.0f * std::sqrt(A) * alpha) * norm;
    b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw0) * norm;
    b2 = A * ((A + 1.0f) + (A - 1.0f) * cosw0 - 2.0f * std::sqrt(A) * alpha) * norm;
    a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosw0) * norm;
    a2 = ((A + 1.0f) - (A - 1.0f) * cosw0 - 2.0f * std::sqrt(A) * alpha) * norm;
}

void calculatePeaking(float freq, float q, float dbGain, float sr, float& b0, float& b1, float& b2, float& a1, float& a2) {
    float A = std::pow(10.0f, dbGain / 40.0f);
    float w0 = 2.0f * M_PI * freq / sr;
    float alpha = std::sin(w0) / (2.0f * q);
    float cosw0 = std::cos(w0);
    float norm = 1.0f / (1.0f + alpha / A);
    b0 = (1.0f + alpha * A) * norm;
    b1 = -2.0f * cosw0 * norm;
    b2 = (1.0f - alpha * A) * norm;
    a1 = -2.0f * cosw0 * norm;
    a2 = (1.0f - alpha / A) * norm;
}

void EQFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    if (m_states.size() != static_cast<size_t>(channels * 3)) {
        m_states.assign(channels * 3, BiquadState());
    }

    float b0, b1, b2, a1, a2;
    std::vector<float> floatSamples(sampleCount * channels);
    for (int i = 0; i < sampleCount * channels; ++i) floatSamples[i] = samples[i] / 32768.0f;

    // Apply Low Band (80Hz)
    calculateLowShelf(80.0f, 0.707f, m_lowGain, sampleRate, b0, b1, b2, a1, a2);
    for (int c = 0; c < channels; ++c) {
        for (int i = 0; i < sampleCount; ++i) {
            float x0 = floatSamples[i * channels + c];
            float y0 = b0 * x0 + b1 * m_states[c * 3 + 0].x1 + b2 * m_states[c * 3 + 0].x2 - a1 * m_states[c * 3 + 0].y1 - a2 * m_states[c * 3 + 0].y2;
            m_states[c * 3 + 0].x2 = m_states[c * 3 + 0].x1; m_states[c * 3 + 0].x1 = x0;
            m_states[c * 3 + 0].y2 = m_states[c * 3 + 0].y1; m_states[c * 3 + 0].y1 = y0;
            floatSamples[i * channels + c] = y0;
        }
    }

    // Apply Mid Band (1kHz)
    calculatePeaking(1000.0f, 1.0f, m_midGain, sampleRate, b0, b1, b2, a1, a2);
    for (int c = 0; c < channels; ++c) {
        for (int i = 0; i < sampleCount; ++i) {
            float x0 = floatSamples[i * channels + c];
            float y0 = b0 * x0 + b1 * m_states[c * 3 + 1].x1 + b2 * m_states[c * 3 + 1].x2 - a1 * m_states[c * 3 + 1].y1 - a2 * m_states[c * 3 + 1].y2;
            m_states[c * 3 + 1].x2 = m_states[c * 3 + 1].x1; m_states[c * 3 + 1].x1 = x0;
            m_states[c * 3 + 1].y2 = m_states[c * 3 + 1].y1; m_states[c * 3 + 1].y1 = y0;
            floatSamples[i * channels + c] = y0;
        }
    }

    // Apply High Band (10kHz)
    calculateHighShelf(10000.0f, 0.707f, m_highGain, sampleRate, b0, b1, b2, a1, a2);
    for (int c = 0; c < channels; ++c) {
        for (int i = 0; i < sampleCount; ++i) {
            float x0 = floatSamples[i * channels + c];
            float y0 = b0 * x0 + b1 * m_states[c * 3 + 2].x1 + b2 * m_states[c * 3 + 2].x2 - a1 * m_states[c * 3 + 2].y1 - a2 * m_states[c * 3 + 2].y2;
            m_states[c * 3 + 2].x2 = m_states[c * 3 + 2].x1; m_states[c * 3 + 2].x1 = x0;
            m_states[c * 3 + 2].y2 = m_states[c * 3 + 2].y1; m_states[c * 3 + 2].y1 = y0;
            floatSamples[i * channels + c] = y0;
        }
    }

    for (int i = 0; i < sampleCount * channels; ++i) {
        samples[i] = static_cast<int16_t>(std::clamp(floatSamples[i] * 32768.0f, -32768.0f, 32767.0f));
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

//=============================================================================
// DuckingFilter
//=============================================================================
void DuckingFilter::process(int16_t* samples, int sampleCount, int channels, int sampleRate) {
    if (!m_enabled) return;

    float targetGain = (m_triggerLevel > m_threshold) ? m_reduction : 1.0f;
    
    // Calculate smoothing coefficients
    float attackCoef = std::exp(-1.0f / (sampleRate * m_attack / 1000.0f));
    float releaseCoef = std::exp(-1.0f / (sampleRate * m_release / 1000.0f));
    
    int total = sampleCount * channels;
    for (int i = 0; i < total; ++i) {
        // Apply per-sample smoothing for ultra-smooth transitions
        if (targetGain < m_currentGain) {
            m_currentGain = attackCoef * m_currentGain + (1.0f - attackCoef) * targetGain;
        } else {
            m_currentGain = releaseCoef * m_currentGain + (1.0f - releaseCoef) * targetGain;
        }
        
        samples[i] = static_cast<int16_t>(std::clamp(samples[i] * m_currentGain, -32768.0f, 32767.0f));
    }
}

} // namespace Core
