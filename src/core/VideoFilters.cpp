#include "VideoFilters.h"
#include <cmath>

namespace Core {

void ColorGradingFilter::process(QImage& image) {
    if (!m_enabled || (m_brightness == 0 && m_contrast == 0 && m_saturation == 0)) return;
    
    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);
    }
    
    float contrastFactor = (259.0f * (m_contrast + 255.0f)) / (255.0f * (259.0f - m_contrast));
    float satFactor = (m_saturation + 100.0f) / 100.0f;
    
    int width = image.width();
    int height = image.height();
    
    for (int y = 0; y < height; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            int r = qRed(line[x]);
            int g = qGreen(line[x]);
            int b = qBlue(line[x]);
            int a = qAlpha(line[x]);
            
            // 1. Brightness
            if (m_brightness != 0) {
                r = std::clamp(r + m_brightness, 0, 255);
                g = std::clamp(g + m_brightness, 0, 255);
                b = std::clamp(b + m_brightness, 0, 255);
            }
            
            // 2. Contrast
            if (m_contrast != 0) {
                r = std::clamp(static_cast<int>(contrastFactor * (r - 128) + 128), 0, 255);
                g = std::clamp(static_cast<int>(contrastFactor * (g - 128) + 128), 0, 255);
                b = std::clamp(static_cast<int>(contrastFactor * (b - 128) + 128), 0, 255);
            }
            
            // 3. Saturation (Gray = 0.299R + 0.587G + 0.114B)
            if (m_saturation != 0) {
                float gray = 0.299f * r + 0.587f * g + 0.114f * b;
                r = std::clamp(static_cast<int>(gray + satFactor * (r - gray)), 0, 255);
                g = std::clamp(static_cast<int>(gray + satFactor * (g - gray)), 0, 255);
                b = std::clamp(static_cast<int>(gray + satFactor * (b - gray)), 0, 255);
            }
            
            line[x] = qRgba(r, g, b, a);
        }
    }
}

void SkinSmoothFilter::process(QImage& image) {
    if (!m_enabled || m_intensity <= 0) return;
    
    // Simple Box Blur approximation for performance, focused on skin tones
    // A real bilateral filter would be better but slower on CPU
    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);
    }
    
    QImage blurred = image.scaled(image.width() / 2, image.height() / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    blurred = blurred.scaled(image.width(), image.height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    
    int width = image.width();
    int height = image.height();
    float mix = m_intensity / 100.0f * 0.7f; // Max 70% blur blend
    
    for (int y = 0; y < height; ++y) {
        QRgb* lineOrig = reinterpret_cast<QRgb*>(image.scanLine(y));
        const QRgb* lineBlur = reinterpret_cast<const QRgb*>(blurred.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            int r = qRed(lineOrig[x]);
            int g = qGreen(lineOrig[x]);
            int b = qBlue(lineOrig[x]);
            
            // Skin tone detection (Simplified: R > G > B and R > 95, G > 40, B > 20)
            if (r > g && g > b && r > 95 && g > 40) {
                int rb = qRed(lineBlur[x]);
                int gb = qGreen(lineBlur[x]);
                int bb = qBlue(lineBlur[x]);
                
                r = static_cast<int>(r * (1.0f - mix) + rb * mix);
                g = static_cast<int>(g * (1.0f - mix) + gb * mix);
                b = static_cast<int>(b * (1.0f - mix) + bb * mix);
                lineOrig[x] = qRgba(r, g, b, qAlpha(lineOrig[x]));
            }
        }
    }
}

void LightingFilter::process(QImage& image) {
    if (!m_enabled || (m_exposure == 0 && m_gamma == 100)) return;

    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);
    }
    
    float expFactor = std::pow(2.0f, m_exposure / 50.0f);
    float gammaFactor = 100.0f / m_gamma;
    
    int width = image.width();
    int height = image.height();
    
    for (int y = 0; y < height; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            float r = qRed(line[x]) / 255.0f;
            float g = qGreen(line[x]) / 255.0f;
            float b = qBlue(line[x]) / 255.0f;
            
            // Exposure
            r *= expFactor;
            g *= expFactor;
            b *= expFactor;
            
            // Gamma
            if (m_gamma != 100) {
                r = std::pow(r, gammaFactor);
                g = std::pow(g, gammaFactor);
                b = std::pow(b, gammaFactor);
            }
            
            line[x] = qRgba(
                std::clamp(static_cast<int>(r * 255.0f), 0, 255),
                std::clamp(static_cast<int>(g * 255.0f), 0, 255),
                std::clamp(static_cast<int>(b * 255.0f), 0, 255),
                qAlpha(line[x])
            );
        }
    }
}

void SpecialEffectsFilter::process(QImage& image) {
    if (!m_enabled || (m_warmPink == 0 && m_cinematic == 0 && !m_mono && m_grind == 0)) return;

    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);
    }

    int width = image.width();
    int height = image.height();
    
    // Factors for performance
    float pinkFactor = m_warmPink / 100.0f;
    float cineFactor = m_cinematic / 100.0f;
    float grindFactor = m_grind / 100.0f;

    for (int y = 0; y < height; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            int r = qRed(line[x]);
            int g = qGreen(line[x]);
            int b = qBlue(line[x]);
            int a = qAlpha(line[x]);

            // 1. Mono (Grayscale)
            if (m_mono) {
                int gray = static_cast<int>(0.299f * r + 0.587f * g + 0.114f * b);
                r = g = b = gray;
            }

            // 2. Warm Cute Pink
            if (m_warmPink > 0) {
                // Boost red and slight blue, reduce green for pinkish warmth
                r = std::clamp(static_cast<int>(r + 30 * pinkFactor), 0, 255);
                g = std::clamp(static_cast<int>(g - 10 * pinkFactor), 0, 255);
                b = std::clamp(static_cast<int>(b + 15 * pinkFactor), 0, 255);
            }

            // 3. Cinematic (Teal/Orange-ish & High Contrast)
            if (m_cinematic > 0) {
                // Simplified cinematic: higher contrast + slight tint
                float luma = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
                // High contrast curve
                float c = (luma < 0.5f) ? (2.0f * luma * luma) : (1.0f - 2.0f * (1.0f - luma) * (1.0f - luma));
                float boost = c / (luma + 0.001f);
                
                r = std::clamp(static_cast<int>(r * boost * (1.0f + 0.1f * cineFactor)), 0, 255);
                g = std::clamp(static_cast<int>(g * boost), 0, 255);
                b = std::clamp(static_cast<int>(b * boost * (1.0f - 0.1f * cineFactor)), 0, 255);
            }

            // 4. Grind (Film Grain/Noise)
            if (m_grind > 0) {
                int noise = (std::rand() % (m_grind + 1)) - (m_grind / 2);
                r = std::clamp(r + noise, 0, 255);
                g = std::clamp(g + noise, 0, 255);
                b = std::clamp(b + noise, 0, 255);
            }

            line[x] = qRgba(r, g, b, a);
        }
    }
}

} // namespace Core
