#pragma once

#include <QImage>
#include <QPainter>
#include <QTimer>
#include <QPropertyAnimation>
#include <memory>
#include "LowerThirdPanel.h"

namespace UI {

/**
 * @brief Renders lower third overlays on video frames
 * 
 * Handles:
 * - Text rendering with custom colors and fonts
 * - Background colors, gradients, and images
 * - Logo rendering
 * - Highlight borders
 * - Social media icons
 * - Animations (slide, fade)
 * - Position and padding
 */
class LowerThirdRenderer : public QObject {
    Q_OBJECT

public:
    explicit LowerThirdRenderer(QObject* parent = nullptr);
    ~LowerThirdRenderer();

    /**
     * @brief Render lower third overlay on an existing frame
     * @param baseFrame The video frame to render on top of
     * @param item The lower third configuration
     * @param animationProgress 0.0 (start) to 1.0 (fully visible)
     * @return Frame with lower third rendered
     */
    QImage renderLowerThird(const QImage& baseFrame, 
                           const LowerThirdItem* item,
                           float animationProgress = 1.0f);

    /**
     * @brief Get the bounding rect for a lower third at a position
     */
    QRect calculateBounds(const QSize& frameSize, 
                         const LowerThirdItem* item,
                         const QSize& contentSize);

    /**
     * @brief Calculate the size needed for the lower third content
     */
    QSize calculateContentSize(const LowerThirdItem* item, 
                              const QSize& frameSize);

private:
    void drawBackground(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    void drawBackgroundImage(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    void drawHighlight(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    void drawLogo(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    void drawText(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    void drawSocialIcons(QPainter& painter, const QRect& bounds, const LowerThirdItem* item);
    
    QRect applyAnimation(const QRect& bounds, 
                        const LowerThirdItem* item,
                        float animationProgress,
                        const QSize& frameSize);
    
    // Cache for loaded images
    QMap<QString, QImage> m_imageCache;
};

/**
 * @brief Manages active lower third displays with timing and animation
 */
class LowerThirdManager : public QObject {
    Q_OBJECT

public:
    explicit LowerThirdManager(QObject* parent = nullptr);
    ~LowerThirdManager();

    /**
     * @brief Show a lower third
     * @param item The lower third to display
     */
    void showLowerThird(const LowerThirdItem* item);

    /**
     * @brief Stop/hide current lower third
     */
    void hideLowerThird();

    /**
     * @brief Check if a lower third is currently active
     */
    bool isActive() const { return m_active; }

    /**
     * @brief Get current animation progress (0.0 to 1.0)
     */
    float getAnimationProgress() const;

    /**
     * @brief Get the currently active lower third item
     */
    const LowerThirdItem* getCurrentItem() const { return m_currentItem; }

signals:
    void stateChanged();
    void finished();

private slots:
    void updateAnimation();
    void onDisplayTimeout();

private:
    LowerThirdRenderer* m_renderer = nullptr;
    const LowerThirdItem* m_currentItem = nullptr;
    
    bool m_active = false;
    bool m_animatingIn = false;
    bool m_animatingOut = false;
    
    qint64 m_animationStartTime = 0;
    qint64 m_displayStartTime = 0;
    int m_animationDuration = 500; // ms
    int m_displayDuration = 5000;  // ms
    
    QTimer* m_animationTimer = nullptr;
    QTimer* m_displayTimer = nullptr;
};

} // namespace UI
