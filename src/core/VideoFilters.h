#pragma once

#include "VideoFilter.h"
#include "FilterChain.h"
#include <algorithm>
#include <QRect>
#include <QColor>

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

/**
 * @brief High-quality 4K-style enhancement: denoise + sharpening + optional low-light boost.
 *        Reduces noise (especially in low light), adds clarity/sharpness for a crisp 4K look.
 */
class QualityEnhanceFilter : public VideoFilter {
public:
    QString name() const override { return "Quality / 4K Enhance"; }
    
    void setStrength(int value) { m_strength = value; }       // 0 to 100 (denoise + sharpening)
    void setLowLightBoost(int value) { m_lowLightBoost = value; } // 0 to 100 (extra denoise + brightness)
    
    void process(QImage& image) override;

private:
    int m_strength = 0;      // 0 = off
    int m_lowLightBoost = 0; // 0 = off
};

// ============================================================================
// Step 7: Filter chain - modular source filters
// ============================================================================

/**
 * @brief Crop filter - crop to rectangle (order-dependent)
 */
class CropFilter : public VideoFilter {
public:
    QString name() const override { return "Crop"; }
    QString typeId() const override { return FilterType::Crop; }
    void setCropRect(const QRect& r) { m_cropRect = r; }
    QRect cropRect() const { return m_cropRect; }
    QMap<QString, QVariant> parameters() const override;
    void setParameters(const QMap<QString, QVariant>& p) override;
    void process(QImage& image) override;
private:
    QRect m_cropRect;
};

/**
 * @brief LUT (Look-Up Table) filter - color grading via 3D LUT
 */
class LUTFilter : public VideoFilter {
public:
    QString name() const override { return "LUT"; }
    QString typeId() const override { return FilterType::LUT; }
    void setLutPath(const QString& path) { m_lutPath = path; }
    void setIntensity(float f) { m_intensity = qBound(0.0f, f, 1.0f); }
    QMap<QString, QVariant> parameters() const override;
    void setParameters(const QMap<QString, QVariant>& p) override;
    void process(QImage& image) override;
private:
    QString m_lutPath;
    float m_intensity = 1.0f;
};

/**
 * @brief Sharpen filter - unsharp mask
 */
class SharpenFilter : public VideoFilter {
public:
    QString name() const override { return "Sharpen"; }
    QString typeId() const override { return FilterType::Sharpen; }
    void setAmount(int value) { m_amount = qBound(0, value, 100); } // 0-100
    int amount() const { return m_amount; }
    QMap<QString, QVariant> parameters() const override;
    void setParameters(const QMap<QString, QVariant>& p) override;
    void process(QImage& image) override;
private:
    int m_amount = 0;
};

/**
 * @brief Chroma key - green screen removal
 */
class ChromaKeyFilter : public VideoFilter {
public:
    QString name() const override { return "Chroma Key"; }
    QString typeId() const override { return FilterType::ChromaKey; }
    void setColor(QColor c) { m_keyColor = c; }
    void setSimilarity(int v) { m_similarity = qBound(0, v, 100); }
    void setSmoothness(int v) { m_smoothness = qBound(0, v, 100); }
    void setSpill(int v) { m_spill = qBound(0, v, 100); }
    QMap<QString, QVariant> parameters() const override;
    void setParameters(const QMap<QString, QVariant>& p) override;
    void process(QImage& image) override;
private:
    QColor m_keyColor = QColor(0, 255, 0);
    int m_similarity = 70;
    int m_smoothness = 50;
    int m_spill = 50;
};

/**
 * @brief Blur filter - Gaussian-style blur
 */
class BlurFilter : public VideoFilter {
public:
    QString name() const override { return "Blur"; }
    QString typeId() const override { return FilterType::Blur; }
    void setRadius(int r) { m_radius = qBound(0, r, 50); }
    int radius() const { return m_radius; }
    QMap<QString, QVariant> parameters() const override;
    void setParameters(const QMap<QString, QVariant>& p) override;
    void process(QImage& image) override;
private:
    int m_radius = 0;
};

} // namespace Core
