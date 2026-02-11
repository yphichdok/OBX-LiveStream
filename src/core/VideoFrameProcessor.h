#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QImage>
#include <memory>

namespace Core {

class SkinSmoothFilter;
class ColorGradingFilter;
class LightingFilter;
class SpecialEffectsFilter;
class QualityEnhanceFilter;
class CaptureManager;

/**
 * @brief Runs video filter processing on a dedicated thread
 *
 * Step 2: Video processing (filters, scaling, color conversion) runs off main thread
 * to prevent dropped frames and UI jank.
 */
class VideoFrameProcessor : public QObject {
    Q_OBJECT

public:
    explicit VideoFrameProcessor(QObject* parent = nullptr);

    /**
     * @brief Register a capture with its filter chain (called from main thread when adding capture)
     */
    void registerCapture(
        const QString& captureId,
        std::shared_ptr<SkinSmoothFilter> skinFilter,
        std::shared_ptr<ColorGradingFilter> colorFilter,
        std::shared_ptr<LightingFilter> lightFilter,
        std::shared_ptr<SpecialEffectsFilter> specialFilter,
        std::shared_ptr<QualityEnhanceFilter> qualityFilter);

    /**
     * @brief Unregister a capture (called when stopping capture)
     */
    void unregisterCapture(const QString& captureId);

public slots:
    /**
     * @brief Process a raw frame (runs on processing thread; connect with Qt::QueuedConnection)
     */
    void processFrame(const QString& captureId, const QImage& frame);

private:
    struct FilterChain {
        std::shared_ptr<SkinSmoothFilter> skinFilter;
        std::shared_ptr<ColorGradingFilter> colorFilter;
        std::shared_ptr<LightingFilter> lightFilter;
        std::shared_ptr<SpecialEffectsFilter> specialFilter;
        std::shared_ptr<QualityEnhanceFilter> qualityFilter;
    };
    QMap<QString, FilterChain> m_filterChains;
    CaptureManager* m_captureManager = nullptr;  // Set by CaptureManager; friend access

    friend class CaptureManager;
};

} // namespace Core
