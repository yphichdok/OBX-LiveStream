#include "VideoFilters.h"
#include <cmath>

namespace Core {

// --- QualityEnhanceFilter helpers: separable blur and unsharp mask ---
static void horizontalBlur3(const QImage& src, QImage& dst) {
    const int w = src.width();
    const int h = src.height();
    for (int y = 0; y < h; ++y) {
        const QRgb* s = reinterpret_cast<const QRgb*>(src.constScanLine(y));
        QRgb* d = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = 0; x < w; ++x) {
            int r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int dx = -1; dx <= 1; ++dx) {
                int nx = x + dx;
                if (nx >= 0 && nx < w) {
                    QRgb p = s[nx];
                    r += qRed(p); g += qGreen(p); b += qBlue(p); a += qAlpha(p);
                    ++n;
                }
            }
            if (n) {
                d[x] = qRgba(r / n, g / n, b / n, a / n);
            } else {
                d[x] = s[x];
            }
        }
    }
}

static void verticalBlur3(const QImage& src, QImage& dst) {
    const int w = src.width();
    const int h = src.height();
    for (int y = 0; y < h; ++y) {
        QRgb* d = reinterpret_cast<QRgb*>(dst.scanLine(y));
        for (int x = 0; x < w; ++x) {
            int r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                int ny = y + dy;
                if (ny >= 0 && ny < h) {
                    QRgb p = reinterpret_cast<const QRgb*>(src.constScanLine(ny))[x];
                    r += qRed(p); g += qGreen(p); b += qBlue(p); a += qAlpha(p);
                    ++n;
                }
            }
            if (n) {
                d[x] = qRgba(r / n, g / n, b / n, a / n);
            } else {
                d[x] = reinterpret_cast<const QRgb*>(src.constScanLine(y))[x];
            }
        }
    }
}

static QImage boxBlur3x3(const QImage& img) {
    QImage tmp(img.size(), img.format());
    QImage out(img.size(), img.format());
    horizontalBlur3(img, tmp);
    verticalBlur3(tmp, out);
    return out;
}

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

void QualityEnhanceFilter::process(QImage& image) {
    if (!m_enabled || (m_strength == 0 && m_lowLightBoost == 0)) return;

    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32) {
        image = image.convertToFormat(QImage::Format_ARGB32);
    }

    const int w = image.width();
    const int h = image.height();
    if (w < 3 || h < 3) return;

    // 1) Denoise: blend with 3x3 box blur to reduce noise (stronger in low light)
    float denoiseK = 0.0f;
    if (m_strength > 0 || m_lowLightBoost > 0) {
        denoiseK = (m_strength / 100.0f) * 0.35f + (m_lowLightBoost / 100.0f) * 0.45f; // max ~0.8
        denoiseK = std::min(denoiseK, 0.75f);
    }
    if (denoiseK > 0.01f) {
        QImage blurred = boxBlur3x3(image);
        for (int y = 0; y < h; ++y) {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            const QRgb* bline = reinterpret_cast<const QRgb*>(blurred.constScanLine(y));
            for (int x = 0; x < w; ++x) {
                int r = qRed(line[x]), g = qGreen(line[x]), b = qBlue(line[x]), a = qAlpha(line[x]);
                int br = qRed(bline[x]), bg = qGreen(bline[x]), bb = qBlue(bline[x]);
                line[x] = qRgba(
                    std::clamp(static_cast<int>(r * (1.0f - denoiseK) + br * denoiseK), 0, 255),
                    std::clamp(static_cast<int>(g * (1.0f - denoiseK) + bg * denoiseK), 0, 255),
                    std::clamp(static_cast<int>(b * (1.0f - denoiseK) + bb * denoiseK), 0, 255),
                    a
                );
            }
        }
    }

    // 2) Sharpen: unsharp mask for 4K-style clarity (only when strength > 0)
    float sharpenAmount = (m_strength / 100.0f) * 1.4f; // 0 to 1.4
    if (sharpenAmount > 0.02f) {
        QImage blurred = boxBlur3x3(image);
        for (int y = 0; y < h; ++y) {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            const QRgb* bline = reinterpret_cast<const QRgb*>(blurred.constScanLine(y));
            for (int x = 0; x < w; ++x) {
                int r = qRed(line[x]), g = qGreen(line[x]), b = qBlue(line[x]), a = qAlpha(line[x]);
                int br = qRed(bline[x]), bg = qGreen(bline[x]), bb = qBlue(bline[x]);
                r = std::clamp(static_cast<int>(r + sharpenAmount * (r - br)), 0, 255);
                g = std::clamp(static_cast<int>(g + sharpenAmount * (g - bg)), 0, 255);
                b = std::clamp(static_cast<int>(b + sharpenAmount * (b - bb)), 0, 255);
                line[x] = qRgba(r, g, b, a);
            }
        }
    }

    // 3) Low light boost: slight exposure and gamma lift to brighten dark scenes
    if (m_lowLightBoost > 0) {
        float lift = 1.0f + 0.18f * (m_lowLightBoost / 100.0f);
        float gamma = 1.0f / (1.0f + 0.2f * (m_lowLightBoost / 100.0f));
        for (int y = 0; y < h; ++y) {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < w; ++x) {
                float r = qRed(line[x]) / 255.0f;
                float g = qGreen(line[x]) / 255.0f;
                float b = qBlue(line[x]) / 255.0f;
                r = std::pow(std::min(r * lift, 1.0f), gamma);
                g = std::pow(std::min(g * lift, 1.0f), gamma);
                b = std::pow(std::min(b * lift, 1.0f), gamma);
                line[x] = qRgba(
                    std::clamp(static_cast<int>(r * 255.0f), 0, 255),
                    std::clamp(static_cast<int>(g * 255.0f), 0, 255),
                    std::clamp(static_cast<int>(b * 255.0f), 0, 255),
                    qAlpha(line[x])
                );
            }
        }
    }
}

// ============================================================================
// Step 7: Filter chain - Crop, LUT, Sharpen, ChromaKey, Blur
// ============================================================================

// CropFilter
QMap<QString, QVariant> CropFilter::parameters() const {
    QMap<QString, QVariant> m;
    m["cropRect"] = m_cropRect;
    return m;
}
void CropFilter::setParameters(const QMap<QString, QVariant>& p) {
    if (p.contains("cropRect")) m_cropRect = p["cropRect"].toRect();
}
void CropFilter::process(QImage& image) {
    if (!m_enabled || m_cropRect.isEmpty()) return;
    QRect bounds(0, 0, image.width(), image.height());
    QRect valid = m_cropRect.intersected(bounds);
    if (valid.isEmpty()) return;
    image = image.copy(valid);
}

// LUTFilter - stub; full LUT requires 3D table load
QMap<QString, QVariant> LUTFilter::parameters() const {
    QMap<QString, QVariant> m;
    m["lutPath"] = m_lutPath;
    m["intensity"] = m_intensity;
    return m;
}
void LUTFilter::setParameters(const QMap<QString, QVariant>& p) {
    if (p.contains("lutPath")) m_lutPath = p["lutPath"].toString();
    if (p.contains("intensity")) m_intensity = p["intensity"].toFloat();
}
void LUTFilter::process(QImage& image) {
    if (!m_enabled || m_lutPath.isEmpty() || m_intensity < 0.01f) return;
    // TODO: Load .cube LUT and apply 3D lookup; for now no-op
}

// SharpenFilter
QMap<QString, QVariant> SharpenFilter::parameters() const {
    QMap<QString, QVariant> m;
    m["amount"] = m_amount;
    return m;
}
void SharpenFilter::setParameters(const QMap<QString, QVariant>& p) {
    if (p.contains("amount")) m_amount = p["amount"].toInt();
}
void SharpenFilter::process(QImage& image) {
    if (!m_enabled || m_amount <= 0) return;
    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32)
        image = image.convertToFormat(QImage::Format_ARGB32);
    float k = (m_amount / 100.0f) * 1.5f;
    QImage blurred = boxBlur3x3(image);
    const int w = image.width(), h = image.height();
    for (int y = 0; y < h; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        const QRgb* bline = reinterpret_cast<const QRgb*>(blurred.constScanLine(y));
        for (int x = 0; x < w; ++x) {
            int r = std::clamp(static_cast<int>(qRed(line[x]) + k * (qRed(line[x]) - qRed(bline[x]))), 0, 255);
            int g = std::clamp(static_cast<int>(qGreen(line[x]) + k * (qGreen(line[x]) - qGreen(bline[x]))), 0, 255);
            int b = std::clamp(static_cast<int>(qBlue(line[x]) + k * (qBlue(line[x]) - qBlue(bline[x]))), 0, 255);
            line[x] = qRgba(r, g, b, qAlpha(line[x]));
        }
    }
}

// ChromaKeyFilter
QMap<QString, QVariant> ChromaKeyFilter::parameters() const {
    QMap<QString, QVariant> m;
    m["keyColor"] = m_keyColor;
    m["similarity"] = m_similarity;
    m["smoothness"] = m_smoothness;
    m["spill"] = m_spill;
    return m;
}
void ChromaKeyFilter::setParameters(const QMap<QString, QVariant>& p) {
    if (p.contains("keyColor")) m_keyColor = p["keyColor"].value<QColor>();
    if (p.contains("similarity")) m_similarity = p["similarity"].toInt();
    if (p.contains("smoothness")) m_smoothness = p["smoothness"].toInt();
    if (p.contains("spill")) m_spill = p["spill"].toInt();
}
void ChromaKeyFilter::process(QImage& image) {
    if (!m_enabled) return;
    if (image.format() != QImage::Format_ARGB32 && image.format() != QImage::Format_RGB32)
        image = image.convertToFormat(QImage::Format_ARGB32);
    float sim = m_similarity / 100.0f * 0.6f;
    float sm = m_smoothness / 100.0f * 0.3f;
    int kr = m_keyColor.red(), kg = m_keyColor.green(), kb = m_keyColor.blue();
    const int w = image.width(), h = image.height();
    for (int y = 0; y < h; ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < w; ++x) {
            int r = qRed(line[x]), g = qGreen(line[x]), b = qBlue(line[x]), a = qAlpha(line[x]);
            float dr = (r - kr) / 255.0f, dg = (g - kg) / 255.0f, db = (b - kb) / 255.0f;
            float dist = std::sqrt(dr * dr + dg * dg + db * db);
            float alpha = 1.0f - std::clamp((dist - sim) / (sm + 0.001f), 0.0f, 1.0f);
            if (alpha < 0.01f) {
                line[x] = qRgba(0, 0, 0, 0);
            } else {
                int na = std::clamp(static_cast<int>(a * alpha), 0, 255);
                line[x] = qRgba(r, g, b, na);
            }
        }
    }
}

// BlurFilter
QMap<QString, QVariant> BlurFilter::parameters() const {
    QMap<QString, QVariant> m;
    m["radius"] = m_radius;
    return m;
}
void BlurFilter::setParameters(const QMap<QString, QVariant>& p) {
    if (p.contains("radius")) m_radius = p["radius"].toInt();
}
void BlurFilter::process(QImage& image) {
    if (!m_enabled || m_radius <= 0) return;
    QImage cur = image;
    for (int i = 0; i < m_radius; ++i) {
        cur = boxBlur3x3(cur);
    }
    image = cur;
}

} // namespace Core
