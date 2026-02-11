#pragma once

#include <QImage>
#include <QSize>
#include <QColor>
#include <memory>

namespace Core {

class Scene;
class CaptureManager;

/**
 * @brief Metal compositor C API (implemented in SceneCompositorMetal.mm)
 *
 * Step 3: GPU-accelerated rendering on macOS. Metal preferred, OpenGL fallback.
 */
bool metalCompositorInitialize();
QImage metalCompositorComposite(std::shared_ptr<Scene> scene, const QSize& outputSize,
                                 const QColor& backgroundColor, CaptureManager* captureManager);
void metalCompositorCleanup();

} // namespace Core
