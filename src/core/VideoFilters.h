#pragma once

#include "VideoFilter.h"
#include <algorithm>

namespace Core {

/**
 * @brief Adjusts Brightness, Contrast, and Saturation
 */
class ColorGradingFilter : public VideoFilter {
public:
    QString name() const override { return "Color Grading"; }
    
    void setBrightness(int value) { m_brightness = value; } // -100 to 100
    void setContrast(int value) { m_contrast = value; }     // -100 to 100
    void setSaturation(int value) { m_saturation = value; } // -100 to 100
    
    void process(QImage& image) override;

private:
    int m_brightness = 0;
    int m_contrast = 0;
    int m_saturation = 0;
};

/**
 * @brief Beauty effect / Skin smoothing (Surface blur / Bilateral style)
 */
class SkinSmoothFilter : public VideoFilter {
public:
    QString name() const override { return "Skin Smoothing"; }
    
    void setIntensity(int value) { m_intensity = value; } // 0 to 100
    
    void process(QImage& image) override;

private:
    int m_intensity = 0;
};

/**
 * @brief Exposure and Light adjustments
 */
class LightingFilter : public VideoFilter {
public:
    QString name() const override { return "Lighting"; }
    
    void setExposure(int value) { m_exposure = value; } // -100 to 100
    void setGamma(int value) { m_gamma = value; }       // 50 to 150 (0.5 to 1.5)
    
    void process(QImage& image) override;

private:
    int m_exposure = 0;
    int m_gamma = 100;
};

/**
 * @brief Special effects (Warm Pink, Cinematic, Mono, Grind)
 */
class SpecialEffectsFilter : public VideoFilter {
public:
    QString name() const override { return "Special Effects"; }
    
    void setWarmPink(int intensity) { m_warmPink = intensity; }   // 0 to 100
    void setCinematic(int intensity) { m_cinematic = intensity; } // 0 to 100
    void setMono(bool enabled) { m_mono = enabled; }
    void setGrind(int intensity) { m_grind = intensity; }         // 0 to 100
    
    void process(QImage& image) override;

private:
    int m_warmPink = 0;
    int m_cinematic = 0;
    bool m_mono = false;
    int m_grind = 0;
};

} // namespace Core
