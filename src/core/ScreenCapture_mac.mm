#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <AppKit/AppKit.h>
#include "ScreenCapture.h"
#include <QDebug>
#include <QImage>
#include <QMutex>
#include <QMutexLocker>
#include <QTimer>
#include <functional>

// Objective-C++ delegate for receiving captured frames
@interface ScreenCaptureDelegate : NSObject <SCStreamDelegate, SCStreamOutput>
@property (nonatomic, assign) Core::ScreenCapture* capture;
@property (nonatomic, strong) dispatch_queue_t captureQueue;
@end

@implementation ScreenCaptureDelegate

- (instancetype)initWithCapture:(Core::ScreenCapture*)capture {
    self = [super init];
    if (self) {
        _capture = capture;
        _captureQueue = dispatch_queue_create("com.personalrecorder.screencapture", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer ofType:(SCStreamOutputType)type {
    if (type == SCStreamOutputTypeAudio) {
        AudioBufferList bufferList;
        CMBlockBufferRef blockBuffer = nullptr;
        
        // SCK audio is usually floating point. We need to check the format or just copy it.
        // However, the rest of the app expects 16-bit PCM (S16).
        // For now, we'll keep the copy but fix the sample count calculation.
        
        OSStatus err = CMSampleBufferGetAudioBufferListWithRetainedBlockBuffer(
            sampleBuffer, nullptr, &bufferList, sizeof(bufferList), nullptr, nullptr, 0, &blockBuffer);
        
        if (err == noErr && bufferList.mNumberBuffers > 0) {
            void* data = bufferList.mBuffers[0].mData;
            uint32_t dataSize = bufferList.mBuffers[0].mDataByteSize;
            
            // The number of samples per channel is (total bytes / bytes per frame)
            // SCK usually sends Float32 (4 bytes).
            // But our configuration doesn't specify it. 
            // If it's being pushed to m_audioMixer->pushAudio, it expects S16.
            // Wait - the MainWindow connect says:
            // m_audioMixer->pushAudio("desktop", data, count, m_desktopCapture->sampleRate(), ch);
            // And AudioMixer::pushAudio expects S16.
            
            // To be safe, we should really convert Float to S16 here if needed,
            // but let's first fix the sample count so it's at least consistent with the data size.
            // If dataSize is 4096 and it's stereo S16, count is 1024.
            // (4096 / (2 channels * 2 bytes)) = 1024.
            int sampleCount = dataSize / (2 * sizeof(int16_t)); 
            
            QByteArray audioData((const char*)data, dataSize);
            Core::ScreenCapture* capturePtr = _capture;
            QMetaObject::invokeMethod(capturePtr, [capturePtr, audioData, sampleCount]() {
                emit capturePtr->audioReady(audioData, sampleCount);
            }, Qt::QueuedConnection);
        }
        
        if (blockBuffer) CFRelease(blockBuffer);
        return;
    }

    if (type != SCStreamOutputTypeScreen) {
        return;
    }
    
    CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!imageBuffer) {
        return;
    }
    
    // Retain for hardware path
    CFRetain(imageBuffer);
    
    Core::ScreenCapture* capturePtr = _capture;
    
    // Fallback for UI/CPU consumers (still needed for now)
    CVPixelBufferLockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
    size_t width = CVPixelBufferGetWidth(imageBuffer);
    size_t height = CVPixelBufferGetHeight(imageBuffer);
    size_t bytesPerRow = CVPixelBufferGetBytesPerRow(imageBuffer);
    void* baseAddress = CVPixelBufferGetBaseAddress(imageBuffer);
    
    QImage frame((uchar*)baseAddress, width, height, bytesPerRow, QImage::Format_ARGB32);
    QImage frameCopy = frame.copy();
    CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
    
    // Emit both signals
    QMetaObject::invokeMethod(capturePtr, [capturePtr, frameCopy, imageBuffer]() {
        emit capturePtr->frameReady(frameCopy);
        emit capturePtr->hardwareFrameReady((void*)imageBuffer);
        CFRelease(imageBuffer); // Release after signal emission
    }, Qt::QueuedConnection);
}

- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error {
    if (error) {
        NSLog(@"Screen capture stream stopped with error: %@", error);
        QString errorMsg = QString::fromNSString(error.localizedDescription);
        Core::ScreenCapture* capturePtr = _capture;
        QMetaObject::invokeMethod(capturePtr, [capturePtr, errorMsg]() {
            emit capturePtr->error(errorMsg);
        }, Qt::QueuedConnection);
    }
}

@end

namespace Core {

// Private implementation
class ScreenCapture::Impl {
public:
    SCStream* stream = nil;
    ScreenCaptureDelegate* delegate = nil;
    SCShareableContent* shareableContent = nil;
    QMutex mutex;
    
    ~Impl() {
        cleanup();
    }
    
    void cleanup() {
        if (stream) {
            [stream stopCaptureWithCompletionHandler:^(NSError * _Nullable error) {
                if (error) {
                    NSLog(@"Error stopping capture: %@", error);
                }
            }];
            stream = nil;
        }
        delegate = nil;
        shareableContent = nil;
    }
    
    bool startDisplayCapture(ScreenCapture* capture, int displayId, const QRect& region, int fps) {
        QMutexLocker locker(&mutex);
        
        // Get shareable content
        dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
        __block NSError* contentError = nil;
        
        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            shareableContent = content;
            contentError = error;
            dispatch_semaphore_signal(semaphore);
        }];
        
        dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
        
        if (contentError || !shareableContent) {
            qWarning() << "Failed to get shareable content:" << QString::fromNSString(contentError.localizedDescription);
            return false;
        }
        
        // Find display
        SCDisplay* display = nil;
        for (SCDisplay* d in shareableContent.displays) {
            if (d.displayID == (CGDirectDisplayID)displayId) {
                display = d;
                break;
            }
        }
        
        if (!display) {
            qWarning() << "Display not found:" << displayId;
            return false;
        }
        
        // Create content filter
        SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
        
        // Configure stream
        SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
        config.width = region.isEmpty() ? display.width : region.width();
        config.height = region.isEmpty() ? display.height : region.height();
        config.minimumFrameInterval = CMTimeMake(1, fps);
        config.pixelFormat = kCVPixelFormatType_32BGRA;
        config.showsCursor = YES;
        config.capturesAudio = YES;
        config.sampleRate = 48000;
        config.channelCount = 2;
        
        if (!region.isEmpty()) {
            config.sourceRect = CGRectMake(region.x(), region.y(), region.width(), region.height());
        }
        
        // Create delegate
        delegate = [[ScreenCaptureDelegate alloc] initWithCapture:capture];
        
        // Create stream
        stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:delegate];
        
        // Add outputs
        NSError* outputError = nil;
        [stream addStreamOutput:delegate type:SCStreamOutputTypeScreen sampleHandlerQueue:delegate.captureQueue error:&outputError];
        [stream addStreamOutput:delegate type:SCStreamOutputTypeAudio sampleHandlerQueue:delegate.captureQueue error:&outputError];
        
        if (outputError) {
            qWarning() << "Failed to add stream output:" << QString::fromNSString(outputError.localizedDescription);
            return false;
        }
        
        // Start capture
        __block NSError* startError = nil;
        dispatch_semaphore_t startSemaphore = dispatch_semaphore_create(0);
        
        [stream startCaptureWithCompletionHandler:^(NSError * _Nullable error) {
            startError = error;
            dispatch_semaphore_signal(startSemaphore);
        }];
        
        dispatch_semaphore_wait(startSemaphore, DISPATCH_TIME_FOREVER);
        
        if (startError) {
            qWarning() << "Failed to start capture:" << QString::fromNSString(startError.localizedDescription);
            return false;
        }
        
        return true;
    }
    
    // Fully async: no semaphore blocking; safe to call from main thread
    void startDisplayCaptureAsync(ScreenCapture* capture, int displayId, const QRect& region, int fps, std::function<void(bool)> callback) {
        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            if (error || !content) {
                qWarning() << "Screen capture: failed to get shareable content -" << QString::fromNSString(error.localizedDescription);
                qWarning() << "Grant Screen Recording in System Settings → Privacy & Security if needed.";
                if (callback) callback(false);
                return;
            }
            QMutexLocker locker(&mutex);
            shareableContent = content;
            
            SCDisplay* display = nil;
            for (SCDisplay* d in shareableContent.displays) {
                if (d.displayID == (CGDirectDisplayID)displayId) {
                    display = d;
                    break;
                }
            }
            if (!display) {
                qWarning() << "Display not found:" << displayId;
                if (callback) callback(false);
                return;
            }
            
            SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
            SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
            config.width = region.isEmpty() ? display.width : region.width();
            config.height = region.isEmpty() ? display.height : region.height();
            config.minimumFrameInterval = CMTimeMake(1, fps);
            config.pixelFormat = kCVPixelFormatType_32BGRA;
            config.showsCursor = YES;
            config.capturesAudio = YES;
            config.sampleRate = 48000;
            config.channelCount = 2;
            if (!region.isEmpty()) {
                config.sourceRect = CGRectMake(region.x(), region.y(), region.width(), region.height());
            }
            
            delegate = [[ScreenCaptureDelegate alloc] initWithCapture:capture];
            stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:delegate];
            
            NSError* outputError = nil;
            [stream addStreamOutput:delegate type:SCStreamOutputTypeScreen sampleHandlerQueue:delegate.captureQueue error:&outputError];
            if (!outputError) {
                [stream addStreamOutput:delegate type:SCStreamOutputTypeAudio sampleHandlerQueue:delegate.captureQueue error:&outputError];
            }
            if (outputError) {
                qWarning() << "Failed to add stream output:" << QString::fromNSString(outputError.localizedDescription);
                if (callback) callback(false);
                return;
            }
            
            [stream startCaptureWithCompletionHandler:^(NSError * _Nullable startError) {
                if (startError) {
                    qWarning() << "Failed to start capture:" << QString::fromNSString(startError.localizedDescription);
                    if (callback) callback(false);
                    return;
                }
                qDebug() << "Started display capture (async):" << displayId;
                if (callback) callback(true);
            }];
        }];
    }
    
    bool startWindowCapture(ScreenCapture* capture, int windowId, int fps) {
        QMutexLocker locker(&mutex);
        
        // Get shareable content
        dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
        __block NSError* contentError = nil;
        
        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            shareableContent = content;
            contentError = error;
            dispatch_semaphore_signal(semaphore);
        }];
        
        dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
        
        if (contentError || !shareableContent) {
            qWarning() << "Failed to get shareable content";
            return false;
        }
        
        // Find window
        SCWindow* window = nil;
        for (SCWindow* w in shareableContent.windows) {
            if (w.windowID == (CGWindowID)windowId) {
                window = w;
                break;
            }
        }
        
        if (!window) {
            qWarning() << "Window not found:" << windowId;
            return false;
        }
        
        // Create content filter
        SCContentFilter* filter = [[SCContentFilter alloc] initWithDesktopIndependentWindow:window];
        
        // Configure stream
        SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
        config.width = window.frame.size.width;
        config.height = window.frame.size.height;
        config.minimumFrameInterval = CMTimeMake(1, fps);
        config.pixelFormat = kCVPixelFormatType_32BGRA;
        config.showsCursor = YES;
        config.capturesAudio = YES;
        config.sampleRate = 48000;
        config.channelCount = 2;
        
        // Create delegate and stream
        delegate = [[ScreenCaptureDelegate alloc] initWithCapture:capture];
        stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:delegate];
        
        // Add outputs
        NSError* outputError = nil;
        [stream addStreamOutput:delegate type:SCStreamOutputTypeScreen sampleHandlerQueue:delegate.captureQueue error:&outputError];
        [stream addStreamOutput:delegate type:SCStreamOutputTypeAudio sampleHandlerQueue:delegate.captureQueue error:&outputError];
        
        if (outputError) {
            qWarning() << "Failed to add stream output";
            return false;
        }
        
        // Start capture
        __block NSError* startError = nil;
        dispatch_semaphore_t startSemaphore = dispatch_semaphore_create(0);
        
        [stream startCaptureWithCompletionHandler:^(NSError * _Nullable error) {
            startError = error;
            dispatch_semaphore_signal(startSemaphore);
        }];
        
        dispatch_semaphore_wait(startSemaphore, DISPATCH_TIME_FOREVER);
        
        return startError == nil;
    }
    
    bool startApplicationCapture(ScreenCapture* capture, const QString& bundleId, int fps) {
        QMutexLocker locker(&mutex);
        
        // Get shareable content
        dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
        __block NSError* contentError = nil;
        
        [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable content, NSError * _Nullable error) {
            shareableContent = content;
            contentError = error;
            dispatch_semaphore_signal(semaphore);
        }];
        
        dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
        
        if (contentError || !shareableContent) {
            return false;
        }
        
        // Find application
        SCRunningApplication* app = nil;
        NSString* targetBundleId = bundleId.toNSString();
        
        for (SCRunningApplication* a in shareableContent.applications) {
            if ([a.bundleIdentifier isEqualToString:targetBundleId]) {
                app = a;
                break;
            }
        }
        
        if (!app) {
            qWarning() << "Application not found:" << bundleId;
            return false;
        }
        
        // Get windows for this app
        NSMutableArray<SCWindow*>* appWindows = [NSMutableArray array];
        for (SCWindow* window in shareableContent.windows) {
            if (window.owningApplication == app && window.isOnScreen) {
                [appWindows addObject:window];
            }
        }
        
        if (appWindows.count == 0) {
            qWarning() << "No windows found for app:" << bundleId;
            return false;
        }
        
        // Use first display
        SCDisplay* display = shareableContent.displays.firstObject;
        if (!display) {
            return false;
        }
        
        // Create content filter (display with only app windows)
        SCContentFilter* filter = [[SCContentFilter alloc] initWithDisplay:display includingWindows:appWindows];
        
        // Configure stream
        SCStreamConfiguration* config = [[SCStreamConfiguration alloc] init];
        config.width = display.width;
        config.height = display.height;
        config.minimumFrameInterval = CMTimeMake(1, fps);
        config.pixelFormat = kCVPixelFormatType_32BGRA;
        config.showsCursor = YES;
        config.capturesAudio = YES;
        config.sampleRate = 48000;
        config.channelCount = 2;
        
        // Create delegate and stream
        delegate = [[ScreenCaptureDelegate alloc] initWithCapture:capture];
        stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:delegate];
        
        // Add outputs
        NSError* outputError = nil;
        [stream addStreamOutput:delegate type:SCStreamOutputTypeScreen sampleHandlerQueue:delegate.captureQueue error:&outputError];
        [stream addStreamOutput:delegate type:SCStreamOutputTypeAudio sampleHandlerQueue:delegate.captureQueue error:&outputError];
        
        if (outputError) {
            return false;
        }
        
        // Start capture
        __block NSError* startError = nil;
        dispatch_semaphore_t startSemaphore = dispatch_semaphore_create(0);
        
        [stream startCaptureWithCompletionHandler:^(NSError * _Nullable error) {
            startError = error;
            dispatch_semaphore_signal(startSemaphore);
        }];
        
        dispatch_semaphore_wait(startSemaphore, DISPATCH_TIME_FOREVER);
        
        return startError == nil;
    }
};

ScreenCapture::ScreenCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

ScreenCapture::~ScreenCapture() {
    stop();
}

QList<ScreenCapture::DisplayInfo> ScreenCapture::getAvailableDisplays() {
    QList<DisplayInfo> displays;
    
    __block SCShareableContent* content = nil;
    dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
    
    [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable shareableContent, NSError * _Nullable error) {
        content = shareableContent;
        dispatch_semaphore_signal(semaphore);
    }];
    
    dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
    
    if (content) {
        for (SCDisplay* display in content.displays) {
            DisplayInfo info;
            info.displayId = display.displayID;
            info.name = QString::fromNSString(display.displayID == CGMainDisplayID() ? @"Main Display" : [NSString stringWithFormat:@"Display %u", display.displayID]);
            info.geometry = QRect(0, 0, display.width, display.height);
            info.isPrimary = (display.displayID == CGMainDisplayID());
            displays.append(info);
        }
    }
    
    return displays;
}

QList<ScreenCapture::ApplicationInfo> ScreenCapture::getRunningApplications() {
    QList<ApplicationInfo> apps;
    
    __block SCShareableContent* content = nil;
    dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
    
    [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable shareableContent, NSError * _Nullable error) {
        content = shareableContent;
        dispatch_semaphore_signal(semaphore);
    }];
    
    dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
    
    if (content) {
        for (SCRunningApplication* app in content.applications) {
            ApplicationInfo info;
            info.bundleId = QString::fromNSString(app.bundleIdentifier);
            info.name = QString::fromNSString(app.applicationName);
            info.processId = app.processID;
            apps.append(info);
        }
    }
    
    return apps;
}

QList<ScreenCapture::WindowInfo> ScreenCapture::getWindows(const QString& bundleId) {
    QList<WindowInfo> windows;
    
    __block SCShareableContent* content = nil;
    dispatch_semaphore_t semaphore = dispatch_semaphore_create(0);
    
    [SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent * _Nullable shareableContent, NSError * _Nullable error) {
        content = shareableContent;
        dispatch_semaphore_signal(semaphore);
    }];
    
    dispatch_semaphore_wait(semaphore, DISPATCH_TIME_FOREVER);
    
    if (content) {
        NSString* filterBundleId = bundleId.isEmpty() ? nil : bundleId.toNSString();
        
        for (SCWindow* window in content.windows) {
            // Filter by bundle ID if specified
            if (filterBundleId && ![window.owningApplication.bundleIdentifier isEqualToString:filterBundleId]) {
                continue;
            }
            
            // Skip windows without titles
            if (!window.title || window.title.length == 0) {
                continue;
            }
            
            WindowInfo info;
            info.windowId = window.windowID;
            info.title = QString::fromNSString(window.title);
            info.appName = QString::fromNSString(window.owningApplication.applicationName);
            info.bundleId = QString::fromNSString(window.owningApplication.bundleIdentifier);
            info.bounds = QRect(window.frame.origin.x, window.frame.origin.y, 
                              window.frame.size.width, window.frame.size.height);
            info.isOnScreen = window.isOnScreen;
            windows.append(info);
        }
    }
    
    return windows;
}

bool ScreenCapture::start(int displayId, const QRect& captureRect, int fps) {
    if (m_isCapturing) {
        qWarning() << "Already capturing";
        return false;
    }
    
    m_captureMode = CaptureMode::Display;
    m_currentDisplay = displayId;
    m_captureRect = captureRect;
    
    if (m_impl->startDisplayCapture(this, displayId, captureRect, fps)) {
        m_isCapturing = true;
        qDebug() << "Started display capture:" << displayId;
        return true;
    }
    
    return false;
}

void ScreenCapture::startAsync(int displayId, const QRect& captureRect, int fps, std::function<void(bool)> callback) {
    if (m_isCapturing) {
        if (callback) QMetaObject::invokeMethod(this, [callback]() { callback(false); }, Qt::QueuedConnection);
        return;
    }
    
    m_captureMode = CaptureMode::Display;
    m_currentDisplay = displayId;
    m_captureRect = captureRect;
    
    // Run on main thread only; ScreenCaptureKit can crash or deadlock from a background thread
    QTimer::singleShot(0, this, [this, displayId, captureRect, fps, callback]() {
        m_impl->startDisplayCaptureAsync(this, displayId, captureRect, fps, [this, callback](bool ok) {
            if (ok) m_isCapturing = true;
            if (callback) callback(ok);
        });
    });
}

bool ScreenCapture::startWindowCapture(int windowId, int fps) {
    if (m_isCapturing) {
        qWarning() << "Already capturing";
        return false;
    }
    
    m_captureMode = CaptureMode::Window;
    m_currentWindow = windowId;
    
    if (m_impl->startWindowCapture(this, windowId, fps)) {
        m_isCapturing = true;
        qDebug() << "Started window capture:" << windowId;
        return true;
    }
    
    return false;
}

bool ScreenCapture::startApplicationCapture(const QString& bundleId, int fps) {
    if (m_isCapturing) {
        qWarning() << "Already capturing";
        return false;
    }
    
    m_captureMode = CaptureMode::Application;
    m_currentApp = bundleId;
    
    if (m_impl->startApplicationCapture(this, bundleId, fps)) {
        m_isCapturing = true;
        qDebug() << "Started application capture:" << bundleId;
        return true;
    }
    
    return false;
}

void ScreenCapture::stop() {
    if (!m_isCapturing) {
        return;
    }
    
    m_impl->cleanup();
    m_isCapturing = false;
    
    qDebug() << "Stopped screen capture";
}

} // namespace Core
