#include "VideoCapture.h"
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <QDebug>
#include <QImage>

@interface VideoCaptureDelegate : NSObject<AVCaptureVideoDataOutputSampleBufferDelegate>
@property (nonatomic, assign) Core::VideoCapture* capture;
@end

@implementation VideoCaptureDelegate

- (void)captureOutput:(AVCaptureOutput *)output
didOutputSampleBuffer:(CMSampleBufferRef)sampleBuffer
       fromConnection:(AVCaptureConnection *)connection {
    
    if (!self.capture) return;
    
    CVImageBufferRef imageBuffer = CMSampleBufferGetImageBuffer(sampleBuffer);
    if (!imageBuffer) return;
    
    CVPixelBufferLockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
    
    size_t width = CVPixelBufferGetWidth(imageBuffer);
    size_t height = CVPixelBufferGetHeight(imageBuffer);
    size_t bytesPerRow = CVPixelBufferGetBytesPerRow(imageBuffer);
    void* baseAddress = CVPixelBufferGetBaseAddress(imageBuffer);
    
    // Create QImage from the buffer (BGRA from AVFoundation)
    // Qt Format_ARGB32 on little-endian is BGRA in memory, matching the camera buffer
    QImage frame((uchar*)baseAddress, (int)width, (int)height, (int)bytesPerRow, QImage::Format_ARGB32);
    // Single fast copy only — no format conversion here to minimize latency and avoid blocking the capture pipeline
    QImage frameCopy = frame.copy();
    CVPixelBufferUnlockBaseAddress(imageBuffer, kCVPixelBufferLock_ReadOnly);
    emit self.capture->frameReady(frameCopy);
}

@end

namespace Core {

class VideoCapture::Impl {
public:
    AVCaptureSession* session = nullptr;
    AVCaptureDevice* device = nullptr;
    AVCaptureDeviceInput* input = nullptr;
    AVCaptureVideoDataOutput* output = nullptr;
    VideoCaptureDelegate* delegate = nullptr;
    dispatch_queue_t queue = nullptr;
    
    ~Impl() {
        cleanup();
    }
    
    void cleanup() {
        if (session) {
            [session stopRunning];
        }
        
        if (queue) {
            dispatch_release(queue);
            queue = nullptr;
        }
        
        if (delegate) {
            [delegate release];
            delegate = nullptr;
        }
        
        if (output) {
            [output release];
            output = nullptr;
        }
        
        if (input) {
            [input release];
            input = nullptr;
        }
        
        if (device) {
            [device release];
            device = nullptr;
        }
        
        if (session) {
            [session release];
            session = nullptr;
        }
    }
};

VideoCapture::VideoCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

VideoCapture::~VideoCapture() {
    stop();
}

QList<VideoCapture::DeviceInfo> VideoCapture::getAvailableDevices() {
    QList<DeviceInfo> devices;
    
    @autoreleasepool {
        // Get video devices
        AVCaptureDeviceDiscoverySession* discoverySession = 
            [AVCaptureDeviceDiscoverySession discoverySessionWithDeviceTypes:@[AVCaptureDeviceTypeBuiltInWideAngleCamera, AVCaptureDeviceTypeExternal]
                                                                   mediaType:AVMediaTypeVideo
                                                                    position:AVCaptureDevicePositionUnspecified];
        
        NSArray<AVCaptureDevice*>* videoDevices = discoverySession.devices;
        
        for (AVCaptureDevice* device in videoDevices) {
            DeviceInfo info;
            info.id = QString::fromNSString(device.uniqueID);
            info.name = QString::fromNSString(device.localizedName);
            
            // Get description
            NSString* position = @"";
            if (device.position == AVCaptureDevicePositionFront) {
                position = @"Front";
            } else if (device.position == AVCaptureDevicePositionBack) {
                position = @"Back";
            }
            
            info.description = QString::fromNSString([NSString stringWithFormat:@"%@ Camera", position]);
            
            devices.append(info);
        }
    }
    
    return devices;
}

bool VideoCapture::start(const QString& deviceId, int width, int height, int fps) {
    if (m_isCapturing) {
        qWarning() << "VideoCapture already capturing";
        return false;
    }
    
    @autoreleasepool {
        NSString* nsDeviceId = deviceId.toNSString();
        
        // Find device
        m_impl->device = [AVCaptureDevice deviceWithUniqueID:nsDeviceId];
        if (!m_impl->device) {
            qWarning() << "Camera device not found:" << deviceId;
            emit error("Camera device not found");
            return false;
        }
        
        [m_impl->device retain];
        
        // Create input
        NSError* err = nil;
        m_impl->input = [AVCaptureDeviceInput deviceInputWithDevice:m_impl->device error:&err];
        if (!m_impl->input || err) {
            qWarning() << "Failed to create camera input:" << QString::fromNSString(err.localizedDescription);
            emit error("Failed to access camera");
            return false;
        }
        [m_impl->input retain];
        
        // Create session
        m_impl->session = [[AVCaptureSession alloc] init];
        [m_impl->session beginConfiguration];
        
        // Use requested resolution — never reduce camera quality below what the user asked for.
        // Pick the best preset that meets or exceeds requested width/height.
        if (width >= 3840 || height >= 2160) {
            if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset3840x2160]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset3840x2160;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset1920x1080]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset1920x1080;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset1280x720]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset1280x720;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset640x480]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset640x480;
            }
        } else if (width >= 1920 || height >= 1080) {
            if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset1920x1080]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset1920x1080;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset1280x720]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset1280x720;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset640x480]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset640x480;
            }
        } else if (width >= 1280 || height >= 720) {
            if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset1280x720]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset1280x720;
            } else if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset640x480]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset640x480;
            }
        } else {
            if ([m_impl->session canSetSessionPreset:AVCaptureSessionPreset640x480]) {
                m_impl->session.sessionPreset = AVCaptureSessionPreset640x480;
            }
        }
        
        // Add input
        if ([m_impl->session canAddInput:m_impl->input]) {
            [m_impl->session addInput:m_impl->input];
        } else {
            qWarning() << "Cannot add camera input to session";
            emit error("Cannot configure camera");
            [m_impl->session commitConfiguration];
            return false;
        }
        
        // Create output
        m_impl->output = [[AVCaptureVideoDataOutput alloc] init];
        
        // Set pixel format
        NSDictionary* settings = @{
            (NSString*)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA)
        };
        m_impl->output.videoSettings = settings;
        m_impl->output.alwaysDiscardsLateVideoFrames = YES;
        
        // Create delegate
        m_impl->delegate = [[VideoCaptureDelegate alloc] init];
        m_impl->delegate.capture = this;
        
        // High-priority serial queue for minimal capture-to-callback latency
        m_impl->queue = dispatch_queue_create("com.personalrecorder.videocapture", DISPATCH_QUEUE_SERIAL);
        dispatch_set_target_queue(m_impl->queue, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_HIGH, 0));
        
        // Set delegate
        [m_impl->output setSampleBufferDelegate:m_impl->delegate queue:m_impl->queue];
        
        // Add output
        if ([m_impl->session canAddOutput:m_impl->output]) {
            [m_impl->session addOutput:m_impl->output];
        } else {
            qWarning() << "Cannot add camera output to session";
            emit error("Cannot configure camera output");
            [m_impl->session commitConfiguration];
            return false;
        }
        
        // Set frame rate
        AVCaptureConnection* connection = [m_impl->output connectionWithMediaType:AVMediaTypeVideo];
        if (connection.isVideoMinFrameDurationSupported) {
            connection.videoMinFrameDuration = CMTimeMake(1, fps);
        }
        if (connection.isVideoMaxFrameDurationSupported) {
            connection.videoMaxFrameDuration = CMTimeMake(1, fps);
        }
        
        [m_impl->session commitConfiguration];
        
        // Start session
        dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_HIGH, 0), ^{
            [m_impl->session startRunning];
        });
        
        m_currentDevice = deviceId;
        m_frameSize = QSize(width, height);
        m_isCapturing = true;
        
        qDebug() << "VideoCapture started:" << deviceId << width << "x" << height << "@" << fps << "fps";
        
        return true;
    }
}

void VideoCapture::stop() {
    if (!m_isCapturing) {
        return;
    }
    
    m_isCapturing = false;
    m_impl->cleanup();
    
    qDebug() << "VideoCapture stopped";
}

} // namespace Core
