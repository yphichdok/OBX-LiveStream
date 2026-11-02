#pragma once

#include <QMainWindow>
#include <QDockWidget>
#include <QThread>
#include <QPushButton>
#include <QLabel>
#include <QStatusBar>
#include <QTimer>
#include <QByteArray>
#include <memory>
#include <mutex>
#include "../core/Scene.h"
#include "../core/SceneCompositor.h"
#include "../core/Recorder.h"
#include "../core/RenderPipeline.h"
#include "../core/Streamer.h"
#include "../core/AutoSwitcher.h"
#include "../core/AudioCapture.h"
#include "../core/AudioFilters.h"
#include "../core/AudioMixer.h"
#include "../core/FrameTimingController.h"

namespace UI {

class PreviewWidget;
class StudioModeWidget;
class ScenePanel;
class SourcePanel;
class AudioMixerPanel;
class SettingsDialog;
class LowerThirdManager;

/**
 * @brief Main application window with dockable panels
 * 
 * Contains:
 * - Central preview widget
 * - Scene list dock
 * - Source list dock
 * - Settings dock
 * - Control toolbar (start/stop recording, etc.)
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow();

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onStartStopRecording();
    void onStartStopStreaming();
    void onSceneSelected(const QString& sceneId);
    void onSourceSelected(const QString& sourceId);
    void onShowSettings();
    void onResetDockView();
    void onAutoSwitcherToggled(bool enabled);
    void onTransitionRequested();
    void updateRecordingStatus();
    void updateDuration(qint64 durationMs);
    void updatePreviews();
    void onRecorderError(const QString& message);
    void onStreamerError(const QString& message);
    void onSourcePropertiesApplied(const QString& sourceId);

private:
    // Core components
    std::shared_ptr<Core::CaptureManager> m_captureManager;
    std::shared_ptr<Core::SceneCompositor> m_previewCompositor;
    std::shared_ptr<Core::SceneCompositor> m_programCompositor;
    std::shared_ptr<Core::RenderPipeline> m_renderPipeline;
    std::shared_ptr<Core::Recorder> m_recorder;
    std::shared_ptr<Core::Streamer> m_streamer;
    std::shared_ptr<Core::AutoSwitcher> m_autoSwitcher;
    std::shared_ptr<Core::AudioCapture> m_micCapture;
    std::shared_ptr<Core::AudioCapture> m_desktopCapture;
    std::shared_ptr<Core::AudioMixer> m_audioMixer;  // Step 5: audio master clock, resampling, mix
    std::shared_ptr<Core::FrameTimingController> m_frameTiming;  // Step 8: no dup, no drop, stable FPS
    QThread* m_audioCaptureThread = nullptr;
    std::shared_ptr<Core::DuckingFilter> m_duckingFilter;
    QList<std::shared_ptr<Core::Scene>> m_scenes;
    std::shared_ptr<Core::Scene> m_previewScene;
    std::shared_ptr<Core::Scene> m_programScene;
    
    // Lower third managers (separate for preview and program)
    LowerThirdManager* m_previewLowerThirdMgr = nullptr;
    LowerThirdManager* m_programLowerThirdMgr = nullptr;
    
    // UI components
    StudioModeWidget* m_studioModeWidget = nullptr;
    ScenePanel* m_scenePanel = nullptr;
    SourcePanel* m_sourcePanel = nullptr;
    AudioMixerPanel* m_audioMixerPanel = nullptr;
    class LowerThirdPanel* m_lowerThirdPanel = nullptr;
    SettingsDialog* m_settingsDialog = nullptr;
    
    // Docks
    QDockWidget* m_sceneDock = nullptr;
    QDockWidget* m_sourceDock = nullptr;
    QDockWidget* m_audioDock = nullptr;
    QDockWidget* m_lowerThirdDock = nullptr;
    
    // Controls
    QPushButton* m_recordButton = nullptr;
    QPushButton* m_streamButton = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_durationLabel = nullptr;
    QPushButton* m_autoSwitchButton = nullptr;
    
    // State
    bool m_isRecording = false;
    bool m_isStreaming = false;
    QString m_lastRecordingPath;  // for status when started() fires after startAsync

    // Transition animation (preview → program)
    static const int kTransitionDurationMs = 400;
    bool m_transitionInProgress = false;
    qint64 m_transitionStartTime = 0;

    // Preview throttle: cap at 30 FPS for smooth but light UI
    static const int kPreviewIntervalMs = 33;
    qint64 m_lastPreviewUpdateTime = 0;
    QByteArray m_defaultDockState;

    // Auto-save: persist scenes periodically (commercial-grade data safety)
    QTimer* m_autoSaveTimer = nullptr;
    static const int kAutoSaveIntervalMs = 120000; // 2 minutes

    void setupUI();
    void setupMenuBar();
    void setupToolBar();
    void setupDocks();
    void setupStatusBar();
    void createDefaultScenes();
    void loadScenesFromSettings();
    void saveScenesToSettings();
    void startDefaultCameras();
    void startCapturesForScenes();
    void applyOutputSizeFromSettings();
    void connectSignals();
    QImage blendTransitionFrame(const QImage& fromFrame, const QImage& toFrame, float progress, int transitionStyle) const;

    QString formatDuration(qint64 ms) const;
};

} // namespace UI
