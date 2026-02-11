#pragma once

#include "PreviewWidget.h"
#include "../core/Scene.h"
#include <QMouseEvent>
#include <QRect>
#include <memory>

namespace UI {

/**
 * @brief Interactive preview widget with drag, resize, and alignment guides
 * 
 * Allows users to:
 * - Click and drag sources to reposition
 * - Resize sources using corner/edge handles
 * - See red alignment guides when dragging
 * - Visual selection feedback
 */
class InteractivePreviewWidget : public PreviewWidget {
    Q_OBJECT

public:
    explicit InteractivePreviewWidget(QWidget* parent = nullptr);
    ~InteractivePreviewWidget();

    /**
     * @brief Set the scene to interact with
     */
    void setScene(std::shared_ptr<Core::Scene> scene);

    /**
     * @brief Set the selected source by ID (e.g. when selection comes from source list). Shows green selection in preview.
     */
    void setSelectedSourceId(const QString& sourceId);
    
    /**
     * @brief Enable/disable interaction
     */
    void setInteractive(bool interactive) { m_interactive = interactive; update(); }
    bool isInteractive() const { return m_interactive; }
    
    /**
     * @brief Set snap distance for alignment guides (pixels)
     */
    void setSnapDistance(int distance) { m_snapDistance = distance; }
    int snapDistance() const { return m_snapDistance; }

signals:
    void sourceBoundsChanged(const QString& sourceId, const QRect& bounds);
    void sourceSelected(const QString& sourceId);
    /** Emitted when source data (e.g. zoom, corner radius) changes so preview can refresh in real time */
    void previewRefreshRequested();

protected:
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    enum class HandleType {
        None,
        Move,
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight,
        Top,
        Bottom,
        Left,
        Right
    };
    
    struct AlignmentGuide {
        enum Type { Vertical, Horizontal };
        Type type;
        int position; // x for vertical, y for horizontal
        QString label;
    };
    
    std::shared_ptr<Core::Scene> m_scene;
    std::shared_ptr<Core::Source> m_selectedSource;
    
    bool m_interactive = true;
    bool m_isDragging = false;
    bool m_isResizing = false;
    bool m_isCropping = false;
    HandleType m_activeHandle = HandleType::None;
    
    QPoint m_dragStartPos;
    QRect m_dragStartBounds;
    QRect m_cropStartRect;
    
    int m_snapDistance = 10; // pixels
    QList<AlignmentGuide> m_activeGuides;
    
    // UI Constants
    static constexpr int HANDLE_SIZE = 8;
    static constexpr int SELECTION_BORDER = 2;
    
    // Coordinate conversion
    QRect sourceToWidget(const QRect& sourceBounds) const;
    QRect widgetToSource(const QRect& widgetBounds) const;
    QPoint widgetToSource(const QPoint& widgetPoint) const;
    
    // Hit testing
    std::shared_ptr<Core::Source> findSourceAt(const QPoint& pos);
    HandleType getHandleAt(const QPoint& pos) const;
    
    // Drawing
    void drawSelection();
    void drawResizeHandles();
    void drawAlignmentGuides();
    
    // Transformation
    void updateSourceBounds(const QPoint& newPos);
    void updateSourceCrop(const QPoint& newPos);
    void resizeSource(const QPoint& newPos);
    
    // Alignment
    void calculateAlignmentGuides(const QRect& bounds);
    QPoint applySnapping(const QPoint& pos, const QRect& bounds);
    
    // Utilities
    QRect getHandleRect(HandleType handle) const;
    Qt::CursorShape getCursorForHandle(HandleType handle) const;
};

} // namespace UI
