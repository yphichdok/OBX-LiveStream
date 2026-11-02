#include "FrameTimingController.h"
#include <QElapsedTimer>
#include <QDebug>
#include <cmath>

namespace Core {

static QElapsedTimer s_fallbackClock;

FrameTimingController::FrameTimingController(QObject* parent)
    : QObject(parent)
{
}

void FrameTimingController::setTargetFps(int fps) {
    QMutexLocker lock(&m_mutex);
    m_targetFps = qBound(1, fps, 120);
    m_frameIntervalMs = 1000.0 / m_targetFps;
}

void FrameTimingController::reset() {
    QMutexLocker lock(&m_mutex);
    s_fallbackClock.start();
    m_nextOutputPtsMs = 0;
    m_lastAudioPtsMs = -1;
    m_framesOutput.store(0);
    m_framesSkipped.store(0);
    m_framesDropped.store(0);
}

bool FrameTimingController::shouldOutputVideoFrame(qint64 audioPtsMs) {
    QMutexLocker lock(&m_mutex);

    qint64 pts = audioPtsMs;
    // Use wall clock when: no audio, or audio clock stuck at 0 (no sources/muted)
    if (pts < 0 || (pts == 0 && m_framesOutput.load() > 0)) {
        pts = s_fallbackClock.elapsed();
    }
    m_lastAudioPtsMs = pts;

    const double interval = m_frameIntervalMs;
    const double tolerance = interval * 0.3;  // 30% tolerance

    // First frame: always output
    if (m_framesOutput.load() == 0) {
        return true;
    }

    // We're ahead: (pts < nextOutput - tolerance) -> skip this frame
    if (pts < m_nextOutputPtsMs - tolerance) {
        m_framesSkipped.fetch_add(1);
        return false;
    }

    // We're behind: catch up by advancing nextOutput (drop frames)
    while (m_nextOutputPtsMs + interval < pts - tolerance) {
        m_nextOutputPtsMs += static_cast<qint64>(interval);
        m_framesDropped.fetch_add(1);
    }

    return true;
}

qint64 FrameTimingController::getOutputPtsMs() const {
    QMutexLocker lock(&m_mutex);
    return m_nextOutputPtsMs;
}

void FrameTimingController::onVideoFrameOutput() {
    QMutexLocker lock(&m_mutex);
    m_nextOutputPtsMs += static_cast<qint64>(m_frameIntervalMs);
    m_framesOutput.fetch_add(1);
}

} // namespace Core
