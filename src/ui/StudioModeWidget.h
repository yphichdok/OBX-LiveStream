#pragma once

#include <QWidget>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMenu>
#include <memory>
#include "../core/Scene.h"

namespace UI {

/** Scene transition animation style (preview → program). */
enum class TransitionStyle {
    Cut,         // Instant switch
    Fade,        // Crossfade
    WipeLeft,    // Wipe from right to left
    WipeRight,   // Wipe from left to right
    SlideLeft,   // Slide preview from right
    SlideRight,  // Slide preview from left
};

class PreviewWidget;
class InteractivePreviewWidget;

/**
 * @brief Studio mode widget with preview and program monitors
 * 
 * Displays two side-by-side preview widgets:
 * - Left: Preview (next scene to transition to)
 * - Right: Program (current live/recording output)
 * - Center: Transition controls
 */
class StudioModeWidget : public QWidget {
    Q_OBJECT

public:
    explicit StudioModeWidget(QWidget* parent = nullptr);
    ~StudioModeWidget();

    /**
     * @brief Set the preview scene (left monitor)
     */
    void setPreviewScene(std::shared_ptr<Core::Scene> scene);

    /**
     * @brief Set the program scene (right monitor - live output)
     */
    void setProgramScene(std::shared_ptr<Core::Scene> scene);

    /**
     * @brief Get current preview scene
     */
    std::shared_ptr<Core::Scene> previewScene() const { return m_previewScene; }

    /**
     * @brief Get current program scene
     */
    std::shared_ptr<Core::Scene> programScene() const { return m_programScene; }

    /**
     * @brief Get selected transition style
     */
    TransitionStyle transitionStyle() const { return m_transitionStyle; }

    /**
     * @brief Set transition style (e.g. from 3-dots menu)
     */
    void setTransitionStyle(TransitionStyle style);

    /**
     * @brief Update preview frame
     */
    void updatePreviewFrame(const QImage& frame);

    /**
     * @brief Update program frame
     */
    void updateProgramFrame(const QImage& frame);

    /**
     * @brief Set the selected source in the preview by ID (sync selection from source list).
     */
    void setPreviewSelectedSourceId(const QString& sourceId);

    /**
     * @brief Show/hide FPS counter on both monitors
     */
    void setShowFPS(bool show);

signals:
    /**
     * @brief Emitted when user clicks transition button
     */
    void transitionRequested();

    /**
     * @brief Emitted when transition style changes
     */
    void transitionStyleChanged(TransitionStyle style);

    /**
     * @brief Emitted when preview scene is changed
     */
    void previewSceneChanged(std::shared_ptr<Core::Scene> scene);
    
    /**
     * @brief Emitted when a source is selected in preview
     */
    void sourceSelected(const QString& sourceId);
    
    /**
     * @brief Emitted when source bounds change in preview
     */
    void sourceBoundsChanged(const QString& sourceId, const QRect& bounds);

    /**
     * @brief Emitted when source visual data (zoom, corner radius) changes for real-time preview refresh
     */
    void previewRefreshRequested();

private:
    InteractivePreviewWidget* m_previewMonitor = nullptr;
    PreviewWidget* m_programMonitor = nullptr;
    QPushButton* m_transitionButton = nullptr;
    QPushButton* m_transitionMenuButton = nullptr;
    QMenu* m_transitionMenu = nullptr;
    QLabel* m_previewLabel = nullptr;
    QLabel* m_programLabel = nullptr;

    TransitionStyle m_transitionStyle = TransitionStyle::Cut;

    std::shared_ptr<Core::Scene> m_previewScene;
    std::shared_ptr<Core::Scene> m_programScene;

    void setupUI();
    void buildTransitionMenu();
    void onTransitionStyleTriggered(QAction* action);
};

} // namespace UI
