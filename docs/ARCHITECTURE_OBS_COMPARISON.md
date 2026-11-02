# OBS Studio vs OBX Livestream — Architecture Comparison

This document summarizes how **OBS Studio** structures its backend (from [OBS Backend Design](https://docs.obsproject.com/backend-design)) and how **OBX Livestream** maps to those concepts. Use it to align OBX with OBS-style architecture where useful.

---

## 1. OBS Studio Backend (libobs) — Summary

### Core idea
- **libobs** = core library: main pipeline, video/audio subsystems, plugin framework.
- Everything is **modular**: four pluggable object types.

### Four plugin object types (libobs)

| Type | Role in OBS | Examples |
|------|-------------|----------|
| **Sources** | Render video and/or audio on stream | Display/game capture, images, video playback, **filters**, **transitions** |
| **Outputs** | Output the current mix | Streaming, recording (raw or encoded) |
| **Encoders** | Encode video/audio for outputs | x264, NVENC, QuickSync, FFmpeg AAC |
| **Services** | Streaming service integration | Twitch, YouTube (RTMP, APIs) |

### Three primary threads (OBS)

| Thread | File (libobs) | Responsibility |
|--------|----------------|----------------|
| **Graphics thread** | `obs-video.c` (`obs_graphics_thread`) | All rendering: preview + final mix |
| **Video thread** | `media-io/video-io.c` (`video_thread`) | Video encoding + output only |
| **Audio thread** | `media-io/audio-io.c` (`audio_thread`) | All audio: process, encode, output |

Rendering and encoding are **strictly separated**: graphics thread never encodes; video/audio threads never render.

### Output channels
- **Output channel** = which source is “on air” for that channel (set via `obs_set_output_source(channel, source)`).
- Sources are **hierarchical**: scenes and transitions have **sub-sources**; sub-sources can have their own sub-sources.
- OBS front-end mainly uses **one** output channel (one scene at a time); extra channels used for global audio, etc.

### Video pipeline (OBS)
1. **Graphics thread**: Draw all sources for channels 0..N onto a **final texture**.
2. Convert final texture to backend video format (e.g. YUV), attach **timestamp**.
3. Send frame to **video handler** → push into a **frame queue** (bounded, e.g. MAX_CACHE_SIZE).
4. **Video thread**:  
   - If queue full → duplicate last frame (frame skip to reduce CPU).  
   - Pull frames, send to **raw outputs** and/or **video encoders**.  
   - Encoder produces packets → sent to **outputs**.
5. Outputs that take both video and audio use an **interleave queue** so packets go out in **monotonic timestamp order**.

### Audio pipeline (OBS)
1. **Audio thread** runs at fixed tick (e.g. every 1024 samples ≈ 21 ms at 48 kHz).
2. Sources with audio push into **circular buffer** (`obs_source::audio_input_buf`); resampling/remix via **swresample** if rate/channels differ; **audio filters** run before insert.
3. Each tick: take a **snapshot of the audio source tree** (all sources that output/process audio).
4. For each **leaf** source: take audio from its circular buffer (closest to current timestamp) → put in `audio_output_buf`.
5. **Parent sources** (scenes, transitions) **mix/process** children via `audio_render` callback → result in their `audio_output_buf`.
6. At **root**: mix all channel roots → **final mix**.
7. Final mix → **raw outputs** and/or **audio encoders** → packets to outputs.
8. Same **interleave queue** for A/V outputs for monotonic timestamps.

### Design takeaways from OBS
- **Single audio thread** = single master clock; video is driven by or aligned to that clock.
- **Bounded frame queue** + “duplicate last frame when full” = encoder can’t block rendering.
- **Interleave queue** for encoded A/V = correct mux order (no speedup/desync from wrong packet order).
- **Hierarchical sources** = scenes and transitions are just sources; composition is a tree.
- **Encoders and outputs are separate** = same encoder can feed multiple outputs; outputs can be raw or encoded.

---

## 2. OBX Livestream — Current Mapping to OBS

### Rough equivalence table

| OBS concept | OBX component(s) | Notes |
|-------------|------------------|--------|
| **Graphics thread** (render only) | `RenderPipeline`, `SceneCompositor` / `SceneCompositorMetal` | Renders program output; no encoding here. |
| **Video thread** (encode + output) | `Recorder::processEncoding()`, `Streamer` (video path) | Encoding and muxing on dedicated thread(s). |
| **Audio thread** (process + encode + output) | `AudioMixer` (QTimer 10 ms), then recorder/streamer audio | Mixer = master clock; recorder/streamer consume mixed audio. |
| **Sources** (video/audio) | `Source` / `Sources.cpp`, `CaptureManager`, `VideoCapture`, `ScreenCapture`, `AudioCapture` | Sources provide frames/audio; not a single “source tree” like OBS. |
| **Scenes** (source with sub-sources) | `Scene`, `ScenePanel` | Scene = collection of sources; composition in `SceneCompositor`. |
| **Transitions** | `RenderPipeline` transition style, `StudioModeWidget` | Fade/cut; not a full “transition source” with sub-sources. |
| **Outputs** | `Recorder`, `Streamer` | Recording and streaming; both take same program feed. |
| **Encoders** | `Recorder` (FFmpeg), `VideoEncoderConfig`, `Streamer` | Encoders live inside Recorder/Streamer rather than separate plugin objects. |
| **Filters** (on sources) | `VideoFilters`, `AudioFilters`, `FilterChain`, `VideoFrameProcessor` | Applied per-source; Metal path may skip some CPU filters. |
| **Output channels** | Effectively one “program” output | No multi-channel abstraction like OBS. |
| **Interleave queue** (A/V order) | `Recorder::processEncoding()` PTS-order processing | Smaller PTS first; same idea as OBS. |

### Threading in OBX
- **Main / UI thread**: UI, `AudioMixer` (QTimer), connections from compositor to recorder/streamer.
- **Capture threads**: e.g. `AudioCapture` on its own thread, capture callbacks.
- **Encoding thread**: `Recorder::processEncoding()` (one thread for both video and audio queues, ordered by PTS).
- **Rendering**: Compositor runs in response to pipeline; can be on main or tied to render context.

So OBX has **separate capture, mix, encode, and render** roles, but not the exact “graphics / video / audio” three-thread split of OBS (e.g. no dedicated video-only thread; encoding is one thread handling both).

### Audio master clock
- **OBS**: Audio thread ticks at fixed intervals; video is not the time source.
- **OBX**: `AudioMixer` 10 ms blocks + `getCurrentPtsMs()` as master; `FrameTimingController::shouldOutputVideoFrame(audioPts)` throttles video to that clock. Same idea: **audio = master**, video follows.

### Gaps / differences vs OBS
1. **No separate “encoder” plugin type** — encoders are inside Recorder/Streamer; could be abstracted later.
2. **No output channels** — single program output; could add channel abstraction if you want OBS-style routing.
3. **Source tree** — OBX has scenes and sources but not the same hierarchical “source tree” with a single recursive render/mix; composition is more ad hoc.
4. **Video frame queue** — Recorder has a bounded video queue and drops when full; similar to OBS “duplicate last frame” idea (OBX drops new frame to preserve timeline).
5. **Services** — OBX has stream URL/settings but no first-class “service” plugin type like Twitch/YouTube in OBS.

---

## 3. Possible Improvements (OBS-Inspired)

- **Dedicated video output thread**: Move “pull from video queue and encode” into its own thread (like OBS `video_thread`) so encoding never blocks the compositor or main thread.
- **Encoder abstraction**: Define a small “encoder” interface (video + audio) and plug in FFmpeg, VideoToolbox, etc., so Recorder/Streamer only handle muxing and output.
- **Explicit output channels**: If you ever need multiple “program” outputs or global audio, introduce something like `obs_set_output_source(channel, source)` and route mixer/compositor by channel.
- **Source tree and audio_render**: Unify sources and scenes into one tree; have each node (scene, transition) mix its children via a single callback path (like OBS `audio_render`) for clearer sync and effects.
- **Document pipeline diagram**: Draw “capture → mix/composite → queues → encode → output” and mark threads (like the OBS docs) so new contributors see the flow quickly.

---

## 4. References

- [OBS Studio Backend Design](https://docs.obsproject.com/backend-design) — main source for this comparison.
- [OBS Source API](https://docs.obsproject.com/reference-sources), [Graphics API](https://docs.obsproject.com/reference-libobs-graphics) — for deeper dives.
- OBX: `src/core/` — RenderPipeline, SceneCompositor, AudioMixer, Recorder, Streamer, CaptureManager, Scene, Source.
