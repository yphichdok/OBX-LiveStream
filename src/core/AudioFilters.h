#pragma once

#include "AudioFilter.h"
#include <cmath>
#include <vector>

namespace Core {

/**
 * @brief Input Gain and Output Volume filter
 */
class GainFilter : public AudioFilter {
public:
    virtual ~GainFilter() = default;
    QString name() const override;

    void setInputGain(float db) { m_inputGain = std::pow(10.0f, db / 20.0f); }
    void setOutputVolume(float db) { m_outputVolume = std::pow(10.0f, db / 20.0f); }

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_inputGain = 1.0f;
    float m_outputVolume = 1.0f;
};

/**
 * @brief 3-Band Equalizer (Low, Mid, High)
 */
class EQFilter : public AudioFilter {
public:
    virtual ~EQFilter() = default;
    QString name() const override;

    void setLowGain(float db) { m_lowGain = db; }
    void setMidGain(float db) { m_midGain = db; }
    void setHighGain(float db) { m_highGain = db; }

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_lowGain = 0.0f;
    float m_midGain = 0.0f;
    float m_highGain = 0.0f;

    // Simple Biquad state
    struct BiquadState {
        float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    std::vector<BiquadState> m_states; // One per channel per band

    void applyBiquad(float* data, int samples, float b0, float b1, float b2, float a1, float a2, BiquadState& state);
};

/**
 * @brief Dynamics processor (Compressor and Limiter)
 */
class DynamicsFilter : public AudioFilter {
public:
    virtual ~DynamicsFilter() = default;
    QString name() const override;

    void setThreshold(float db) { m_threshold = std::pow(10.0f, db / 20.0f); }
    void setRatio(float ratio) { m_ratio = ratio; }
    void setAttack(float ms) { m_attack = ms; }
    void setRelease(float ms) { m_release = ms; }
    void setLimiterEnabled(bool enabled) { m_limiterEnabled = enabled; }

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_threshold = 0.5f; // -6dB
    float m_ratio = 4.0f;
    float m_attack = 5.0f;
    float m_release = 50.0f;
    bool m_limiterEnabled = true;
    float m_envelope = 0.0f;
};

/**
 * @brief Noise Gate / Noise Suppression
 */
class NoiseFilter : public AudioFilter {
public:
    virtual ~NoiseFilter() = default;
    QString name() const override;

    void setThreshold(float db) { m_threshold = std::pow(10.0f, db / 20.0f); }
    void setHoldTime(float ms) { m_holdTime = ms; }

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_threshold = 0.01f; // -40dB
    float m_holdTime = 100.0f;
    float m_currentHold = 0.0f;
    bool m_gateOpen = false;
};

/**
 * @brief Stereo Balance / Panning
 */
class PanFilter : public AudioFilter {
public:
    virtual ~PanFilter() = default;
    QString name() const override;

    void setPan(float pan) { m_pan = pan; } // -1.0 (L) to 1.0 (R)

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_pan = 0.0f;
};

/**
 * @brief Smart Ducking filter (reducts volume based on an external trigger level)
 */
class DuckingFilter : public AudioFilter {
public:
    virtual ~DuckingFilter() = default;
    QString name() const override { return "Smart Ducking"; }

    void setExternalTriggerLevel(float level) { m_triggerLevel = level; }
    void setThreshold(float db) { m_threshold = std::pow(10.0f, db / 20.0f); }
    void setReduction(float db) { m_reduction = std::pow(10.0f, db / 20.0f); }
    void setAttack(float ms) { m_attack = ms; }
    void setRelease(float ms) { m_release = ms; }

    void process(int16_t* samples, int sampleCount, int channels, int sampleRate) override;

private:
    float m_triggerLevel = 0.0f;
    float m_threshold = 0.05f;   // -26dB
    float m_reduction = 0.1f;    // -20dB
    float m_attack = 50.0f;      // Smooth transition
    float m_release = 500.0f;    // Hold longer
    float m_currentGain = 1.0f;
};

} // namespace Core
