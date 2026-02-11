# Filter Chain Architecture (Step 7)

Each source supports a stack of filters that are modular, order-dependent, and GPU-accelerated when possible.

## Architecture

```
Source
├── videoFilterChain()  → FilterChain
│   └── apply order: [Crop] → [Color] → [LUT] → [Sharpen] → [ChromaKey] → [Blur] → ...
└── audioFilterChain()  → FilterChain
    └── apply order: [EQ] → [Compressor] → ...
```

## Video Filters

| Filter | Type ID | Description |
|--------|---------|-------------|
| Crop | `crop` | Crop to rectangle |
| Color Correction | `color_correction` | Brightness, contrast, saturation |
| LUT | `lut` | 3D LUT color grading (stub) |
| Sharpen | `sharpen` | Unsharp mask |
| Chroma Key | `chroma_key` | Green screen removal |
| Blur | `blur` | Gaussian-style blur |

## Audio Filters

| Filter | Description |
|--------|-------------|
| EQ | 3-band equalizer |
| Compressor | Dynamics processor |

Audio filters are applied via `source->audioFilterChain().applyAudioFilters()` when audio is routed per-source (e.g. Media source with audio).

## Usage

```cpp
// Add filters to a source
auto crop = std::make_shared<CropFilter>();
crop->setCropRect(QRect(0, 0, 1920, 1080));
source->videoFilterChain().appendVideoFilter(crop);

auto sharpen = FilterFactory::createVideoFilter(FilterType::Sharpen);
if (auto* sf = dynamic_cast<SharpenFilter*>(sharpen.get()))
    sf->setAmount(50);
source->videoFilterChain().appendVideoFilter(sharpen);

// Reorder
source->videoFilterChain().moveVideoFilter(1, 0);

// Remove
source->videoFilterChain().removeVideoFilterAt(0);
```

## Render Path

1. `source->render()` → raw frame
2. `source->videoFilterChain().applyVideoFilters(frame)` → filtered frame
3. Compositor applies crop (legacy), frame shape, opacity, bounds

When filters are present, GPU hardware path is bypassed (falls back to CPU) until GPU filter support is implemented.

## Extensibility

- **FilterFactory::createVideoFilter(typeId)** – create filters by type (enables plugins)
- **VideoFilter::supportsGPU()** – override for GPU-accelerated filters
- **VideoFilter::parameters() / setParameters()** – serialization for persistence
