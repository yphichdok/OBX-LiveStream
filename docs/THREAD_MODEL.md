# OBX LIVESTREAM — Thread Model & GPU Rendering

## Step 3: GPU-Accelerated Rendering Layer

- **Metal** (preferred on macOS): Zero-copy CVPixelBuffer path, full GPU compositing
- **OpenGL** (fallback): IOSurface zero-copy, color correction in shaders
- **60 FPS** render loop for smooth multi-source output

Responsibilities on GPU: compositing, scaling, color correction, transformations, alpha blending, source layering.

---

## Step 2: Thread Model

Professional engine with dedicated threads for each critical component to prevent dropped frames and audio desync.

## Thread Architecture

| Component | Thread | Description |
|-----------|--------|-------------|
| **Main thread** | UI | Window management, scene/transition coordination, user input |
| **Video capture** | Platform (ScreenCaptureKit dispatch queue, AVFoundation) | Camera, screen, NDI capture callbacks |
| **Video processing** | `VideoProcessingThread` | Filters, scaling, color conversion (VideoFrameProcessor) |
| **Audio capture** | CoreAudio real-time HAL | Microphone samples via ring buffer |
| **Audio processing** | `AudioCaptureThread` | Mic drain, filters, EQ, volume/mute (AudioCapture timer) |
| **Rendering** | `RenderPipeline` QThread | GPU compositing, scene blending |
| **Encoding** | Recorder/Streamer `m_encodingThread` | CPU/GPU encoding, muxing |
| **File I/O / streaming** | Same as encoding | av_interleaved_write_frame, RTMP write |

## Data Flow

1. **Video**: Capture → (QueuedConnection) → VideoFrameProcessor → filters → CaptureManager::setLastFrame
2. **Audio**: CoreAudio callback → ring buffer → AudioCapture timer (on capture thread) → filters → emit audioReady
3. **Rendering**: RenderPipeline reads from CaptureManager → composite → emit previewFrameReady/programFrameReady
4. **Output**: programFrameReady → Recorder/Streamer queues → encoding thread → file/RTMP

## Thread Safety

- **CaptureManager**: `m_frameMutex` protects `lastFrame`/`lastHardwareFrame` for render and processing threads
- **Recorder/Streamer**: Queue + condition variable for frame/sample submission
- **AudioCapture**: `m_ringMutex` in Impl for ring buffer (CoreAudio callback vs drain)
