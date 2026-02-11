#include "VideoFrameProcessor.h"
#include "CaptureManager.h"
#include "VideoFilters.h"
#include <QDebug>

namespace Core {

VideoFrameProcessor::VideoFrameProcessor(QObject* parent)
    : QObject(parent)
{
}

void VideoFrameProcessor::registerCapture(
    const QString& captureId,
    std::shared_ptr<SkinSmoothFilter> skinFilter,
    std::shared_ptr<ColorGradingFilter> colorFilter,
    std::shared_ptr<LightingFilter> lightFilter,
    std::shared_ptr<SpecialEffectsFilter> specialFilter,
    std::shared_ptr<QualityEnhanceFilter> qualityFilter)
{
    FilterChain chain;
    chain.skinFilter = std::move(skinFilter);
    chain.colorFilter = std::move(colorFilter);
    chain.lightFilter = std::move(lightFilter);
    chain.specialFilter = std::move(specialFilter);
    chain.qualityFilter = std::move(qualityFilter);
    m_filterChains[captureId] = std::move(chain);
}

void VideoFrameProcessor::unregisterCapture(const QString& captureId)
{
    m_filterChains.remove(captureId);
}

void VideoFrameProcessor::processFrame(const QString& captureId, const QImage& frame)
{
    if (!m_captureManager) return;

    auto it = m_filterChains.find(captureId);
    if (it == m_filterChains.end()) {
        m_captureManager->setLastFrame(captureId, frame);
        return;
    }

    QImage filteredFrame = frame;
    const FilterChain& chain = it.value();

    if (chain.lightFilter) chain.lightFilter->process(filteredFrame);
    if (chain.colorFilter) chain.colorFilter->process(filteredFrame);
    if (chain.skinFilter) chain.skinFilter->process(filteredFrame);
    if (chain.specialFilter) chain.specialFilter->process(filteredFrame);
    if (chain.qualityFilter) chain.qualityFilter->process(filteredFrame);

    m_captureManager->setLastFrame(captureId, filteredFrame);
}

} // namespace Core
