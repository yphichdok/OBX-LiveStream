cmake_minimum_required(VERSION 3.20)
project(ObxRecorder VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Platform detection
if(APPLE)
    set(PLATFORM_MACOS TRUE)
    add_definitions(-DPLATFORM_MACOS)
elseif(WIN32)
    set(PLATFORM_WINDOWS TRUE)
    add_definitions(-DPLATFORM_WINDOWS)
elseif(UNIX)
    set(PLATFORM_LINUX TRUE)
    add_definitions(-DPLATFORM_LINUX)
endif()

# Find Qt6
find_package(Qt6 REQUIRED COMPONENTS
    Core
    Widgets
    Svg
    Multimedia
    OpenGL
    OpenGLWidgets
)

# Find FFmpeg
find_path(AVCODEC_INCLUDE_DIR libavcodec/avcodec.h)
find_library(AVCODEC_LIBRARY avcodec)
find_library(AVFORMAT_LIBRARY avformat)
find_library(AVUTIL_LIBRARY avutil)
find_library(SWSCALE_LIBRARY swscale)
find_library(SWRESAMPLE_LIBRARY swresample)

if(NOT AVCODEC_INCLUDE_DIR OR NOT AVCODEC_LIBRARY)
    message(WARNING "FFmpeg not found. Install FFmpeg: brew install ffmpeg (macOS)")
endif()

# Platform-specific frameworks
if(PLATFORM_MACOS)
    find_library(COREMEDIA_FRAMEWORK CoreMedia)
    find_library(AVFOUNDATION_FRAMEWORK AVFoundation)
    find_library(COREVIDEO_FRAMEWORK CoreVideo)
    find_library(VIDEOTOOLBOX_FRAMEWORK VideoToolbox)
    find_library(COREGRAPHICS_FRAMEWORK CoreGraphics)
    find_library(COREAUDIO_FRAMEWORK CoreAudio)
    find_library(AUDIOTOOLBOX_FRAMEWORK AudioToolbox)
    find_library(SCREENCAPTUREKIT_FRAMEWORK ScreenCaptureKit)
    
    set(PLATFORM_LIBRARIES
        ${COREMEDIA_FRAMEWORK}
        ${AVFOUNDATION_FRAMEWORK}
        ${COREVIDEO_FRAMEWORK}
        ${VIDEOTOOLBOX_FRAMEWORK}
        ${COREGRAPHICS_FRAMEWORK}
        ${COREAUDIO_FRAMEWORK}
        ${AUDIOTOOLBOX_FRAMEWORK}
        ${SCREENCAPTUREKIT_FRAMEWORK}
    )
endif()

# Source files
set(CORE_SOURCES
    src/core/AudioCapture.cpp
    src/core/Scene.cpp
    src/core/SceneCompositor.cpp
    src/core/Recorder.cpp
    src/core/AutoSwitcher.cpp
    src/core/CaptureManager.cpp
    src/core/AudioFilters.cpp
    src/core/VideoFilters.cpp
)

# Platform-specific video capture
if(PLATFORM_MACOS)
    list(APPEND CORE_SOURCES src/core/VideoCapture_mac.mm)
    list(APPEND CORE_SOURCES src/core/ScreenCapture_mac.mm)
    list(APPEND CORE_SOURCES src/core/AudioCapture_mac.mm)
else()
    list(APPEND CORE_SOURCES src/core/VideoCapture.cpp)
endif()

set(CORE_HEADERS
    src/core/VideoCapture.h
    src/core/ScreenCapture.h
    src/core/AudioCapture.h
    src/core/AudioFilter.h
    src/core/AudioFilters.h
    src/core/Scene.h
    src/core/SceneCompositor.h
    src/core/Recorder.h
    src/core/AutoSwitcher.h
    src/core/CaptureManager.h
    src/core/VideoFilter.h
    src/core/VideoFilters.h
)

set(UI_SOURCES
    src/ui/MainWindow.cpp
    src/ui/PreviewWidget.cpp
    src/ui/InteractivePreviewWidget.cpp
    src/ui/StudioModeWidget.cpp
    src/ui/ScenePanel.cpp
    src/ui/SceneListWidget.cpp
    src/ui/SourcePanel.cpp
    src/ui/SourceListWidget.cpp
    src/ui/AudioMixerPanel.cpp
    src/ui/LowerThirdPanel.cpp
    src/ui/LowerThirdRenderer.cpp
    src/ui/AddSourceDialog.cpp
    src/ui/SourcePropertiesDialog.cpp
    src/ui/AudioPropertiesDialog.cpp
    src/ui/SettingsDialog.cpp
)

set(UI_HEADERS
    src/ui/MainWindow.h
    src/ui/PreviewWidget.h
    src/ui/InteractivePreviewWidget.h
    src/ui/StudioModeWidget.h
    src/ui/ScenePanel.h
    src/ui/SceneListWidget.h
    src/ui/SourcePanel.h
    src/ui/SourceListWidget.h
    src/ui/AudioMixerPanel.h
    src/ui/LowerThirdPanel.h
    src/ui/LowerThirdRenderer.h
    src/ui/AddSourceDialog.h
    src/ui/SourcePropertiesDialog.h
    src/ui/SettingsDialog.h
)

# Icon resources (variable-based: .qrc file)
set(RCC_SRCS "")
qt_add_resources(RCC_SRCS ${CMAKE_CURRENT_SOURCE_DIR}/resources/resources.qrc)

# App icon for macOS bundle (OBX_LIVESTREAM_LOGO.icns in resources/app-icon/)
set(APP_ICON_SOURCES "")
if(PLATFORM_MACOS)
    set(APP_ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/app-icon/OBX_LIVESTREAM_LOGO.icns")
    if(EXISTS "${APP_ICON_PATH}")
        set_source_files_properties("${APP_ICON_PATH}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
        list(APPEND APP_ICON_SOURCES "${APP_ICON_PATH}")
    endif()
endif()

# Main executable
add_executable(ObxRecorder
    src/main.cpp
    ${CORE_SOURCES}
    ${CORE_HEADERS}
    ${UI_SOURCES}
    ${UI_HEADERS}
    ${RCC_SRCS}
    ${APP_ICON_SOURCES}
)

target_include_directories(ObxRecorder PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${AVCODEC_INCLUDE_DIR}
)

target_link_libraries(ObxRecorder PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Svg
    Qt6::Multimedia
    Qt6::OpenGL
    Qt6::OpenGLWidgets
    ${AVCODEC_LIBRARY}
    ${AVFORMAT_LIBRARY}
    ${AVUTIL_LIBRARY}
    ${SWSCALE_LIBRARY}
    ${SWRESAMPLE_LIBRARY}
    ${PLATFORM_LIBRARIES}
)

# macOS-specific settings (bundle identity and notarization-ready)
if(PLATFORM_MACOS)
    set(MACOS_ENTITLEMENTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/OBX_LIVESTREAM.entitlements")
    set_target_properties(ObxRecorder PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/MacOSXBundleInfo.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME "OBX LIVESTREAM"
        XCODE_ATTRIBUTE_CODE_SIGN_ENTITLEMENTS "${MACOS_ENTITLEMENTS}"
    )
endif()

# Install
install(TARGETS ObxRecorder
    BUNDLE DESTINATION .
    RUNTIME DESTINATION bin
)
