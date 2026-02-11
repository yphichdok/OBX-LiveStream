#include "InteractivePreviewWidget.h"
#include "AppStyle.h"
#include <QPainter>
#include <QDebug>
#include <QMenu>
#include <QActionGroup>
#include <QContextMenuEvent>
#include <QWidgetAction>
#include <QSlider>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QInputDialog>
#include <cmath>

namespace UI {

InteractivePreviewWidget::InteractivePreviewWidget(QWidget* parent)
    : PreviewWidget(parent)
{
    setMouseTracking(true); // Enable hover events
}

InteractivePreviewWidget::~InteractivePreviewWidget() {
}

void InteractivePreviewWidget::setScene(std::shared_ptr<Core::Scene> scene) {
    m_scene = scene;
    m_selectedSource = nullptr;
    update();
}

void InteractivePreviewWidget::setSelectedSourceId(const QString& sourceId) {
    if (!m_scene || sourceId.isEmpty()) {
        m_selectedSource = nullptr;
        update();
        return;
    }
    auto source = m_scene->getSource(sourceId);
    if (source != m_selectedSource) {
        m_selectedSource = source;
        update();
    }
}

void InteractivePreviewWidget::paintGL() {
    // Draw base preview
    PreviewWidget::paintGL();
    
    if (!m_interactive || !m_scene) {
        return;
    }
    
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    
    // Draw alignment guides (behind selection)
    drawAlignmentGuides();
    
    // Draw selection and handles
    if (m_selectedSource) {
        drawSelection();
        if (!m_selectedSource->isLocked()) {
            drawResizeHandles();
        }
    }
    
    painter.end();
}

void InteractivePreviewWidget::mousePressEvent(QMouseEvent* event) {
    if (!m_interactive || !m_scene || event->button() != Qt::LeftButton) {
        PreviewWidget::mousePressEvent(event);
        return;
    }
    
    QPoint pos = event->pos();
    
    // Check if clicking on a handle
    if (m_selectedSource && !m_selectedSource->isLocked()) {
        HandleType handle = getHandleAt(pos);
        if (handle != HandleType::None) {
            m_activeHandle = handle;
            m_isResizing = (handle != HandleType::Move);
            m_isDragging = (handle == HandleType::Move);
            m_dragStartPos = pos;
            m_dragStartBounds = m_selectedSource->bounds();
            setCursor(getCursorForHandle(handle));
            return;
        }
    }
    
    // Check if clicking on a source
    auto clickedSource = findSourceAt(pos);
    if (clickedSource) {
        if (clickedSource != m_selectedSource) {
            m_selectedSource = clickedSource;
            emit sourceSelected(m_selectedSource->id());
        }
        
        if (!m_selectedSource->isLocked()) {
            // Check if Control key is held for cropping
            bool controlHeld = (event->modifiers() & Qt::ControlModifier);
            
            if (controlHeld) {
                m_isCropping = true;
                m_dragStartPos = pos;
                m_dragStartBounds = m_selectedSource->bounds();
                // Get existing crop rect or default to full source bounds
                m_cropStartRect = m_selectedSource->data("cropRect").toRect();
                if (m_cropStartRect.isEmpty()) {
                    // Default: no crop (full image)
                    m_cropStartRect = QRect(0, 0, 0, 0);
                }
                setCursor(Qt::SizeAllCursor);
            } else {
                m_isDragging = true;
                m_activeHandle = HandleType::Move;
                m_dragStartPos = pos;
                m_dragStartBounds = m_selectedSource->bounds();
                setCursor(Qt::SizeAllCursor);
            }
        }
        
        update();
    } else {
        // Clicked on empty space - deselect
        m_selectedSource = nullptr;
        update();
    }
}

void InteractivePreviewWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!m_interactive || !m_scene) {
        PreviewWidget::mouseMoveEvent(event);
        return;
    }
    
    QPoint pos = event->pos();
    
    if (m_isCropping) {
        updateSourceCrop(pos);
        update();
    } else if (m_isDragging || m_isResizing) {
        if (m_isResizing) {
            resizeSource(pos);
        } else {
            updateSourceBounds(pos);
        }
        update();
    } else {
        // Update cursor based on hover
        if (m_selectedSource && !m_selectedSource->isLocked()) {
            HandleType handle = getHandleAt(pos);
            if (handle != HandleType::None) {
                setCursor(getCursorForHandle(handle));
            } else {
                setCursor(Qt::ArrowCursor);
            }
        } else {
            setCursor(Qt::ArrowCursor);
        }
    }
}

void InteractivePreviewWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        if ((m_isDragging || m_isResizing || m_isCropping) && m_selectedSource) {
            emit sourceBoundsChanged(m_selectedSource->id(), m_selectedSource->bounds());
        }
        
        m_isDragging = false;
        m_isResizing = false;
        m_isCropping = false;
        m_activeHandle = HandleType::None;
        m_activeGuides.clear();
        setCursor(Qt::ArrowCursor);
        update();
    }
    
    PreviewWidget::mouseReleaseEvent(event);
}

void InteractivePreviewWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (!m_interactive || !m_scene || event->button() != Qt::LeftButton) {
        PreviewWidget::mouseDoubleClickEvent(event);
        return;
    }
    auto source = findSourceAt(event->pos());
    if (source && source->type() == Core::SourceType::Text) {
        QString current = source->data("text").toString();
        bool ok = false;
        QString newText = QInputDialog::getMultiLineText(this, "Edit Text", "Text:", current, &ok);
        if (ok && newText != current) {
            source->setData("text", newText);
            update();
        }
        return;
    }
    PreviewWidget::mouseDoubleClickEvent(event);
}

void InteractivePreviewWidget::contextMenuEvent(QContextMenuEvent* event) {
    if (!m_interactive || !m_scene) {
        PreviewWidget::contextMenuEvent(event);
        return;
    }
    
    QPoint pos = event->pos();
    auto source = findSourceAt(pos);
    if (!source) {
        PreviewWidget::contextMenuEvent(event);
        return;
    }
    
    // Select this source when opening context menu
    if (source != m_selectedSource) {
        m_selectedSource = source;
        emit sourceSelected(m_selectedSource->id());
    }
    
    QString currentShape = source->data("frameShape").toString();
    if (currentShape.isEmpty()) currentShape = "rectangle";
    int currentRadius = source->data("frameCornerRadius").toInt();
    float currentZoom = source->data("zoom").toFloat();
    if (currentZoom < 0.01f) currentZoom = 1.0f;
    int zoomPercent = qRound(currentZoom * 100.0f);
    zoomPercent = qBound(50, zoomPercent, 200);
    
    QMenu menu(this);
    menu.setTitle("Frame");
    
    QActionGroup* shapeGroup = new QActionGroup(&menu);
    shapeGroup->setExclusive(true);
    
    QAction* actRect = menu.addAction("▢ Rectangle (square)");
    actRect->setCheckable(true);
    actRect->setChecked(currentShape == "rectangle");
    shapeGroup->addAction(actRect);
    
    QAction* actRounded = menu.addAction("▢ Rounded rectangle");
    actRounded->setCheckable(true);
    actRounded->setChecked(currentShape == "rounded");
    shapeGroup->addAction(actRounded);

    QAction* actEllipse = menu.addAction("⬭ Ellipse");
    actEllipse->setCheckable(true);
    actEllipse->setChecked(currentShape == "ellipse");
    shapeGroup->addAction(actEllipse);

    QAction* actCircle = menu.addAction("● Circle");
    actCircle->setCheckable(true);
    actCircle->setChecked(currentShape == "circle");
    shapeGroup->addAction(actCircle);

    menu.addSeparator();
    
    // Corner radius slider in the menu (for rounded shape)
    QFrame* radiusPanel = new QFrame(&menu);
    QVBoxLayout* radiusLayout = new QVBoxLayout(radiusPanel);
    radiusLayout->setContentsMargins(8, 8, 8, 8);
    QLabel* radiusLabel = new QLabel(QString("Corner radius: %1 px").arg(currentRadius));
    radiusLabel->setStyleSheet("color: #ccc;");
    QSlider* radiusSlider = new QSlider(Qt::Horizontal);
    int maxRadius = qMin(source->bounds().width(), source->bounds().height()) / 2;
    radiusSlider->setRange(0, qMax(100, maxRadius));
    radiusSlider->setValue(qMin(currentRadius, radiusSlider->maximum()));
    radiusSlider->setMinimumWidth(180);
    connect(radiusSlider, &QSlider::valueChanged, radiusLabel, [radiusLabel](int v) {
        radiusLabel->setText(QString("Corner radius: %1 px").arg(v));
    });
    connect(radiusSlider, &QSlider::valueChanged, this, [this, source](int v) {
        source->setData("frameCornerRadius", v);
        emit previewRefreshRequested();
    });
    radiusLayout->addWidget(radiusLabel);
    radiusLayout->addWidget(radiusSlider);
    
    // Zoom in/out slider below corner radius
    QLabel* zoomLabel = new QLabel(QString("Zoom: %1%").arg(zoomPercent));
    zoomLabel->setStyleSheet("color: #ccc;");
    QSlider* zoomSlider = new QSlider(Qt::Horizontal);
    zoomSlider->setRange(50, 200);
    zoomSlider->setValue(zoomPercent);
    zoomSlider->setMinimumWidth(180);
    connect(zoomSlider, &QSlider::valueChanged, zoomLabel, [zoomLabel](int v) {
        zoomLabel->setText(QString("Zoom: %1%").arg(v));
    });
    connect(zoomSlider, &QSlider::valueChanged, this, [this, source](int v) {
        source->setData("zoom", v / 100.0f);
        emit previewRefreshRequested();
    });
    radiusLayout->addWidget(zoomLabel);
    radiusLayout->addWidget(zoomSlider);
    
    QWidgetAction* radiusAction = new QWidgetAction(&menu);
    radiusAction->setDefaultWidget(radiusPanel);
    menu.addAction(radiusAction);
    
    menu.exec(event->globalPos());
    
    // Apply shape from whichever option is now checked
    if (actRect->isChecked()) {
        source->setData("frameShape", "rectangle");
        source->setData("frameCornerRadius", 0);
    } else if (actRounded->isChecked()) {
        source->setData("frameShape", "rounded");
        source->setData("frameCornerRadius", radiusSlider->value());
    } else if (actEllipse->isChecked()) {
        source->setData("frameShape", "ellipse");
        source->setData("frameCornerRadius", 0);
    } else if (actCircle->isChecked()) {
        source->setData("frameShape", "circle");
        source->setData("frameCornerRadius", 0);
        // Keep circle square: set bounds to a square (min dimension) centered in current bounds
        QRect b = source->bounds();
        int side = qMin(b.width(), b.height());
        if (side < 50) side = 50;
        int cx = b.center().x(), cy = b.center().y();
        source->setBounds(QRect(cx - side / 2, cy - side / 2, side, side));
    }

    if (source->data("frameShape").toString() == "rounded") {
        source->setData("frameCornerRadius", radiusSlider->value());
    }
    source->setData("zoom", zoomSlider->value() / 100.0f);
    
    update();
    PreviewWidget::contextMenuEvent(event);
}

QRect InteractivePreviewWidget::sourceToWidget(const QRect& sourceBounds) const {
    QRect drawRect = calculateDrawRect();
    if (drawRect.isEmpty() || m_currentFrame.isNull()) {
        return QRect();
    }
    
    QSize frameSize = m_currentFrame.size();
    
    float scaleX = static_cast<float>(drawRect.width()) / frameSize.width();
    float scaleY = static_cast<float>(drawRect.height()) / frameSize.height();
    
    return QRect(
        drawRect.x() + static_cast<int>(sourceBounds.x() * scaleX),
        drawRect.y() + static_cast<int>(sourceBounds.y() * scaleY),
        static_cast<int>(sourceBounds.width() * scaleX),
        static_cast<int>(sourceBounds.height() * scaleY)
    );
}

QRect InteractivePreviewWidget::widgetToSource(const QRect& widgetBounds) const {
    QRect drawRect = calculateDrawRect();
    if (drawRect.isEmpty() || m_currentFrame.isNull()) {
        return QRect();
    }
    
    QSize frameSize = m_currentFrame.size();
    
    float scaleX = static_cast<float>(frameSize.width()) / drawRect.width();
    float scaleY = static_cast<float>(frameSize.height()) / drawRect.height();
    
    return QRect(
        static_cast<int>((widgetBounds.x() - drawRect.x()) * scaleX),
        static_cast<int>((widgetBounds.y() - drawRect.y()) * scaleY),
        static_cast<int>(widgetBounds.width() * scaleX),
        static_cast<int>(widgetBounds.height() * scaleY)
    );
}

QPoint InteractivePreviewWidget::widgetToSource(const QPoint& widgetPoint) const {
    QRect drawRect = calculateDrawRect();
    if (drawRect.isEmpty() || m_currentFrame.isNull()) {
        return QPoint();
    }
    
    QSize frameSize = m_currentFrame.size();
    
    float scaleX = static_cast<float>(frameSize.width()) / drawRect.width();
    float scaleY = static_cast<float>(frameSize.height()) / drawRect.height();
    
    return QPoint(
        static_cast<int>((widgetPoint.x() - drawRect.x()) * scaleX),
        static_cast<int>((widgetPoint.y() - drawRect.y()) * scaleY)
    );
}

std::shared_ptr<Core::Source> InteractivePreviewWidget::findSourceAt(const QPoint& pos) {
    if (!m_scene) {
        return nullptr;
    }
    
    // Check sources in reverse order (top to bottom)
    const auto sources = m_scene->sources();
    for (int i = sources.size() - 1; i >= 0; --i) {
        const auto& source = sources[i];
        if (!source->isVisible()) {
            continue;
        }
        
        QRect widgetBounds = sourceToWidget(source->bounds());
        if (widgetBounds.contains(pos)) {
            return source;
        }
    }
    
    return nullptr;
}

InteractivePreviewWidget::HandleType InteractivePreviewWidget::getHandleAt(const QPoint& pos) const {
    if (!m_selectedSource) {
        return HandleType::None;
    }
    
    QRect bounds = sourceToWidget(m_selectedSource->bounds());
    
    // Check corner handles first
    if (QRect(bounds.topLeft() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::TopLeft;
    }
    if (QRect(bounds.topRight() - QPoint(HANDLE_SIZE/2, -HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::TopRight;
    }
    if (QRect(bounds.bottomLeft() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::BottomLeft;
    }
    if (QRect(bounds.bottomRight() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::BottomRight;
    }
    
    // Check edge handles
    QPoint center = bounds.center();
    if (QRect(QPoint(center.x() - HANDLE_SIZE/2, bounds.top() - HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::Top;
    }
    if (QRect(QPoint(center.x() - HANDLE_SIZE/2, bounds.bottom() - HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::Bottom;
    }
    if (QRect(QPoint(bounds.left() - HANDLE_SIZE/2, center.y() - HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::Left;
    }
    if (QRect(QPoint(bounds.right() - HANDLE_SIZE/2, center.y() - HANDLE_SIZE/2), 
              QSize(HANDLE_SIZE, HANDLE_SIZE)).contains(pos)) {
        return HandleType::Right;
    }
    
    // Check if inside bounds (for moving)
    if (bounds.contains(pos)) {
        return HandleType::Move;
    }
    
    return HandleType::None;
}

void InteractivePreviewWidget::drawSelection() {
    if (!m_selectedSource) {
        return;
    }
    
    QPainter painter(this);
    QRect bounds = sourceToWidget(m_selectedSource->bounds());
    
    // Draw selection border
    UI::ThemeColors colors = UI::StyleManager::currentColors();
    painter.setPen(QPen(QColor(colors.accent), SELECTION_BORDER, Qt::SolidLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(bounds);
    
    // Draw label
    QString label = m_selectedSource->name();
    if (m_selectedSource->isLocked()) {
        label += " [L]";
    }
    
    QFont font = painter.font();
    font.setPixelSize(12);
    painter.setFont(font);
    
    QRect textRect = painter.fontMetrics().boundingRect(label);
    textRect.moveTopLeft(bounds.topLeft() - QPoint(0, textRect.height() + 4));
    textRect.adjust(-4, -2, 4, 2);
    
    painter.fillRect(textRect, QColor(colors.accent)); // Solid accent color
    painter.setPen(QColor(colors.bg)); // Contrast color (usually dark if accent is light)
    painter.drawText(textRect, Qt::AlignCenter, label);
}

void InteractivePreviewWidget::drawResizeHandles() {
    if (!m_selectedSource || m_selectedSource->isLocked()) {
        return;
    }
    
    QPainter painter(this);
    QRect bounds = sourceToWidget(m_selectedSource->bounds());
    
    UI::ThemeColors colors = UI::StyleManager::currentColors();
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(colors.accent));
    
    // Corner handles
    painter.drawRect(getHandleRect(HandleType::TopLeft));
    painter.drawRect(getHandleRect(HandleType::TopRight));
    painter.drawRect(getHandleRect(HandleType::BottomLeft));
    painter.drawRect(getHandleRect(HandleType::BottomRight));
    
    // Edge handles
    painter.drawRect(getHandleRect(HandleType::Top));
    painter.drawRect(getHandleRect(HandleType::Bottom));
    painter.drawRect(getHandleRect(HandleType::Left));
    painter.drawRect(getHandleRect(HandleType::Right));
}

void InteractivePreviewWidget::drawAlignmentGuides() {
    if (m_activeGuides.isEmpty()) {
        return;
    }
    
    QPainter painter(this);
    painter.setPen(QPen(QColor(255, 0, 0), 1, Qt::DashLine));
    
    QRect drawRect = calculateDrawRect();
    
    for (const auto& guide : m_activeGuides) {
        if (guide.type == AlignmentGuide::Vertical) {
            int x = guide.position;
            painter.drawLine(x, drawRect.top(), x, drawRect.bottom());
        } else {
            int y = guide.position;
            painter.drawLine(drawRect.left(), y, drawRect.right(), y);
        }
    }
}

void InteractivePreviewWidget::updateSourceBounds(const QPoint& newPos) {
    if (!m_selectedSource || m_selectedSource->isLocked()) {
        return;
    }
    
    // Calculate widget-space delta
    QPoint widgetDelta = newPos - m_dragStartPos;
    
    // Get scale factors to convert widget delta to source delta
    QRect drawRect = calculateDrawRect();
    if (drawRect.isEmpty() || m_currentFrame.isNull()) {
        return;
    }
    
    QSize frameSize = m_currentFrame.size();
    float scaleX = static_cast<float>(frameSize.width()) / drawRect.width();
    float scaleY = static_cast<float>(frameSize.height()) / drawRect.height();
    
    // Apply scaled delta to original bounds
    QRect newBounds = m_dragStartBounds.translated(
        static_cast<int>(widgetDelta.x() * scaleX),
        static_cast<int>(widgetDelta.y() * scaleY)
    );
    
    // Calculate alignment guides and apply snapping
    calculateAlignmentGuides(newBounds);
    
    // Apply snapping
    QPoint snappedTopLeft = applySnapping(QPoint(newBounds.x(), newBounds.y()), newBounds);
    newBounds.moveTo(snappedTopLeft);
    
    m_selectedSource->setBounds(newBounds);
}

void InteractivePreviewWidget::updateSourceCrop(const QPoint& newPos) {
    if (!m_selectedSource || m_selectedSource->isLocked()) {
        return;
    }
    
    // Calculate widget-space delta
    QPoint widgetDelta = newPos - m_dragStartPos;
    
    // Get scale factors to convert widget delta to source delta
    QRect drawRect = calculateDrawRect();
    if (drawRect.isEmpty() || m_currentFrame.isNull()) {
        return;
    }
    
    QSize frameSize = m_currentFrame.size();
    float scaleX = static_cast<float>(frameSize.width()) / drawRect.width();
    float scaleY = static_cast<float>(frameSize.height()) / drawRect.height();
    
    // Calculate delta in source space (inverted for panning effect)
    int deltaX = -static_cast<int>(widgetDelta.x() * scaleX);
    int deltaY = -static_cast<int>(widgetDelta.y() * scaleY);
    
    // Apply delta to crop rect
    QRect newCropRect = m_cropStartRect.translated(deltaX, deltaY);
    
    // Store crop rect in source data
    m_selectedSource->setData("cropRect", newCropRect);
}


void InteractivePreviewWidget::resizeSource(const QPoint& newPos) {
    if (!m_selectedSource || m_selectedSource->isLocked()) {
        return;
    }

    // Text sources: resize changes font size, not the frame bounds
    if (m_selectedSource->type() == Core::SourceType::Text) {
        QPoint delta = widgetToSource(newPos - m_dragStartPos);
        int sizeDelta = (delta.x() + delta.y()) / 2;
        int currentSize = m_selectedSource->data("fontSize").toInt();
        if (currentSize <= 0) currentSize = 24;
        int newSize = qBound(8, currentSize + sizeDelta, 500);
        m_selectedSource->setData("fontSize", newSize);
        update();
        return;
    }

    QPoint delta = widgetToSource(newPos - m_dragStartPos);
    QRect newBounds = m_dragStartBounds;

    switch (m_activeHandle) {
        case HandleType::TopLeft:
            newBounds.setTopLeft(m_dragStartBounds.topLeft() + delta);
            break;
        case HandleType::TopRight:
            newBounds.setTopRight(m_dragStartBounds.topRight() + QPoint(delta.x(), delta.y()));
            break;
        case HandleType::BottomLeft:
            newBounds.setBottomLeft(m_dragStartBounds.bottomLeft() + QPoint(delta.x(), delta.y()));
            break;
        case HandleType::BottomRight:
            newBounds.setBottomRight(m_dragStartBounds.bottomRight() + delta);
            break;
        case HandleType::Top:
            newBounds.setTop(m_dragStartBounds.top() + delta.y());
            break;
        case HandleType::Bottom:
            newBounds.setBottom(m_dragStartBounds.bottom() + delta.y());
            break;
        case HandleType::Left:
            newBounds.setLeft(m_dragStartBounds.left() + delta.x());
            break;
        case HandleType::Right:
            newBounds.setRight(m_dragStartBounds.right() + delta.x());
            break;
        default:
            break;
    }

    // Ensure minimum size
    if (newBounds.width() < 50) newBounds.setWidth(50);
    if (newBounds.height() < 50) newBounds.setHeight(50);

    // Circle: keep bounds square (equal width and height) so the frame stays a circle
    if (m_selectedSource->data("frameShape").toString() == "circle") {
        int side = qMax(50, qMin(newBounds.width(), newBounds.height()));
        QPoint center = newBounds.center();
        newBounds = QRect(center.x() - side / 2, center.y() - side / 2, side, side);
    }

    m_selectedSource->setBounds(newBounds);
}

void InteractivePreviewWidget::calculateAlignmentGuides(const QRect& bounds) {
    m_activeGuides.clear();
    
    if (!m_scene || m_currentFrame.isNull()) {
        return;
    }
    
    QSize frameSize = m_currentFrame.size();
    int frameCenterX = frameSize.width() / 2;
    int frameCenterY = frameSize.height() / 2;
    
    int boundsLeft = bounds.left();
    int boundsRight = bounds.right();
    int boundsTop = bounds.top();
    int boundsBottom = bounds.bottom();
    int boundsCenterX = bounds.center().x();
    int boundsCenterY = bounds.center().y();
    
    // Check alignment with frame center
    if (std::abs(boundsCenterX - frameCenterX) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Vertical, 
                              drawRect.center().x(), 
                              "Center"});
    }
    if (std::abs(boundsCenterY - frameCenterY) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Horizontal, 
                              drawRect.center().y(), 
                              "Center"});
    }
    
    // Check alignment with frame edges
    if (std::abs(boundsLeft) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Vertical, 
                              drawRect.left(), 
                              "Left"});
    }
    if (std::abs(boundsRight - frameSize.width()) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Vertical, 
                              drawRect.right(), 
                              "Right"});
    }
    if (std::abs(boundsTop) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Horizontal, 
                              drawRect.top(), 
                              "Top"});
    }
    if (std::abs(boundsBottom - frameSize.height()) < m_snapDistance) {
        QRect drawRect = calculateDrawRect();
        m_activeGuides.append({AlignmentGuide::Horizontal, 
                              drawRect.bottom(), 
                              "Bottom"});
    }
}

QPoint InteractivePreviewWidget::applySnapping(const QPoint& pos, const QRect& bounds) {
    QPoint snappedPos = pos;
    
    if (m_currentFrame.isNull()) {
        return snappedPos;
    }
    
    QSize frameSize = m_currentFrame.size();
    int frameCenterX = frameSize.width() / 2;
    int frameCenterY = frameSize.height() / 2;
    
    int boundsCenterX = bounds.center().x();
    int boundsCenterY = bounds.center().y();
    
    // Snap to center
    if (std::abs(boundsCenterX - frameCenterX) < m_snapDistance) {
        snappedPos.setX(frameCenterX - bounds.width() / 2);
    }
    if (std::abs(boundsCenterY - frameCenterY) < m_snapDistance) {
        snappedPos.setY(frameCenterY - bounds.height() / 2);
    }
    
    // Snap to edges
    if (std::abs(bounds.left()) < m_snapDistance) {
        snappedPos.setX(0);
    }
    if (std::abs(bounds.right() - frameSize.width()) < m_snapDistance) {
        snappedPos.setX(frameSize.width() - bounds.width());
    }
    if (std::abs(bounds.top()) < m_snapDistance) {
        snappedPos.setY(0);
    }
    if (std::abs(bounds.bottom() - frameSize.height()) < m_snapDistance) {
        snappedPos.setY(frameSize.height() - bounds.height());
    }
    
    return snappedPos;
}

QRect InteractivePreviewWidget::getHandleRect(HandleType handle) const {
    if (!m_selectedSource) {
        return QRect();
    }
    
    QRect bounds = sourceToWidget(m_selectedSource->bounds());
    QPoint center = bounds.center();
    
    switch (handle) {
        case HandleType::TopLeft:
            return QRect(bounds.topLeft() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::TopRight:
            return QRect(bounds.topRight() - QPoint(HANDLE_SIZE/2, -HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::BottomLeft:
            return QRect(bounds.bottomLeft() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::BottomRight:
            return QRect(bounds.bottomRight() - QPoint(HANDLE_SIZE/2, HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::Top:
            return QRect(QPoint(center.x() - HANDLE_SIZE/2, bounds.top() - HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::Bottom:
            return QRect(QPoint(center.x() - HANDLE_SIZE/2, bounds.bottom() - HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::Left:
            return QRect(QPoint(bounds.left() - HANDLE_SIZE/2, center.y() - HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        case HandleType::Right:
            return QRect(QPoint(bounds.right() - HANDLE_SIZE/2, center.y() - HANDLE_SIZE/2), 
                        QSize(HANDLE_SIZE, HANDLE_SIZE));
        default:
            return QRect();
    }
}

Qt::CursorShape InteractivePreviewWidget::getCursorForHandle(HandleType handle) const {
    switch (handle) {
        case HandleType::TopLeft:
        case HandleType::BottomRight:
            return Qt::SizeFDiagCursor;
        case HandleType::TopRight:
        case HandleType::BottomLeft:
            return Qt::SizeBDiagCursor;
        case HandleType::Top:
        case HandleType::Bottom:
            return Qt::SizeVerCursor;
        case HandleType::Left:
        case HandleType::Right:
            return Qt::SizeHorCursor;
        case HandleType::Move:
            return Qt::SizeAllCursor;
        default:
            return Qt::ArrowCursor;
    }
}

} // namespace UI
