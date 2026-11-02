# OBX LIVESTREAM — Dependencies & Audio Setup

## Apple / OBS-style audio compliance

- **Sample rate:** 48 kHz preferred for video (Apple standard; OBS uses system or 48k).
- **Channels:** Stereo (two channels). Mono sources are duplicated to L/R.
- **Capture format:** Linear PCM, 16-bit signed integer, interleaved (Core Audio best practice).
- **Capture API:** Core Audio HAL (AudioUnit) with input callback; same approach as professional apps.
- **Recording:** AAC in MP4/MOV; timestamps and interleaving match FFmpeg/Apple expectations.

If the mic device is 44.1 kHz, the app uses 48 kHz when the HAL allows it; otherwise it uses the device rate and the mixer resamples to 48 kHz for the recorder.

## Required for building and running

### 1. FFmpeg (required for recording/streaming and **audio encoding**)

Audio in recordings uses FFmpeg’s **libswresample** and the AAC encoder in **libavcodec**. If FFmpeg is missing or built without these, recording may have no audio.

**macOS (Homebrew):**
```bash
brew install ffmpeg
```

Verify that the key libraries are present:
```bash
brew list ffmpeg | grep -E "libavcodec|libavformat|libswresample"
# You should see libavcodec, libavformat, libswresample (and others)
```

**Check that FFmpeg has AAC encoding:**
```bash
ffmpeg -encoders 2>/dev/null | grep aac
# Should show: AES ... aac  (encoders)
```

### 2. Qt 6

- **macOS:** `brew install qt@6` (or use the official installer).
- Ensure `qmake` or `cmake` can find Qt6 (e.g. set `PATH` to include the Qt bin directory).

### 3. macOS system frameworks (no install needed)

The app links against these for **audio capture** (microphone) and video:

| Framework        | Purpose                    |
|-----------------|----------------------------|
| **CoreAudio**   | Enumerate devices, capture mic input |
| **AudioToolbox**| AudioUnit for low-latency capture    |
| **Foundation**  | Used by CoreAudio / Objective-C      |
| **CoreFoundation** | Used by CoreAudio                 |
| AVFoundation    | Camera capture             |
| VideoToolbox    | Hardware video encoding    |
| ScreenCaptureKit | Screen capture           |
| Metal / MetalKit | Rendering                 |

They are part of the OS; you only need a recent macOS (e.g. 12+).

---

## If recordings have no audio

1. **Microphone permission**  
   - First run, macOS should show a prompt: “OBX LIVESTREAM would like to access the microphone.”  
   - If you denied it: **System Settings → Privacy & Security → Microphone** → enable **OBX LIVESTREAM** (or your app name).

2. **FFmpeg and audio**  
   - Confirm FFmpeg is installed and in the same architecture as the app (e.g. both Apple Silicon or both Intel):
     ```bash
     file $(which ffmpeg)
     file build/ObxRecorder.app/Contents/MacOS/ObxRecorder
     ```
   - If you run from the `.app`, ensure the app can load FFmpeg dylibs (e.g. `DYLD_LIBRARY_PATH` or RPATH; `build.sh` sets RPATH for Homebrew).

3. **Run from Terminal to see logs**  
   ```bash
   cd build
   ./ObxRecorder.app/Contents/MacOS/ObxRecorder
   ```
   - When you start recording, look for:
     - `MainWindow: feeding first mixer audio to recorder` → mixer is sending audio.
     - `Recorder: first audio packet written` → encoder is writing audio to the file.
   - If you see “Failed to start microphone” or no “feeding first mixer audio”, the problem is likely permissions or CoreAudio, not FFmpeg.

4. **Audio device**  
   - In the app: **Settings → Audio** and choose the correct input device.  
   - In **Audio Mixer**, ensure the mic channel is not muted.

---

## Summary

- **Audio capture:** CoreAudio + AudioToolbox (+ Foundation/CoreFoundation) — all system frameworks.  
- **Audio encoding/muxing:** FFmpeg (avcodec, avformat, **swresample**).  
- **Missing audio in recordings:** Usually mic permission, wrong/unsupported device, or FFmpeg not found/not built with AAC/swresample; the logs above help narrow it down.
