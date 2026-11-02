#!/bin/bash
# Build script for OBX Recorder

set -e

echo "OBX Recorder - Build Script"
echo "================================="

# Check for dependencies
echo "Checking dependencies..."

if ! command -v cmake &> /dev/null; then
    echo "Error: CMake not found. Install with: brew install cmake"
    exit 1
fi

# Qt6 is found by CMake via CMAKE_PREFIX_PATH; optional check for Homebrew path
if [ -z "$CMAKE_PREFIX_PATH" ] && [ ! -d "/opt/homebrew/opt/qt@6" ] && [ ! -d "/usr/local/opt/qt@6" ]; then
    echo "Note: Qt6 path not set. If configure fails, use: export CMAKE_PREFIX_PATH=/opt/homebrew/opt/qt@6"
fi

if ! command -v ffmpeg &> /dev/null; then
    echo "Warning: FFmpeg not found. Install with: brew install ffmpeg"
else
    # Audio in recordings needs libswresample and AAC encoder
    if ffmpeg -encoders 2>/dev/null | grep -q "aac"; then
        echo "FFmpeg: found (with AAC encoder for audio recording)"
    else
        echo "Warning: FFmpeg may lack AAC encoder. Audio in recordings might fail. Use: brew install ffmpeg"
    fi
fi

# Detect Qt6 path
QT6_PATH=""
if [ -d "/opt/homebrew/opt/qt@6" ]; then
    QT6_PATH="/opt/homebrew/opt/qt@6"
elif [ -d "/usr/local/opt/qt@6" ]; then
    QT6_PATH="/usr/local/opt/qt@6"
fi

echo "Qt6 path: ${QT6_PATH:-system}"

# Create build directory
if [ -d "build" ]; then
    echo "Cleaning existing build directory..."
    rm -rf build
fi

mkdir -p build
cd build

# Configure
echo "Configuring with CMake..."
if [ -n "$QT6_PATH" ]; then
    cmake .. -DCMAKE_PREFIX_PATH="$QT6_PATH" -DCMAKE_BUILD_TYPE=Release
else
    cmake .. -DCMAKE_BUILD_TYPE=Release
fi

# Build
echo "Building..."
cmake --build . --config Release -j$(sysctl -n hw.ncpu)

echo ""
echo "Build complete!"
echo "Run with: ./build/ObxRecorder"

# On macOS, if .app bundle was created
if [ -d "ObxRecorder.app" ]; then
    echo "Or: open build/ObxRecorder.app"
fi
