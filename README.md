# OBX Recorder

A lightweight, offline, all-in-one video recording application similar to a simplified OBS, built with C++20, Qt6, and FFmpeg.

## Features

- **Multi-Source Recording**: Webcam, screen capture, images, text overlays
- **Scene System**: Multiple scenes with configurable sources
- **Auto Scene Switching**: Automatic scene transitions based on rules:
  - Mouse movement to different monitors
  - Inactivity timeout
  - Active window changes
  - Hotkey triggers
- **Live Preview**: Real-time hardware-accelerated preview
- **FFmpeg Encoding**: H.264/H.265 with hardware acceleration (VideoToolbox on macOS)
- **Dockable UI**: Flexible Qt6 interface with customizable layout
- **Offline Operation**: No internet connection required

## Requirements

### macOS

- macOS 11.0 or later
- Xcode Command Line Tools
- CMake 3.20+
- Qt6 (6.2+)
- FFmpeg

### Installation (macOS)

```bash
# Install Homebrew (if not already installed)
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# Install dependencies
brew install cmake qt@6 ffmpeg

# Add Qt6 to PATH (add to ~/.zshrc or ~/.bash_profile)
export PATH="/opt/homebrew/opt/qt@6/bin:$PATH"
```

### Linux

```bash
# Ubuntu/Debian
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev \
                 libavcodec-dev libavformat-dev libavutil-dev \
                 libswscale-dev libswresample-dev

# Fedora
sudo dnf install cmake gcc-c++ qt6-qtbase-devel qt6-qtmultimedia-devel \
                 ffmpeg-devel
```

### Windows

- Visual Studio 2019 or later
- CMake 3.20+
- Qt6 (install from https://www.qt.io/download)
- FFmpeg (download from https://ffmpeg.org/download.html)

## Building

```bash
# Clone or navigate to project directory
cd "OBX LIVESTREAM"

# Create build directory
mkdir build
cd build

# Configure with CMake
cmake ..

# Build
cmake --build .

# Run
./ObxRecorder
```

### macOS-specific build

```bash
# Configure with Qt6 path
cmake .. -DCMAKE_PREFIX_PATH="/opt/homebrew/opt/qt@6"

# Build
cmake --build . --config Release

# Run
open ObxRecorder.app
```

### Distributing on macOS (avoiding “app is damaged” / Gatekeeper blocks)

To distribute OBX LIVESTREAM so macOS does not block it:

1. **Apple Developer account**  
   Enroll at [developer.apple.com](https://developer.apple.com) and create a **Developer ID Application** certificate (for apps distributed outside the App Store).

2. **Code sign the app** (required for notarization):
   ```bash
   codesign --force --deep --sign "Developer ID Application: Your Name (TEAM_ID)" \
     --entitlements cmake/OBX_LIVESTREAM.entitlements \
     --options runtime \
     build/ObxRecorder.app
   ```

3. **Notarize with Apple** (recommended so users can open without right‑click → Open):
   ```bash
   # Create a zip of the app
   ditto -c -k --keepParent build/ObxRecorder.app ObxRecorder.zip
   # Submit (use app-specific password for Apple ID)
   xcrun notarytool submit ObxRecorder.zip --apple-id "your@email.com" --team-id "TEAM_ID" --password "app-specific-password" --wait
   # Staple the notarization ticket to the app
   xcrun stapler staple build/ObxRecorder.app
   ```

4. **Bundle identity**  
   The app uses bundle ID `live.obxlivestream.app`, entitlements in `cmake/OBX_LIVESTREAM.entitlements`, and Hardened Runtime–friendly plist keys so it is suitable for signing and notarization.

## Project Structure

```
.
├── CMakeLists.txt
├── README.md
├── src/
│   ├── main.cpp
│   ├── core/               # Core engine
│   │   ├── VideoCapture.*  # Webcam capture
│   │   ├── ScreenCapture.* # Screen capture
│   │   ├── AudioCapture.*  # Audio capture
│   │   ├── Scene.*         # Scene management
│   │   ├── SceneCompositor.* # GPU compositor
│   │   ├── Recorder.*      # FFmpeg encoder
│   │   └── AutoSwitcher.*  # Auto-switching logic
│   └── ui/                 # Qt6 UI
│       ├── MainWindow.*
│       ├── PreviewWidget.*
│       ├── ScenePanel.*
│       ├── SourcePanel.*
│       └── SettingsDialog.*
├── resources/              # Assets
└── cmake/                  # CMake modules
```

## Architecture

### Core Engine

- **VideoCapture**: Platform-specific webcam capture (AVFoundation on macOS)
- **ScreenCapture**: Platform-specific screen capture (CGDisplayStream on macOS)
- **AudioCapture**: Platform-specific audio input (CoreAudio on macOS)
- **Scene**: Container for multiple sources with transform properties
- **SceneCompositor**: OpenGL-accelerated scene rendering
- **Recorder**: FFmpeg-based H.264/H.265 encoding with hardware acceleration
- **AutoSwitcher**: Rule-based automatic scene switching

### UI Components

- **MainWindow**: Main application window with dockable panels
- **PreviewWidget**: OpenGL preview with real-time rendering
- **ScenePanel**: Scene list and management
- **SourcePanel**: Source list for current scene
- **SettingsDialog**: Application configuration

## Usage

### Basic Workflow

1. **Launch Application**: The app opens with 3 default scenes
2. **Configure Settings**: Click "Settings" to configure resolution, codec, output path
3. **Add Sources**: In the Sources panel, add cameras, screens, images, or text
4. **Arrange Scene**: Adjust source positions and layering
5. **Start Recording**: Click "Start Recording" to begin
6. **Switch Scenes**: Click scenes in the Scene panel or enable auto-switching
7. **Stop Recording**: Click "Stop Recording" to finalize the video

### Auto Scene Switching

Enable auto-switching in Settings or via the toolbar button:

- **Monitor Change**: Automatically switch when mouse moves to different display
- **Inactivity**: Switch to talking-head scene after X seconds of no mouse movement
- **Window Focus**: Switch based on active application window
- **Hotkeys**: Configure keyboard shortcuts for manual override

### Keyboard Shortcuts

- `Cmd/Ctrl + R` - Start/Stop Recording
- `Cmd/Ctrl + L` - Go Live / End Stream
- `T` - Transition Preview to Program
- `Cmd/Ctrl + 1-9` - Select scene 1-9 for preview
- `Cmd/Ctrl + D` - Duplicate (in Scenes/Sources panels)
- `Cmd/Ctrl + C` / `Cmd/Ctrl + V` - Copy/Paste
- `Cmd/Ctrl + ↑/↓` - Move source up/down
- `Cmd/Ctrl + Shift + R` - Reset dock layout
- `Cmd/Ctrl + ,` - Open Settings
- `F1` - Keyboard shortcuts help
- `Cmd/Ctrl + Q` - Quit

## Current Implementation Status

### ✅ Completed

- Project structure and CMake configuration
- Complete header API design
- Core engine class skeletons
- UI framework with dockable panels
- Basic preview widget
- Settings dialog with all options
- Scene and source management
- Recorder initialization (FFmpeg setup)

### 🚧 In Progress (Stubs)

- Platform-specific capture implementations
  - macOS: AVFoundation for video, CoreAudio for audio, CGDisplayStream for screen
  - Windows: DirectShow/Media Foundation, WASAPI, DXGI
  - Linux: V4L2, ALSA/PulseAudio, X11
- FFmpeg video/audio encoding pipeline
- OpenGL compositor rendering
- Auto-switcher event monitoring

### 📋 TODO

- Implement actual capture backends
- Complete FFmpeg encoding integration
- Add GPU-accelerated compositing
- Implement source transform controls (resize, crop, rotate)
- Add source property editors
- Implement hotkey system
- Add recording preview with scrubbing
- Save/load scene configurations
- Add filters and effects
- Implement streaming output (RTMP)

## Development Notes

### Platform-Specific Code

Platform-specific implementations are marked with `TODO` comments:

- **VideoCapture**: Use AVFoundation (macOS), DirectShow (Windows), V4L2 (Linux)
- **ScreenCapture**: Use CGDisplayStream (macOS), DXGI (Windows), X11/Wayland (Linux)
- **AudioCapture**: Use CoreAudio (macOS), WASAPI (Windows), ALSA (Linux)

### Hardware Acceleration

- **macOS**: VideoToolbox encoder support is built-in
- **Windows**: Use NVENC (NVIDIA) or QuickSync (Intel)
- **Linux**: Use VAAPI or NVENC

### Adding New Features

1. Add new source types in `Scene.h` (SourceType enum)
2. Implement rendering in `Source::render()`
3. Add UI controls in source panels
4. Update compositor if needed for special effects

## Troubleshooting

### FFmpeg Not Found

```bash
# macOS
brew install ffmpeg
export PATH="/opt/homebrew/bin:$PATH"

# Verify
ffmpeg -version
```

### Qt6 Not Found

```bash
# macOS
brew install qt@6
export CMAKE_PREFIX_PATH="/opt/homebrew/opt/qt@6"

# Or specify in CMake
cmake .. -DCMAKE_PREFIX_PATH="/path/to/qt6"
```

### OpenGL Issues

Ensure your system supports OpenGL 3.3+:

```bash
# macOS
system_profiler SPDisplaysDataType | grep OpenGL

# Linux
glxinfo | grep "OpenGL version"
```

## License

Personal use project. Modify and extend as needed.

## Contributing

This is a personal project template. Feel free to fork and customize for your needs.

## Contributors

Contributor acknowledgments are for people only; automated or AI-assisted tooling is not listed.

## Acknowledgments

- Built with Qt6 and FFmpeg
- Inspired by OBS Studio
- Uses platform-native APIs for optimal performance

---

**Version**: 1.0.0  
**Last Updated**: February 2026
