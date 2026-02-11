#include "RenderPipeline.h"
#include "CaptureManager.h"
#include "SceneCompositor.h"
#include "Scene.h"
#include <QApplication>
#include <QPainter>
#include <QDateTime>
#include <QDebug>
#include <chrono>
#include <thread>

namespace Core {

static QImage blendTransition(const QImage& fromFrame, const QImage& toFrame, float progress, int style) {
    if (fromFrame.isNull() || toFrame.isNull()) return fromFrame.isNull() ? toFrame : fromFrame;
    QSize size = fromFrame.size();
    if (size.isEmpty()) return fromFrame;
    QImage to = toFrame;
    if (to.size() != size) to = to.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    QImage result(size, QImage::Format_ARGB32);
    QPainter p(&result);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    int w = size.width();
    int h = size.height();

    switch (style) {
    case 0: // Cut
        p.drawImage(0, 0, progress >= 0.5f ? to : fromFrame);
        break;
    case 1: { // Fade
        p.drawImage(0, 0, fromFrame);
        p.setOpacity(progress);
        p.drawImage(0, 0, to);
        break;
    }
    case 2: { // WipeLeft
        p.drawImage(0, 0, fromFrame);
        int revealW = static_cast<int>(progress * w);
        if (revealW > 0) {
            p.setClipRect(0, 0, revealW, h);
            p.drawImage(0, 0, to);
        }
        break;
    }
    case 3: { // WipeRight
        p.drawImage(0, 0, fromFrame);
        int revealW = static_cast<int>(progress * w);
        if (revealW > 0) {
            p.setClipRect(w - revealW, 0, revealW, h);
            p.drawImage(0, 0, to);
        }
        break;
    }
    case 4: { // SlideLeft
        p.drawImage(0, 0, fromFrame);
        int slideW = static_cast<int>(progress * w);
        if (slideW > 0) {
            p.setClipRect(0, 0, slideW, h);
            p.drawImage(slideW - w, 0, to);
        }
        break;
    }
    case 5: { // SlideRight
        p.drawImage(0, 0, fromFrame);
        int slideW = static_cast<int>(progress * w);
        if (slideW > 0) {
            int tw = to.width();
            p.drawImage(QRect(w - slideW, 0, slideW, h), to, QRect(tw - slideW, 0, slideW, to.height()));
        }
        break;
    }
    default:
        p.drawImage(0, 0, progress >= 0.5f ? to : fromFrame);
        break;
    }
    p.end();
    return result;
}

RenderPipeline::RenderPipeline(QObject* parent) : QObject(parent) {}

RenderPipeline::~RenderPipeline() {
    stop();
}

void RenderPipeline::setCaptureManager(CaptureManager* mgr) {
    m_captureManager = mgr;
}

void RenderPipeline::setOutputSize(const QSize& size) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_outputSize = size;
}

void RenderPipeline::setPreviewScene(std::shared_ptr<Scene> scene) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_previewScene = scene;
}

void RenderPipeline::setProgramScene(std::shared_ptr<Scene> scene) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_programScene = scene;
}

void RenderPipeline::setTransitionInProgress(bool inProgress) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_transitionInProgress = inProgress;
}

void RenderPipeline::setTransitionStartTime(qint64 msec) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_transitionStartTime = msec;
}

void RenderPipeline::setTransitionStyle(int style) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_transitionStyle = style;
}

void RenderPipeline::start() {
    if (m_running.load()) return;

    m_renderThread = new QThread(this);
    moveToThread(m_renderThread);

    connect(m_renderThread, &QThread::started, this, [this]() {
        runRenderLoop();
    });

    m_stopRequested.store(false);
    m_running.store(true);
    m_renderThread->start();

    qDebug() << "RenderPipeline: Dedicated render thread started";
}

void RenderPipeline::stop() {
    if (!m_running.load()) return;

    m_stopRequested.store(true);
    if (m_renderThread && m_renderThread->isRunning()) {
        m_renderThread->quit();
        m_renderThread->wait(2000);
    }
    m_running.store(false);
    moveToThread(qApp->thread());  // Move back to main for cleanup

    qDebug() << "RenderPipeline: Render thread stopped";
}

void RenderPipeline::runRenderLoop() {
    QSize outputSize;
    std::shared_ptr<Scene> previewScene;
    std::shared_ptr<Scene> programScene;
    bool transitionInProgress = false;
    qint64 transitionStartTime = 0;
    int transitionStyle = 1;
    qint64 transitionCompleteTime = 0;

    SceneCompositor* previewCompositor = nullptr;
    SceneCompositor* programCompositor = nullptr;

    auto updateState = [this, &outputSize, &previewScene, &programScene,
                       &transitionInProgress, &transitionStartTime, &transitionStyle,
                       &transitionCompleteTime]() {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        outputSize = m_outputSize;
        previewScene = m_previewScene;
        programScene = m_programScene;
        transitionInProgress = m_transitionInProgress;
        transitionStartTime = m_transitionStartTime;
        transitionStyle = m_transitionStyle;
        transitionCompleteTime = transitionStartTime + kTransitionDurationMs;
    };

    while (!m_stopRequested.load()) {
        auto frameStart = std::chrono::steady_clock::now();
        updateState();

        if (outputSize.isEmpty() || outputSize.width() <= 0 || outputSize.height() <= 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(kRenderIntervalMs));
            continue;
        }

        if (!previewCompositor) {
            previewCompositor = new SceneCompositor();
            previewCompositor->setOutputSize(outputSize);
            previewCompositor->setUseGPU(true);
        }
        if (!programCompositor) {
            programCompositor = new SceneCompositor();
            programCompositor->setOutputSize(outputSize);
            programCompositor->setUseGPU(true);
        }

        if (outputSize != previewCompositor->outputSize()) {
            previewCompositor->setOutputSize(outputSize);
            programCompositor->setOutputSize(outputSize);
        }

        previewCompositor->setScene(previewScene);
        programCompositor->setScene(programScene);

        QImage previewFrame;
        QImage programFrame;

        if (previewScene) {
            previewFrame = previewCompositor->composite(m_captureManager);
            emit previewFrameReady(previewFrame);
        }

        if (programScene) {
            if (transitionInProgress && previewScene) {
                qint64 elapsed = QDateTime::currentMSecsSinceEpoch() - transitionStartTime;
                float progress = static_cast<float>(elapsed) / static_cast<float>(kTransitionDurationMs);
                if (progress >= 1.0f) {
                    progress = 1.0f;
                    {
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_transitionInProgress = false;
                        m_programScene = previewScene;  // Update program so next frame composites correct scene
                    }
                    emit programSceneChanged(previewScene);
                }
                QImage fromFrame = programCompositor->composite(m_captureManager);
                QImage toFrame = previewCompositor->composite(m_captureManager);
                programFrame = blendTransition(fromFrame, toFrame, progress, transitionStyle);
            } else {
                programFrame = programCompositor->composite(m_captureManager);
            }

            if (!programFrame.isNull()) {
                emit programFrameReady(programFrame);
            }
        }

        // Step 8: Stable FPS - sleep remaining time (no busy-wait, no drift)
        auto frameEnd = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(frameEnd - frameStart).count();
        int sleepMs = static_cast<int>(kRenderIntervalMs) - static_cast<int>(elapsed);
        if (sleepMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }
    }

    delete previewCompositor;
    previewCompositor = nullptr;
    delete programCompositor;
    programCompositor = nullptr;

    emit finished();
}

} // namespace Core
