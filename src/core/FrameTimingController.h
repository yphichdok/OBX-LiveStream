#pragma once

#include <QObject>
#include <QMutex>
#include <atomic>

namespace Core {

/**
 * @brief Step 8: Frame timing & synchronization system
 *
 * Ensures:
 * - No frame duplication
 * - No frame drops (when possible)
 * - No audio drift (audio is master)
 * - Stable output FPS
 *
 * OBS-style: output video frames only when due; timestamp to audio clock.
 */
class FrameTimingController : public QObject {
    Q_OBJECT

public:
    explicit FrameTimingController(QObject* parent = nullptr);

    /**
     * @brief Set target output FPS (e.g. 30 or 60)
     */
    void setTargetFps(int fps);

    /**
     * @brief Reset for new recording/stream (call when start)
     */
    void reset();

    /**
     * @brief Check if we should output this video frame
     * @param audioPtsMs Current audio master clock (ms since start)
     * @return true if frame should be output
     */
    bool shouldOutputVideoFrame(qint64 audioPtsMs);

    /**
     * @brief Get PTS to use for the frame being output
     */
    qint64 getOutputPtsMs() const;

    /**
     * @brief Call after outputting a frame (advances next output time)
     */
    void onVideoFrameOutput();

    /**
     * @brief Stats for monitoring
     */
    int framesOutput() const { return m_framesOutput.load(); }
    int framesSkipped() const { return m_framesSkipped.load(); }
    int framesDropped() const { return m_framesDropped.load(); }

private:
    int m_targetFps = 30;
    double m_frameIntervalMs = 33.333;
    qint64 m_nextOutputPtsMs = 0;
    qint64 m_lastAudioPtsMs = -1;

    std::atomic<int> m_framesOutput{0};
    std::atomic<int> m_framesSkipped{0};
    std::atomic<int> m_framesDropped{0};

    mutable QMutex m_mutex;
};

} // namespace Core
