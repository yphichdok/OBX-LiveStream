#pragma once

#include <QObject>
#include <QThread>
#include <QImage>
#include <QSize>
#include <memory>
#include <mutex>
#include <atomic>

namespace Core {

class CaptureManager;
class SceneCompositor;
class Scene;

/**
 * @brief Dedicated render thread for real-time compositing
 *
 * Step 1 of advanced media pipeline: isolates Render stage from main thread.
 * Runs Capture → Process → Mix → Render independently; Encode/Output receive
 * frames directly from this thread (thread-safe).
 *
 * Benefits:
 * - Main thread stays responsive (no compositing blocks)
 * - Predictable frame rate for recording/streaming
 * - Isolated, thread-safe render stage
 */
class RenderPipeline : public QObject {
    Q_OBJECT

public:
    explicit RenderPipeline(QObject* parent = nullptr);
    ~RenderPipeline();

    /**
     * @brief Set capture manager (must outlive pipeline)
     */
    void setCaptureManager(CaptureManager* mgr);

    /**
     * @brief Set output resolution
     */
    void setOutputSize(const QSize& size);

    /**
     * @brief Set preview scene
     */
    void setPreviewScene(std::shared_ptr<Scene> scene);

    /**
     * @brief Set program scene
     */
    void setProgramScene(std::shared_ptr<Scene> scene);

    /**
     * @brief Set transition state (called when user presses T)
     */
    void setTransitionInProgress(bool inProgress);
    void setTransitionStartTime(qint64 msec);

    /**
     * @brief Transition style (0=cut, 1=dissolve, etc.)
     */
    void setTransitionStyle(int style);

    /**
     * @brief Start the render thread
     */
    void start();

    /**
     * @brief Stop the render thread
     */
    void stop();

    /**
     * @brief Check if pipeline is running
     */
    bool isRunning() const { return m_running.load(); }

signals:
    /// Preview frame ready for UI (called from render thread, queued to main)
    void previewFrameReady(const QImage& frame);
    /// Program frame ready for UI (called from render thread, queued to main)
    void programFrameReady(const QImage& frame);
    /// Program scene changed during transition (progress reached 1.0)
    void programSceneChanged(std::shared_ptr<Scene> scene);
    /// Render loop finished (thread about to quit)
    void finished();

private:
    void runRenderLoop();

    CaptureManager* m_captureManager = nullptr;

    mutable std::mutex m_stateMutex;
    QSize m_outputSize{1920, 1080};
    std::shared_ptr<Scene> m_previewScene;
    std::shared_ptr<Scene> m_programScene;
    bool m_transitionInProgress = false;
    qint64 m_transitionStartTime = 0;
    int m_transitionStyle = 1;
    static constexpr int kTransitionDurationMs = 400;

    std::atomic<bool> m_running{false};
    std::atomic<bool> m_stopRequested{false};

    QThread* m_renderThread = nullptr;
    static constexpr int kRenderIntervalMs = 16;  // ~60 FPS for smooth compositing
};

} // namespace Core
