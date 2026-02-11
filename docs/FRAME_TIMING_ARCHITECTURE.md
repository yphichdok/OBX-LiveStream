# Frame Timing & Synchronization System (Step 8)

Ensures no frame duplication, no frame drops, no audio drift, and stable output FPS.

## Architecture

```
┌─────────────────────┐     ┌──────────────────────┐     ┌─────────────────┐
│  Render Pipeline    │     │ FrameTimingController│     │ Recorder/Streamer│
│  (60 FPS internal)  │────▶│  shouldOutput?      │────▶│  (30/60 FPS)     │
│  programFrameReady  │     │  getOutputPts()     │     │  addVideoFrame   │
└─────────────────────┘     └──────────────────────┘     └─────────────────┘
         │                              │
         │                              │
         ▼                              ▼
┌─────────────────────┐     ┌──────────────────────┐
│  Audio Mixer         │     │  Audio = Master Clock│
│  getCurrentPtsMs()   │     │  Video PTS = audio   │
└─────────────────────┘     └──────────────────────┘
```

## Components

### FrameTimingController

- **Target FPS**: Configurable (30, 60, etc.)
- **Audio master**: Uses `getCurrentPtsMs()` from AudioMixer for sync
- **No duplication**: Skips frames when ahead (audioPts < nextOutputPts)
- **No drops when possible**: Outputs frame when due
- **Catch-up when behind**: Advances nextOutputPts, stats as "dropped"

### Logic

1. **First frame**: Always output
2. **Ahead**: `audioPts < nextOutputPts - tolerance` → skip (framesSkipped++)
3. **On time / late**: Output with PTS = nextOutputPts, advance
4. **Behind**: Advance nextOutputPts to catch up (framesDropped++)

### Render Loop

- Uses `steady_clock` for frame timing
- Sleeps remaining time: `sleep(max(0, 16ms - elapsed))`
- Reduces drift vs fixed sleep

## Integration

- **MainWindow**: Creates FrameTimingController, resets on record/stream start
- **Target FPS**: From recorder/streamer settings; max of both when both active
- **programFrameReady**: Only forwards to recorder/streamer when `shouldOutputVideoFrame()` returns true

## Stats (for monitoring)

- `framesOutput()` – frames sent to encoder
- `framesSkipped()` – frames withheld (ahead of schedule)
- `framesDropped()` – output timestamps skipped (behind, catch-up)

## Audio Drift Prevention

- Audio is master clock (Step 5)
- Video frames use audio PTS for timestamping
- FrameTimingController aligns output PTS to audio timeline
- Encoder receives video and audio with consistent PTS
