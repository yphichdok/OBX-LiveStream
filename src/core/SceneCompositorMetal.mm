#if !defined(__APPLE__)
#error This file must be compiled on macOS
#endif

#import <Metal/Metal.h>
#import <MetalKit/MetalKit.h>
#import <CoreVideo/CoreVideo.h>
#import <QuartzCore/CAMetalLayer.h>
#include "SceneCompositor.h"
#include "Scene.h"
#include "Source.h"
#include "CaptureManager.h"
#include <QImage>
#include <QDebug>
#include <QMap>

namespace Core {

/**
 * @brief Metal-accelerated compositor (Step 3: preferred on macOS)
 *
 * GPU handles: compositing, scaling, color correction, transformations,
 * alpha blending, source layering. Zero-copy CVPixelBuffer path when available.
 */
class MetalCompositor {
public:
    MetalCompositor() = default;
    ~MetalCompositor() { cleanup(); }

    bool initialize() {
        if (m_device) return true;
        m_device = MTLCreateSystemDefaultDevice();
        if (!m_device) {
            qWarning() << "MetalCompositor: No Metal device";
            return false;
        }
        m_commandQueue = [m_device newCommandQueue];
        if (!m_commandQueue) return false;

        CVReturn cvRet = CVMetalTextureCacheCreate(kCFAllocatorDefault, nullptr, m_device, nullptr, &m_cvTextureCache);
        if (cvRet != kCVReturnSuccess || !m_cvTextureCache) {
            qWarning() << "MetalCompositor: Failed to create texture cache";
            return false;
        }

        if (!createPipelineState()) return false;
        if (!createQuadBuffer()) return false;

        qDebug() << "MetalCompositor: Initialized (Metal backend)";
        return true;
    }

    void cleanup() {
        m_cvTextureCache = nullptr;
        m_pipelineState = nil;
        m_vertexBuffer = nil;
        m_outputTexture = nil;
        m_outputBuffer = nil;
        m_commandQueue = nil;
        m_device = nil;
    }

    QImage composite(std::shared_ptr<Scene> scene, const QSize& outputSize,
                     const QColor& backgroundColor, CaptureManager* captureManager) {
        if (!scene || outputSize.isEmpty() || !initialize()) {
            QImage empty(outputSize, QImage::Format_ARGB32);
            empty.fill(backgroundColor);
            return empty;
        }

        @autoreleasepool {
            if (!m_outputTexture || m_outputWidth != outputSize.width() || m_outputHeight != outputSize.height()) {
                createOutputTexture(outputSize.width(), outputSize.height());
            }

            id<MTLCommandBuffer> cmdBuffer = [m_commandQueue commandBuffer];
            id<MTLRenderCommandEncoder> encoder = [cmdBuffer renderCommandEncoderWithDescriptor:currentRenderPassDescriptor(backgroundColor)];
            if (!encoder) return QImage();

            [encoder setRenderPipelineState:m_pipelineState];
            [encoder setViewport:(MTLViewport){0, 0, (double)outputSize.width(), (double)outputSize.height(), 0, 1}];

            const auto sources = scene->sources();
            for (const auto& source : sources) {
                if (!source->isVisible()) continue;

                QString captureId = source->data("captureId").toString();
                id<MTLTexture> tex = nil;

                void* hwFrame = captureManager && !captureId.isEmpty() ? captureManager->getHardwareFrame(captureId) : nullptr;
                if (hwFrame) {
                    tex = textureFromCVPixelBuffer((CVPixelBufferRef)hwFrame);
                }
                if (!tex) {
                    QImage img = source->render(captureManager);
                    if (!img.isNull()) tex = textureFromQImage(img);
                }
                if (!tex) continue;

                [encoder setFragmentTexture:tex atIndex:0];
                float opacity = source->opacity();
                // flipY=1 for VideoCapture when flipVertical ON (fix upside-down camera)
                bool shouldFlip = source->type() == Core::SourceType::VideoCapture &&
                    (!source->data("flipVertical").isValid() || source->data("flipVertical").toBool());
                float flipY = shouldFlip ? 1.0f : 0.0f;
                [encoder setFragmentBytes:&opacity length:sizeof(float) atIndex:0];
                [encoder setFragmentBytes:&flipY length:sizeof(float) atIndex:1];

                QRect b = source->bounds();
                float dstX = b.x(), dstY = b.y(), dstW = b.width(), dstH = b.height();
                float outputW = outputSize.width(), outputH = outputSize.height();

                // TriangleStrip order: topLeft, bottomLeft, topRight, bottomRight (avoids triangle cut-off)
                // Normalized 0..1 coords; tex: (0,1)=top-left, (0,0)=bottom-left, (1,1)=top-right, (1,0)=bottom-right
                float v0x = dstX / outputW, v0y = dstY / outputH;                                    // top-left
                float v1x = dstX / outputW, v1y = (dstY + dstH) / outputH;                            // bottom-left
                float v2x = (dstX + dstW) / outputW, v2y = dstY / outputH;                            // top-right
                float v3x = (dstX + dstW) / outputW, v3y = (dstY + dstH) / outputH;                   // bottom-right
                float vertexData[20] = {
                    v0x, v0y, 0, 0, 1,   // top-left, tex top-left
                    v1x, v1y, 0, 0, 0,   // bottom-left, tex bottom-left
                    v2x, v2y, 0, 1, 1,   // top-right, tex top-right
                    v3x, v3y, 0, 1, 0    // bottom-right, tex bottom-right
                };
                [encoder setVertexBytes:vertexData length:sizeof(vertexData) atIndex:0];

                [encoder drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
            }

            [encoder endEncoding];
            [cmdBuffer commit];
            [cmdBuffer waitUntilCompleted];

            return readOutputToQImage(outputSize);
        }
    }

private:
    id<MTLDevice> m_device = nil;
    id<MTLCommandQueue> m_commandQueue = nil;
    CVMetalTextureCacheRef m_cvTextureCache = nullptr;
    id<MTLRenderPipelineState> m_pipelineState = nil;
    id<MTLBuffer> m_vertexBuffer = nil;
    id<MTLTexture> m_outputTexture = nil;
    id<MTLTexture> m_outputBuffer = nil;
    int m_outputWidth = 0, m_outputHeight = 0;

    static const char* vertexShaderSrc() {
        return R"(
            #include <metal_stdlib>
            using namespace metal;
            struct VertexIn {
                float2 position;
                float2 texCoord;
            };
            struct VertexOut {
                float4 position [[position]];
                float2 texCoord;
            };
            vertex VertexOut vertexMain(const device float* vertices [[buffer(0)]],
                                       uint vid [[vertex_id]]) {
                VertexOut out;
                float2 pos = float2(vertices[vid*5], vertices[vid*5+1]);
                float2 tex = float2(vertices[vid*5+3], vertices[vid*5+4]);
                out.position = float4(pos.x * 2.0 - 1.0, 1.0 - (pos.y * 2.0), 0, 1);
                out.texCoord = tex;
                return out;
            }
        )";
    }

    static const char* fragmentShaderSrc() {
        return R"(
            #include <metal_stdlib>
            using namespace metal;
            fragment float4 fragmentMain(float2 texCoord [[stage_in]],
                                        texture2d<float> sourceTexture [[texture(0)]],
                                        constant float& opacity [[buffer(0)]],
                                        constant float& flipY [[buffer(1)]]) {
                constexpr sampler s(coord::normalized, filter::linear);
                float2 uv = texCoord;
                if (flipY > 0.5) uv.y = 1.0 - uv.y;
                float4 c = sourceTexture.sample(s, uv);
                float3 adj = saturate(c.rgb);
                return float4(adj, c.a * opacity);
            }
        )";
    }

    bool createPipelineState() {
        NSError* err = nil;
        NSString* vSrc = [NSString stringWithUTF8String:vertexShaderSrc()];
        NSString* fSrc = [NSString stringWithUTF8String:fragmentShaderSrc()];
        NSString* combined = [NSString stringWithFormat:@"%@\n%@", vSrc, fSrc];

        id<MTLLibrary> lib = [m_device newLibraryWithSource:combined options:nil error:&err];
        if (!lib) {
            qWarning() << "MetalCompositor: Shader compile error:" << (err ? [err.localizedDescription UTF8String] : "unknown");
            return false;
        }

        id<MTLFunction> vs = [lib newFunctionWithName:@"vertexMain"];
        id<MTLFunction> fs = [lib newFunctionWithName:@"fragmentMain"];
        if (!vs || !fs) return false;

        MTLRenderPipelineDescriptor* desc = [MTLRenderPipelineDescriptor new];
        desc.vertexFunction = vs;
        desc.fragmentFunction = fs;
        desc.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
        desc.colorAttachments[0].blendingEnabled = YES;
        desc.colorAttachments[0].sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
        desc.colorAttachments[0].destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        desc.colorAttachments[0].sourceAlphaBlendFactor = MTLBlendFactorSourceAlpha;
        desc.colorAttachments[0].destinationAlphaBlendFactor = MTLBlendFactorOneMinusSourceAlpha;

        m_pipelineState = [m_device newRenderPipelineStateWithDescriptor:desc error:&err];
        if (!m_pipelineState) {
            qWarning() << "MetalCompositor: Pipeline error:" << (err ? [err.localizedDescription UTF8String] : "unknown");
            return false;
        }
        return true;
    }

    bool createQuadBuffer() {
        return true;
    }

    void createOutputTexture(int w, int h) {
        m_outputWidth = w;
        m_outputHeight = h;
        MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                       width:w height:h mipmapped:NO];
        desc.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        desc.storageMode = MTLStorageModeShared;
        m_outputTexture = [m_device newTextureWithDescriptor:desc];
    }

    MTLRenderPassDescriptor* currentRenderPassDescriptor(const QColor& bg) {
        MTLRenderPassDescriptor* rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        rpd.colorAttachments[0].texture = m_outputTexture;
        rpd.colorAttachments[0].loadAction = MTLLoadActionClear;
        rpd.colorAttachments[0].storeAction = MTLStoreActionStore;
        rpd.colorAttachments[0].clearColor = MTLClearColorMake(bg.redF(), bg.greenF(), bg.blueF(), bg.alphaF());
        return rpd;
    }

    id<MTLTexture> textureFromCVPixelBuffer(CVPixelBufferRef pb) {
        if (!pb || !m_cvTextureCache) return nil;
        size_t w = CVPixelBufferGetWidth(pb);
        size_t h = CVPixelBufferGetHeight(pb);

        CVMetalTextureRef cvTex = nullptr;
        CVReturn ret = CVMetalTextureCacheCreateTextureFromImage(
            kCFAllocatorDefault, m_cvTextureCache, pb, nullptr,
            MTLPixelFormatBGRA8Unorm, w, h, 0, &cvTex);
        if (ret != kCVReturnSuccess || !cvTex) return nil;

        id<MTLTexture> tex = CVMetalTextureGetTexture(cvTex);
        CVBufferRelease(cvTex);
        return tex;
    }

    id<MTLTexture> textureFromQImage(const QImage& img) {
        if (img.isNull()) return nil;
        QImage conv = img.convertToFormat(QImage::Format_ARGB32);
        if (conv.format() != QImage::Format_ARGB32) conv = conv.convertToFormat(QImage::Format_RGBA8888);

        MTLTextureDescriptor* desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm
                                                                                       width:conv.width() height:conv.height() mipmapped:NO];
        desc.usage = MTLTextureUsageShaderRead;
        id<MTLTexture> tex = [m_device newTextureWithDescriptor:desc];

        MTLRegion region = MTLRegionMake2D(0, 0, conv.width(), conv.height());
        [tex replaceRegion:region mipmapLevel:0 withBytes:conv.bits() bytesPerRow:conv.bytesPerLine()];
        return tex;
    }

    QImage readOutputToQImage(const QSize& size) {
        if (!m_outputTexture || size.isEmpty()) return QImage();

        QImage result(size.width(), size.height(), QImage::Format_ARGB32);
        MTLRegion region = MTLRegionMake2D(0, 0, size.width(), size.height());
        [m_outputTexture getBytes:result.bits() bytesPerRow:result.bytesPerLine() fromRegion:region mipmapLevel:0];
        return result;
    }
};

// C-style API for SceneCompositor
static MetalCompositor* g_metalCompositor = nullptr;

bool metalCompositorInitialize() {
    if (!g_metalCompositor) g_metalCompositor = new MetalCompositor();
    return g_metalCompositor->initialize();
}

QImage metalCompositorComposite(std::shared_ptr<Scene> scene, const QSize& outputSize,
                                 const QColor& backgroundColor, CaptureManager* captureManager) {
    if (!g_metalCompositor) return QImage();
    return g_metalCompositor->composite(scene, outputSize, backgroundColor, captureManager);
}

void metalCompositorCleanup() {
    if (g_metalCompositor) {
        g_metalCompositor->cleanup();
        delete g_metalCompositor;
        g_metalCompositor = nullptr;
    }
}

} // namespace Core
