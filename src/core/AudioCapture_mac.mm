#import <Foundation/Foundation.h>
#import <CoreAudio/CoreAudio.h>
#import <AudioToolbox/AudioToolbox.h>
#include "AudioCapture.h"
#include "AudioFilter.h"
#include <QDebug>
#include <QTimer>
#include <mutex>
#include <vector>
#include <cstring>

namespace Core {

// Forward declaration for callback used in Impl::start (defined after Impl)
OSStatus audioCaptureInputCallback(void* inRefCon, AudioUnitRenderActionFlags* ioActionFlags,
                                   const AudioTimeStamp* inTimeStamp, UInt32 inBusNumber,
                                   UInt32 inNumberFrames, AudioBufferList* ioData);

QList<AudioCapture::DeviceInfo> AudioCapture::getAvailableDevices() {
    QList<DeviceInfo> devices;
    
    AudioObjectPropertyAddress propertyAddress = {
        kAudioHardwarePropertyDevices,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    
    UInt32 dataSize = 0;
    OSStatus status = AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &propertyAddress, 0, NULL, &dataSize);
    if (status != noErr) {
        qWarning() << "Failed to get audio device list size";
        return devices;
    }
    
    int deviceCount = dataSize / sizeof(AudioDeviceID);
    AudioDeviceID* deviceIds = (AudioDeviceID*)malloc(dataSize);
    status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &propertyAddress, 0, NULL, &dataSize, deviceIds);
    if (status != noErr) {
        qWarning() << "Failed to get audio device list";
        free(deviceIds);
        return devices;
    }
    
    for (int i = 0; i < deviceCount; ++i) {
        AudioDeviceID deviceId = deviceIds[i];
        
        // Check if device has input streams
        propertyAddress.mSelector = kAudioDevicePropertyStreams;
        propertyAddress.mScope = kAudioDevicePropertyScopeInput;
        status = AudioObjectGetPropertyDataSize(deviceId, &propertyAddress, 0, NULL, &dataSize);
        if (status != noErr || dataSize == 0) {
            continue; // Not an input device
        }
        
        DeviceInfo info;
        info.id = QString::number(deviceId);
        
        // Get name
        CFStringRef name = NULL;
        dataSize = sizeof(CFStringRef);
        propertyAddress.mSelector = kAudioDevicePropertyDeviceNameCFString;
        propertyAddress.mScope = kAudioObjectPropertyScopeGlobal;
        status = AudioObjectGetPropertyData(deviceId, &propertyAddress, 0, NULL, &dataSize, &name);
        if (status == noErr && name) {
            info.name = QString::fromNSString((__bridge NSString*)name);
            CFRelease(name);
        } else {
            info.name = QString("Unknown Device (%1)").arg(deviceId);
        }
        
        // Get channels (from first stream usually)
        propertyAddress.mSelector = kAudioDevicePropertyStreamConfiguration;
        propertyAddress.mScope = kAudioDevicePropertyScopeInput;
        status = AudioObjectGetPropertyDataSize(deviceId, &propertyAddress, 0, NULL, &dataSize);
        if (status == noErr) {
            AudioBufferList* bufferList = (AudioBufferList*)malloc(dataSize);
            status = AudioObjectGetPropertyData(deviceId, &propertyAddress, 0, NULL, &dataSize, bufferList);
            if (status == noErr) {
                int channels = 0;
                for (UInt32 b = 0; b < bufferList->mNumberBuffers; ++b) {
                    channels += bufferList->mBuffers[b].mNumberChannels;
                }
                info.channels = channels;
            }
            free(bufferList);
        }
        
        // Get sample rate
        Float64 sampleRate = 0;
        dataSize = sizeof(Float64);
        propertyAddress.mSelector = kAudioDevicePropertyNominalSampleRate;
        status = AudioObjectGetPropertyData(deviceId, &propertyAddress, 0, NULL, &dataSize, &sampleRate);
        if (status == noErr) {
            info.sampleRate = (int)sampleRate;
        }
        
        devices.append(info);
    }
    
    free(deviceIds);
    return devices;
}

// Ring buffer and CoreAudio HAL capture implementation
class AudioCapture::Impl {
public:
    AudioUnit m_audioUnit = nullptr;
    AudioBufferList* m_renderBufferList = nullptr;
    std::vector<char> m_ringBuffer;
    size_t m_ringWrite = 0;
    size_t m_ringRead = 0;
    size_t m_ringUsed = 0;
    std::mutex m_ringMutex;
    static const size_t kRingCapacity = 48000 * 2 * 2 * 2; // 2 sec stereo 16-bit
    int m_sampleRate = 48000;
    int m_channels = 2;
    bool m_running = false;

    ~Impl() {
        stop();
    }

    OSStatus renderInput(AudioUnitRenderActionFlags* ioActionFlags,
                         const AudioTimeStamp* inTimeStamp,
                         UInt32 inBusNumber,
                         UInt32 inNumberFrames) {
        if (!m_audioUnit || !m_renderBufferList) return noErr;
        OSStatus err = AudioUnitRender(m_audioUnit, ioActionFlags, inTimeStamp, inBusNumber, inNumberFrames, m_renderBufferList);
        if (err != noErr) return err;
        UInt32 bytesPerFrame = m_channels * 2; // 16-bit
        UInt32 bytes = inNumberFrames * bytesPerFrame;
        char* src = (char*)m_renderBufferList->mBuffers[0].mData;
        if (!src) return noErr;
        std::lock_guard<std::mutex> lock(m_ringMutex);
        for (UInt32 i = 0; i < bytes; ++i) {
            if (m_ringUsed >= kRingCapacity) break;
            m_ringBuffer[m_ringWrite] = src[i];
            m_ringWrite = (m_ringWrite + 1) % kRingCapacity;
            m_ringUsed++;
        }
        return noErr;
    }

    bool start(const QString& deviceId, int sampleRate, int channels) {
        if (m_running) return true;
        m_sampleRate = sampleRate;
        m_channels = channels;

        AudioDeviceID devId;
        if (deviceId == QStringLiteral("default") || deviceId.isEmpty()) {
            AudioObjectPropertyAddress addr = { kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
            UInt32 size = sizeof(AudioDeviceID);
            OSStatus err = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, &size, &devId);
            if (err != noErr) {
                qWarning() << "AudioCapture: no default input device";
                return false;
            }
        } else {
            bool ok = false;
            devId = static_cast<AudioDeviceID>(deviceId.toUInt(&ok));
            if (!ok) {
                qWarning() << "AudioCapture: invalid device id" << deviceId;
                return false;
            }
        }

        AudioComponentDescription desc = {};
        desc.componentType = kAudioUnitType_Output;
        desc.componentSubType = kAudioUnitSubType_HALOutput;
        desc.componentManufacturer = kAudioUnitManufacturer_Apple;

        AudioComponent comp = AudioComponentFindNext(nullptr, &desc);
        if (!comp) {
            qWarning() << "AudioCapture: HAL output component not found";
            return false;
        }

        OSStatus err = AudioComponentInstanceNew(comp, &m_audioUnit);
        if (err != noErr || !m_audioUnit) {
            qWarning() << "AudioCapture: failed to create unit" << (int)err;
            return false;
        }

        UInt32 enableIO = 1;
        err = AudioUnitSetProperty(m_audioUnit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &enableIO, sizeof(enableIO));
        if (err != noErr) { cleanupUnit(); return false; }
        enableIO = 0;
        err = AudioUnitSetProperty(m_audioUnit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Output, 0, &enableIO, sizeof(enableIO));
        if (err != noErr) { cleanupUnit(); return false; }

        err = AudioUnitSetProperty(m_audioUnit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &devId, sizeof(devId));
        if (err != noErr) { cleanupUnit(); return false; }

        AudioStreamBasicDescription deviceFormat = {};
        UInt32 size = sizeof(deviceFormat);
        err = AudioUnitGetProperty(m_audioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 1, &deviceFormat, &size);
        if (err != noErr) { cleanupUnit(); return false; }

        AudioStreamBasicDescription clientFormat = {};
        clientFormat.mSampleRate = static_cast<Float64>(sampleRate);
        clientFormat.mFormatID = kAudioFormatLinearPCM;
        clientFormat.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
        clientFormat.mBytesPerPacket = static_cast<UInt32>(channels * 2);
        clientFormat.mFramesPerPacket = 1;
        clientFormat.mBytesPerFrame = clientFormat.mBytesPerPacket;
        clientFormat.mChannelsPerFrame = static_cast<UInt32>(channels);
        clientFormat.mBitsPerChannel = 16;

        err = AudioUnitSetProperty(m_audioUnit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &clientFormat, sizeof(clientFormat));
        if (err != noErr) { cleanupUnit(); return false; }

        AURenderCallbackStruct cb = {};
        cb.inputProc = audioCaptureInputCallback;
        cb.inputProcRefCon = this;
        // Element 1 = input element; required for input callback to be invoked (see e.g. SO 51202644)
        err = AudioUnitSetProperty(m_audioUnit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 1, &cb, sizeof(cb));
        if (err != noErr) { cleanupUnit(); return false; }

        m_ringBuffer.resize(kRingCapacity);
        m_ringWrite = m_ringRead = m_ringUsed = 0;

        UInt32 maxFrames = 4096;
        UInt32 bufferSize = maxFrames * static_cast<UInt32>(channels * 2);
        m_renderBufferList = (AudioBufferList*)malloc(offsetof(AudioBufferList, mBuffers[1]));
        m_renderBufferList->mNumberBuffers = 1;
        m_renderBufferList->mBuffers[0].mNumberChannels = static_cast<UInt32>(channels);
        m_renderBufferList->mBuffers[0].mDataByteSize = bufferSize;
        m_renderBufferList->mBuffers[0].mData = malloc(bufferSize);

        err = AudioUnitInitialize(m_audioUnit);
        if (err != noErr) { cleanupUnit(); return false; }

        err = AudioOutputUnitStart(m_audioUnit);
        if (err != noErr) { cleanupUnit(); return false; }

        m_running = true;
        qDebug() << "AudioCapture: CoreAudio started" << deviceId << sampleRate << "Hz" << channels << "ch";
        return true;
    }

    void stop() {
        if (!m_running) return;
        m_running = false;
        if (m_audioUnit) {
            AudioOutputUnitStop(m_audioUnit);
            AudioUnitUninitialize(m_audioUnit);
        }
        cleanupUnit();
        std::lock_guard<std::mutex> lock(m_ringMutex);
        m_ringUsed = 0;
        m_ringRead = m_ringWrite = 0;
    }

    void cleanupUnit() {
        if (m_renderBufferList) {
            if (m_renderBufferList->mBuffers[0].mData) {
                free(m_renderBufferList->mBuffers[0].mData);
                m_renderBufferList->mBuffers[0].mData = nullptr;
            }
            free(m_renderBufferList);
            m_renderBufferList = nullptr;
        }
        if (m_audioUnit) {
            AudioComponentInstanceDispose(m_audioUnit);
            m_audioUnit = nullptr;
        }
    }

    QByteArray captureSamples(int sampleCount, int channels) {
        int wantBytes = sampleCount * channels * 2;
        QByteArray out(wantBytes, 0);
        std::lock_guard<std::mutex> lock(m_ringMutex);
        if (m_ringUsed < static_cast<size_t>(wantBytes)) {
            return out;
        }
        char* dst = out.data();
        for (int i = 0; i < wantBytes; ++i) {
            dst[i] = m_ringBuffer[m_ringRead];
            m_ringRead = (m_ringRead + 1) % kRingCapacity;
            m_ringUsed--;
        }
        return out;
    }
};

// Friend callback: must be defined after Impl so impl->renderInput() is visible
OSStatus audioCaptureInputCallback(void* inRefCon,
                                   AudioUnitRenderActionFlags* ioActionFlags,
                                   const AudioTimeStamp* inTimeStamp,
                                   UInt32 inBusNumber,
                                   UInt32 inNumberFrames,
                                   AudioBufferList* ioData) {
    (void)ioData;
    AudioCapture::Impl* impl = static_cast<AudioCapture::Impl*>(inRefCon);
    if (!impl) return noErr;
    return impl->renderInput(ioActionFlags, inTimeStamp, inBusNumber, inNumberFrames);
}

AudioCapture::AudioCapture(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
}

AudioCapture::~AudioCapture() {
    stop();
}

void AudioCapture::addFilter(std::shared_ptr<AudioFilter> filter) {
    m_filters.push_back(filter);
}

void AudioCapture::clearFilters() {
    m_filters.clear();
}

void AudioCapture::processFilters(int16_t* samples, int sampleCount) {
    for (auto& filter : m_filters) {
        if (filter && filter->isEnabled()) {
            filter->process(samples, sampleCount, m_channels, m_sampleRate);
        }
    }
}

bool AudioCapture::start(const QString& deviceId, int sampleRate, int channels) {
    if (m_isCapturing) {
        return false;
    }
    
    m_currentDevice = deviceId;
    m_sampleRate = sampleRate;
    m_channels = channels;

    if (!m_impl->start(deviceId, sampleRate, channels)) {
        emit error("Failed to start audio capture");
        return false;
    }
    m_isCapturing = true;
    
    const int chunkMs = 10;
    const int samplesPerChunk = (sampleRate * chunkMs) / 1000;
    if (samplesPerChunk <= 0) {
        m_impl->stop();
        m_isCapturing = false;
        return false;
    }

    if (m_captureTimer) {
        m_captureTimer->stop();
        m_captureTimer->deleteLater();
    }
    m_captureTimer = new QTimer(this);
    connect(m_captureTimer, &QTimer::timeout, this, [this, samplesPerChunk]() {
        if (!m_isCapturing) return;
        QByteArray data = m_impl->captureSamples(samplesPerChunk, m_channels);
        int16_t* samples = reinterpret_cast<int16_t*>(data.data());
        
        processFilters(samples, samplesPerChunk);
        
        float peak = 0.0f;
        int totalSamples = samplesPerChunk * m_channels;
        float volMultiplier = m_muted ? 0.0f : (m_volume / 100.0f);
        
        for (int i = 0; i < totalSamples; ++i) {
            float val = std::abs(samples[i]) / 32768.0f;
            if (val > peak) peak = val;
            samples[i] = static_cast<int16_t>(samples[i] * volMultiplier);
        }
        
        emit levelReady(peak);
        emit audioReady(data, samplesPerChunk);
    });
    m_captureTimer->start(chunkMs);
    
    return true;
}

void AudioCapture::stop() {
    if (!m_isCapturing) {
        return;
    }
    
    m_isCapturing = false;
    if (m_captureTimer) {
        m_captureTimer->stop();
        m_captureTimer->deleteLater();
        m_captureTimer = nullptr;
    }
    m_impl->stop();
}

void AudioCapture::pushAudioData(const QByteArray& data, int sampleCount) {
    if (data.isEmpty()) return;
    
    QByteArray processedData = data;
    int16_t* samples = reinterpret_cast<int16_t*>(processedData.data());
    
    processFilters(samples, sampleCount);
    
    float peak = 0.0f;
    int totalSamples = sampleCount * m_channels;
    float volMultiplier = m_muted ? 0.0f : (m_volume / 100.0f);
    
    for (int i = 0; i < totalSamples; ++i) {
        float val = std::abs(samples[i]) / 32768.0f;
        if (val > peak) peak = val;
        samples[i] = static_cast<int16_t>(samples[i] * volMultiplier);
    }
    
    emit levelReady(peak);
    emit audioReady(processedData, sampleCount);
}

} // namespace Core
