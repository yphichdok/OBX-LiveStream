#include "LowerThirdRenderer.h"
#include <QFont>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPainterPath>
#include <QDateTime>
#include <QDebug>
#include <cmath>

namespace UI {

//=============================================================================
// LowerThirdRenderer Implementation
//=============================================================================

LowerThirdRenderer::LowerThirdRenderer(QObject* parent)
    : QObject(parent)
{
}

LowerThirdRenderer::~LowerThirdRenderer() {
}

QImage LowerThirdRenderer::renderLowerThird(const QImage& baseFrame, 
                                            const LowerThirdItem* item,
                                            float animationProgress) {
    if (!item) {
        qDebug() << "LowerThirdRenderer: NULL item!";
        return baseFrame;
    }
    
    if (baseFrame.isNull()) {
        qDebug() << "LowerThirdRenderer: NULL baseFrame!";
        return baseFrame;
    }

    // Reduced debug output for performance
    static int renderCount = 0;
    if (renderCount++ % 60 == 0) { // Log every 2 seconds
        qDebug() << "LowerThirdRenderer: Rendering" << item->name << "at progress" << animationProgress;
    }

    // Create a copy in a format that supports full color/alpha for overlay drawing
    QImage result = baseFrame.copy();
    if (result.format() != QImage::Format_ARGB32 && result.format() != QImage::Format_RGB32) {
        result = result.convertToFormat(QImage::Format_ARGB32);
    }
    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // Calculate content size and position
    QSize contentSize = calculateContentSize(item, baseFrame.size());
    QRect bounds = calculateBounds(baseFrame.size(), item, contentSize);
    
    // Wipe animation: use clipping so content is revealed gradually
    if ((item->animation == "wipe-right" || item->animation == "wipe-left") && animationProgress < 1.0f) {
        int wipeWidth = static_cast<int>(bounds.width() * animationProgress);
        QRect clipRect = bounds;
        if (item->animation == "wipe-right") {
            clipRect.setWidth(wipeWidth);
        } else {
            clipRect.setX(bounds.right() - wipeWidth);
            clipRect.setWidth(wipeWidth);
        }
        painter.setClipRect(clipRect);
    }
    
    // Apply animation offset for slide/scale/bounce
    QRect drawBounds = applyAnimation(bounds, item, animationProgress, baseFrame.size());

    // Apply overall opacity based on animation progress (for fade, none, and others)
    painter.setOpacity(animationProgress);

    // Draw layers in order
    drawBackground(painter, drawBounds, item);
    drawBackgroundImage(painter, drawBounds, item);
    drawHighlight(painter, drawBounds, item);
    drawLogo(painter, drawBounds, item);
    drawText(painter, drawBounds, item);
    drawSocialIcons(painter, drawBounds, item);

    painter.setClipRect(QRect(), Qt::NoClip); // clear wipe clip if set
    painter.end();
    return result;
}

QSize LowerThirdRenderer::calculateContentSize(const LowerThirdItem* item, 
                                                const QSize& frameSize) {
    QString tpl = item->templateId;
    
    // Larger, professional font sizes (match drawText)
    int mainFontSize = 34;
    int subFontSize = 20;
    if (tpl == "minimal" || tpl == "pill") {
        mainFontSize = 26;
        subFontSize = 16;
    } else if (tpl == "banner" || tpl == "full-width" || tpl == "floating" || tpl == "duotone") {
        mainFontSize = 38;
        subFontSize = 22;
    }

    QFont mainFont;
    mainFont.setStyleHint(QFont::SansSerif);
    mainFont.setPointSize(mainFontSize);
    mainFont.setWeight(QFont::Bold);
    QFont subtitleFont;
    subtitleFont.setStyleHint(QFont::SansSerif);
    subtitleFont.setPointSize(subFontSize);
    QFontMetrics mainMetrics(mainFont);
    QFontMetrics subtitleMetrics(subtitleFont);

    QString mainText = item->mainText.isEmpty() ? QStringLiteral("Name") : item->mainText;
    QString subText = item->subtitle.isEmpty() ? QStringLiteral("Title / Subtitle") : item->subtitle;
    int textWidth = qMax(mainMetrics.horizontalAdvance(mainText),
                         subtitleMetrics.horizontalAdvance(subText));
    
    int contentWidth = textWidth + item->paddingLeft + item->paddingRight;
    if (!item->logoPath.isEmpty()) {
        contentWidth += item->logoWidth + 24;
    }

    // Larger minimum width for professional presence (35% of frame)
    int minWidth = static_cast<int>(frameSize.width() * 0.35);
    int maxWidth = static_cast<int>(frameSize.width() * 0.88);
    
    // Minimum bar width for readability
    minWidth = qMax(minWidth, 380);
    
    if (tpl == "full-width" || tpl == "banner") {
        contentWidth = static_cast<int>(frameSize.width() * 0.94);
        minWidth = contentWidth;
        maxWidth = contentWidth;
    } else if (tpl == "pill" || tpl == "minimal") {
        maxWidth = qMin(frameSize.width() / 2, 520);
        minWidth = qMax(minWidth, 320);
    }
    
    contentWidth = qBound(minWidth, contentWidth, maxWidth);

    int lineSpacing = subFontSize > 16 ? 12 : 8;
    int textHeight = mainMetrics.height() + subtitleMetrics.height() + lineSpacing;
    int contentHeight = textHeight + item->paddingTop + item->paddingBottom;
    
    // Professional minimum height: substantial bar (80–100px)
    const int minBarHeight = 88;
    contentHeight = qMax(contentHeight, minBarHeight);
    
    if (tpl == "pill" || tpl == "minimal") {
        contentHeight = qMax(contentHeight, 56);
    }

    return QSize(contentWidth, contentHeight);
}

QRect LowerThirdRenderer::calculateBounds(const QSize& frameSize, 
                                          const LowerThirdItem* item,
                                          const QSize& contentSize) {
    int x = 0, y = 0;
    // Professional spacing from edges (larger margin for lower thirds)
    int marginH = 48;
    int marginV = 52;

    // Horizontal positioning
    if (item->position.contains("left")) {
        x = marginH;
    } else if (item->position.contains("right")) {
        x = frameSize.width() - contentSize.width() - marginH;
    } else { // center
        x = (frameSize.width() - contentSize.width()) / 2;
    }

    // Vertical positioning
    if (item->position.contains("lower")) {
        y = frameSize.height() - contentSize.height() - marginV;
    } else if (item->position.contains("upper")) {
        y = marginV;
    } else { // center
        y = (frameSize.height() - contentSize.height()) / 2;
    }

    return QRect(x, y, contentSize.width(), contentSize.height());
}

QRect LowerThirdRenderer::applyAnimation(const QRect& bounds, 
                                         const LowerThirdItem* item,
                                         float animationProgress,
                                         const QSize& frameSize) {
    if (animationProgress >= 1.0f || item->animation == "none" || item->animation == "fade") {
        return bounds;
    }
    // Wipe animations are handled via clipping in renderLowerThird, not by moving bounds
    if (item->animation == "wipe-left" || item->animation == "wipe-right") {
        return bounds;
    }

    QRect animatedBounds = bounds;
    float t = animationProgress;

    if (item->animation == "slide-left") {
        int offset = static_cast<int>(bounds.width() * (1.0f - t));
        animatedBounds.moveLeft(bounds.x() - offset);
    } else if (item->animation == "slide-right") {
        int offset = static_cast<int>(bounds.width() * (1.0f - t));
        animatedBounds.moveLeft(bounds.x() + offset);
    } else if (item->animation == "slide-bottom") {
        int offset = static_cast<int>(bounds.height() * (1.0f - t));
        animatedBounds.moveTop(bounds.y() + offset);
    } else if (item->animation == "slide-top") {
        int offset = static_cast<int>(bounds.height() * (1.0f - t));
        animatedBounds.moveTop(bounds.y() - offset);
    } else if (item->animation == "scale-in") {
        // Scale from 0.5 to 1.0 with easing
        float scale = 0.5f + 0.5f * t;
        int w = static_cast<int>(bounds.width() * scale);
        int h = static_cast<int>(bounds.height() * scale);
        animatedBounds = QRect(
            bounds.x() + (bounds.width() - w) / 2,
            bounds.y() + (bounds.height() - h) / 2,
            w, h);
    } else if (item->animation == "bounce") {
        // Overshoot then settle (ease out back style)
        float overshoot = 1.2f;
        float s;
        if (t < 0.7f) {
            s = (t / 0.7f) * overshoot;
        } else {
            s = overshoot + (1.0f - overshoot) * ((t - 0.7f) / 0.3f);
        }
        s = qBound(0.0f, s, 1.0f);
        int w = static_cast<int>(bounds.width() * s);
        int h = static_cast<int>(bounds.height() * s);
        animatedBounds = QRect(
            bounds.x() + (bounds.width() - w) / 2,
            bounds.y() + (bounds.height() - h) / 2,
            w, h);
    }

    return animatedBounds;
}

void LowerThirdRenderer::drawBackground(QPainter& painter, 
                                        const QRect& bounds, 
                                        const LowerThirdItem* item) {
    painter.save();

    // Set opacity
    qreal opacity = item->backgroundOpacity / 100.0;
    painter.setOpacity(painter.opacity() * opacity);

    if (item->useGradient) {
        // Create gradient
        QLinearGradient gradient;
        
        if (item->gradientDirection == "horizontal") {
            gradient = QLinearGradient(bounds.left(), bounds.top(), 
                                      bounds.right(), bounds.top());
        } else if (item->gradientDirection == "vertical") {
            gradient = QLinearGradient(bounds.left(), bounds.top(), 
                                      bounds.left(), bounds.bottom());
        } else { // diagonal
            gradient = QLinearGradient(bounds.topLeft(), bounds.bottomRight());
        }
        
        if (item->templateId == "duotone") {
            // Editorial two-tone: sharp block split (~35% / 65%)
            gradient.setColorAt(0, item->gradientColor1);
            gradient.setColorAt(0.35, item->gradientColor1);
            gradient.setColorAt(0.35, item->gradientColor2);
            gradient.setColorAt(1, item->gradientColor2);
        } else {
            gradient.setColorAt(0, item->gradientColor1);
            gradient.setColorAt(1, item->gradientColor2);
        }
        
        painter.setBrush(gradient);
    } else {
        // Solid color
        painter.setBrush(QBrush(item->backgroundColor));
    }

    painter.setPen(Qt::NoPen);
    
    // Template-based shape and corner radius
    QString tpl = item->templateId;
    int radius = 12;
    if (tpl == "pill" || tpl == "minimal") {
        radius = qMin(bounds.width(), bounds.height()) / 2;
    } else if (tpl == "full-width" || tpl == "banner") {
        radius = 8;
    } else if (tpl == "corner-stripe") {
        radius = 10;
    } else if (tpl == "glass") {
        radius = 16;
    } else if (tpl == "neon") {
        radius = 8;
    } else if (tpl == "floating") {
        radius = 24;
    } else if (tpl == "stripe") {
        radius = 10;
    } else if (tpl == "duotone") {
        radius = 8;
    }
    
    if (tpl == "geometric") {
        // Angled parallelogram (slant to the right)
        const int skew = qMin(28, bounds.width() / 4);
        QPainterPath path;
        path.moveTo(bounds.x(), bounds.y());
        path.lineTo(bounds.x() + bounds.width() - skew, bounds.y());
        path.lineTo(bounds.x() + bounds.width(), bounds.y() + bounds.height());
        path.lineTo(bounds.x() + skew, bounds.y() + bounds.height());
        path.closeSubpath();
        painter.drawPath(path);
    } else {
        painter.drawRoundedRect(bounds, radius, radius);
    }

    painter.restore();
}

void LowerThirdRenderer::drawBackgroundImage(QPainter& painter, 
                                             const QRect& bounds, 
                                             const LowerThirdItem* item) {
    if (item->backgroundImagePath.isEmpty()) {
        return;
    }

    painter.save();

    // Load or get from cache
    QImage bgImage;
    if (m_imageCache.contains(item->backgroundImagePath)) {
        bgImage = m_imageCache[item->backgroundImagePath];
    } else {
        bgImage.load(item->backgroundImagePath);
        if (!bgImage.isNull()) {
            m_imageCache[item->backgroundImagePath] = bgImage;
        }
    }

    if (!bgImage.isNull()) {
        // Scale to fit bounds
        QImage scaled = bgImage.scaled(bounds.size(), 
                                       Qt::KeepAspectRatioByExpanding, 
                                       Qt::SmoothTransformation);
        
        // Apply opacity
        qreal opacity = item->backgroundImageOpacity / 100.0;
        painter.setOpacity(painter.opacity() * opacity);
        
        // Draw with rounded corners
        painter.setClipRect(bounds);
        QPainterPath path;
        path.addRoundedRect(bounds, 8, 8);
        painter.setClipPath(path);
        
        painter.drawImage(bounds, scaled);
    }

    painter.restore();
}

void LowerThirdRenderer::drawHighlight(QPainter& painter, 
                                       const QRect& bounds, 
                                       const LowerThirdItem* item) {
    if (!item->useHighlight) {
        return;
    }

    painter.save();
    
    QPen highlightPen(item->highlightColor, item->highlightThickness);
    painter.setPen(highlightPen);
    painter.setBrush(Qt::NoBrush);

    // Glass template: full soft border
    if (item->templateId == "glass") {
        painter.drawRoundedRect(bounds, 16, 16);
    } else if (item->highlightPosition == "all") {
        painter.drawRoundedRect(bounds, 8, 8);
    } else if (item->highlightPosition == "left") {
        painter.drawLine(bounds.topLeft(), bounds.bottomLeft());
    } else if (item->highlightPosition == "right") {
        painter.drawLine(bounds.topRight(), bounds.bottomRight());
    } else if (item->highlightPosition == "top") {
        painter.drawLine(bounds.topLeft(), bounds.topRight());
    } else if (item->highlightPosition == "bottom") {
        painter.drawLine(bounds.bottomLeft(), bounds.bottomRight());
    }

    painter.restore();
}

void LowerThirdRenderer::drawLogo(QPainter& painter, 
                                  const QRect& bounds, 
                                  const LowerThirdItem* item) {
    if (item->logoPath.isEmpty()) {
        return;
    }

    painter.save();

    // Load or get from cache
    QImage logo;
    if (m_imageCache.contains(item->logoPath)) {
        logo = m_imageCache[item->logoPath];
    } else {
        logo.load(item->logoPath);
        if (!logo.isNull()) {
            m_imageCache[item->logoPath] = logo;
        }
    }

    if (!logo.isNull()) {
        // Scale logo
        QImage scaledLogo = logo.scaled(item->logoWidth, item->logoHeight, 
                                       Qt::KeepAspectRatio, 
                                       Qt::SmoothTransformation);
        
        // Calculate position
        int logoX = bounds.x() + item->paddingLeft;
        int logoY = bounds.y() + (bounds.height() - scaledLogo.height()) / 2;
        
        if (item->logoPosition == "right") {
            logoX = bounds.right() - item->paddingRight - scaledLogo.width();
        } else if (item->logoPosition == "center") {
            logoX = bounds.x() + (bounds.width() - scaledLogo.width()) / 2;
        }

        // Apply opacity
        qreal opacity = item->logoOpacity / 100.0;
        painter.setOpacity(painter.opacity() * opacity);
        
        painter.drawImage(logoX, logoY, scaledLogo);
    }

    painter.restore();
}

void LowerThirdRenderer::drawText(QPainter& painter, 
                                  const QRect& bounds, 
                                  const LowerThirdItem* item) {
    painter.save();

    // Fallback text so something is always visible
    QString mainText = item->mainText;
    if (mainText.isEmpty()) mainText = QStringLiteral("Name");
    QString subtitle = item->subtitle;
    if (subtitle.isEmpty()) subtitle = QStringLiteral("Title / Subtitle");

    QString tpl = item->templateId;
    int mainFontSize = 34;
    int subFontSize = 20;
    if (tpl == "minimal" || tpl == "pill") {
        mainFontSize = 26;
        subFontSize = 16;
    } else if (tpl == "banner" || tpl == "full-width" || tpl == "floating" || tpl == "duotone") {
        mainFontSize = 38;
        subFontSize = 22;
    }

    // Force opaque, high-contrast colors so text is always visible
    QColor mainColor = item->mainColor;
    if (!mainColor.isValid() || mainColor.alpha() < 200) mainColor = Qt::white;
    mainColor.setAlpha(255);
    QColor subColor = item->subtitleColor;
    if (!subColor.isValid() || subColor.alpha() < 200) subColor = QColor(230, 230, 230);
    subColor.setAlpha(255);

    painter.setOpacity(1.0);

    QRect textArea = bounds.adjusted(item->paddingLeft, item->paddingTop,
                                     -item->paddingRight, -item->paddingBottom);
    
    if (!item->logoPath.isEmpty() && item->logoPosition == "left") {
        textArea.adjust(item->logoWidth + 24, 0, 0, 0);
    } else if (!item->logoPath.isEmpty() && item->logoPosition == "right") {
        textArea.adjust(0, 0, -(item->logoWidth + 24), 0);
    }

    if (textArea.width() < 20 || textArea.height() < 20) {
        painter.restore();
        return;
    }

    QFont mainFont;
    mainFont.setStyleHint(QFont::SansSerif);
    mainFont.setPointSize(mainFontSize);
    mainFont.setWeight(QFont::Bold);
    painter.setFont(mainFont);
    
    QFontMetrics mainMetrics(mainFont);
    int mainTextY = textArea.top();
    int mainHeight = mainMetrics.height();
    int lineGap = subFontSize > 16 ? 10 : 6;
    QRect mainRect(textArea.x(), mainTextY, textArea.width(), mainHeight + 8);

    // Black outline (1px) so text is readable on any background
    painter.setPen(QColor(0, 0, 0, 255));
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx != 0 || dy != 0)
                painter.drawText(mainRect.translated(dx, dy), Qt::AlignLeft | Qt::AlignVCenter, mainText);
    painter.setPen(mainColor);
    painter.drawText(mainRect, Qt::AlignLeft | Qt::AlignVCenter, mainText);

    // Subtitle
    QFont subtitleFont;
    subtitleFont.setStyleHint(QFont::SansSerif);
    subtitleFont.setPointSize(subFontSize);
    painter.setFont(subtitleFont);
    
    int subtitleY = mainTextY + mainHeight + lineGap;
    QRect subRect(textArea.x(), subtitleY, textArea.width(), textArea.bottom() - subtitleY);
    if (subRect.height() < 8) { painter.restore(); return; }

    painter.setPen(QColor(0, 0, 0, 255));
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx != 0 || dy != 0)
                painter.drawText(subRect.translated(dx, dy), Qt::AlignLeft | Qt::AlignTop, subtitle);
    painter.setPen(subColor);
    painter.drawText(subRect, Qt::AlignLeft | Qt::AlignTop, subtitle);

    painter.restore();
}

void LowerThirdRenderer::drawSocialIcons(QPainter& painter, 
                                        const QRect& bounds, 
                                        const LowerThirdItem* item) {
    if (item->socialIcons.isEmpty()) {
        return;
    }

    painter.save();

    // Calculate position for social icons
    int iconSize = item->socialIconSize;
    int spacing = 8;
    int totalWidth = item->socialIcons.count() * (iconSize + spacing) - spacing;
    
    int x = bounds.x() + item->paddingLeft;
    int y = bounds.y() + item->paddingTop;
    
    if (item->socialIconsPosition.contains("right")) {
        x = bounds.right() - item->paddingRight - totalWidth;
    }
    if (item->socialIconsPosition.contains("bottom")) {
        y = bounds.bottom() - item->paddingBottom - iconSize;
    }

    // Draw each social icon (simplified - using text labels for now)
    QFont iconFont("Arial", 10);
    painter.setFont(iconFont);
    painter.setPen(Qt::white);
    
    for (const QString& socialIcon : item->socialIcons) {
        QStringList parts = socialIcon.split(":");
        if (parts.size() >= 2) {
            QString platform = parts[0];
            
            QString label = "?";
            if (platform == "twitter") label = "X";
            else if (platform == "instagram") label = "IG";
            else if (platform == "youtube") label = "YT";
            else if (platform == "facebook") label = "FB";
            else if (platform == "linkedin") label = "IN";
            else if (platform == "tiktok") label = "TT";
            else if (platform == "discord") label = "DC";
            else if (platform == "website") label = "WW";

            QRect iconRect(x, y, iconSize, iconSize);
            painter.drawText(iconRect, Qt::AlignCenter, label);
            
            x += iconSize + spacing;
        }
    }

    painter.restore();
}

//=============================================================================
// LowerThirdManager Implementation
//=============================================================================

LowerThirdManager::LowerThirdManager(QObject* parent)
    : QObject(parent)
{
    m_renderer = new LowerThirdRenderer(this);
    
    m_animationTimer = new QTimer(this);
    m_animationTimer->setInterval(33); // ~30 FPS, lighter on CPU
    connect(m_animationTimer, &QTimer::timeout, this, &LowerThirdManager::updateAnimation);
    
    m_displayTimer = new QTimer(this);
    m_displayTimer->setSingleShot(true);
    connect(m_displayTimer, &QTimer::timeout, this, &LowerThirdManager::onDisplayTimeout);
}

LowerThirdManager::~LowerThirdManager() {
}

void LowerThirdManager::showLowerThird(const LowerThirdItem* item) {
    if (!item) {
        return;
    }

    m_currentItem = item;
    m_active = true;
    m_animatingIn = true;
    m_animatingOut = false;
    m_animationStartTime = QDateTime::currentMSecsSinceEpoch();
    m_animationDuration = item->durationMs;
    m_displayDuration = item->showTimeSec * 1000;
    
    m_animationTimer->start();
    
    // Schedule hide after display duration
    m_displayTimer->start(m_displayDuration);
    
    emit stateChanged();
    
    qDebug() << "LowerThirdManager: Showing" << item->name 
             << "for" << m_displayDuration << "ms";
}

void LowerThirdManager::hideLowerThird() {
    if (!m_active) {
        return;
    }

    m_animatingIn = false;
    m_animatingOut = true;
    m_animationStartTime = QDateTime::currentMSecsSinceEpoch();
    
    qDebug() << "LowerThirdManager: Hiding lower third";
    
    emit stateChanged();
}

float LowerThirdManager::getAnimationProgress() const {
    if (!m_active) {
        return 0.0f;
    }

    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    qint64 elapsed = currentTime - m_animationStartTime;
    
    if (m_animatingIn) {
        float progress = static_cast<float>(elapsed) / m_animationDuration;
        return qMin(progress, 1.0f);
    } else if (m_animatingOut) {
        float progress = 1.0f - (static_cast<float>(elapsed) / m_animationDuration);
        return qMax(progress, 0.0f);
    }
    
    return 1.0f; // Fully visible
}

void LowerThirdManager::updateAnimation() {
    if (!m_active) {
        m_animationTimer->stop();
        return;
    }

    float progress = getAnimationProgress();
    
    if (m_animatingIn && progress >= 1.0f) {
        m_animatingIn = false;
        qDebug() << "LowerThirdManager: Animation in complete";
    } else if (m_animatingOut && progress <= 0.0f) {
        m_animatingOut = false;
        m_active = false;
        m_currentItem = nullptr;
        m_animationTimer->stop();
        qDebug() << "LowerThirdManager: Animation out complete";
        emit finished();
    }
    
    emit stateChanged();
}

void LowerThirdManager::onDisplayTimeout() {
    qDebug() << "LowerThirdManager: Display timeout, hiding lower third";
    hideLowerThird();
}

} // namespace UI
