# OBX LIVESTREAM — Encoder Architecture (Step 4)

Hardware-accelerated encoding with fallback chain for low CPU usage, stable 60fps, and real-time streaming without overheating.

## Encoder Selection

| Codec | Hardware (macOS) | Software Fallback |
|-------|-----------------|-------------------|
| H.264 | h264_videotoolbox | libx264 |
| H.265 | hevc_videotoolbox | libx265 |
| AV1   | av1_videotoolbox (M3+) | libsvtav1, libaom-av1 |
| ProRes| — | prores_ks, prores |

## Design Principles

1. **Hardware-first** — VideoToolbox (macOS) preferred when available
2. **Automatic fallback** — If hardware fails (busy, unsupported), use software
3. **Switching** — Can explicitly choose hardware-only or software-only via legacy codec options

## Recording vs Streaming

- **Recording**: Quality-oriented options (realtime=0, allow_sw for fallback)
- **Streaming**: Latency-oriented (realtime=1 for VideoToolbox, zerolatency for libx264)

## Benefits

- Low CPU usage (hardware does the work)
- Stable 60fps
- High-quality bitrate control
- Real-time streaming without overheating

## Future Codecs

The `VideoEncoderConfig` abstraction makes it easy to add new codecs (e.g. AV1 when FFmpeg gains av1_videotoolbox support). Add to `getCandidates()` and the fallback chain handles the rest.
