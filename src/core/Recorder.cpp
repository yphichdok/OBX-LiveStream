#include "Recorder.h"
#include "VideoEncoderConfig.h"
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <limits>
#include <vector>
#include <algorithm>

namespace Core {

Recorder::Recorder(QObject* parent)
    : QObject(parent)
{
    // Initialize FFmpeg (only needed once)
    static bool ffmpegInitialized = false;
    if (!ffmpegInitialized) {
        qDebug() << "FFmpeg version:" << av_version_info();
        av_log_set_level(AV_LOG_WARNING);
        ffmpegInitialized = true;
    }
}

Recorder::~Recorder() {
    if (m_isRecording) {
        stop();
    }
    cleanup();
}

bool Recorder::start(const Settings& settings) {
    if (m_isRecording) {
        qWarning() << "Recorder: already recording";
        return false;
    }
    
    m_settings = settings;
    // ProRes requires .mov container
    if (m_settings.codec == Codec::PRORES_422 && m_settings.outputPath.endsWith(".mp4", Qt::CaseInsensitive)) {
        m_settings.outputPath.chop(4);
        m_settings.outputPath += ".mov";
    }
    
    // Validate settings
    if (m_settings.outputPath.isEmpty()) {
        emit error("Output path is empty");
        return false;
    }
    if (m_settings.width <= 0 || m_settings.height <= 0) {
        qWarning() << "Recorder: invalid resolution" << m_settings.width << "x" << m_settings.height << ", using 1920x1080";
        m_settings.width = 1920;
        m_settings.height = 1080;
    }
    
    // Create output directory if needed
    QFileInfo fileInfo(m_settings.outputPath);
    QDir dir = fileInfo.dir(); 
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    // If existing path is a directory, append filename
    if (fileInfo.isDir()) {
        QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
        QString filename = QString("recording_%1.mp4").arg(timestamp);
        m_settings.outputPath = QDir(m_settings.outputPath).filePath(filename);
    }
    
    qDebug() << "Recorder: starting...";
    qDebug() << "  Output:" << m_settings.outputPath;
    qDebug() << "  Video:" << m_settings.width << "x" << m_settings.height 
             << "@" << m_settings.fps << "fps";
    qDebug() << "  Codec:" << static_cast<int>(m_settings.codec);
    qDebug() << "  Video bitrate:" << m_settings.videoBitrate;
    qDebug() << "  Audio:" << m_settings.audioSampleRate << "Hz"
             << m_settings.audioChannels << "ch";
    
    // Initialize FFmpeg
    if (!initFFmpeg()) {
        emit error("Failed to initialize FFmpeg");
        return false;
    }
    
    m_isRecording = true;
    m_startTime = QDateTime::currentMSecsSinceEpoch();
    m_recordClock.start();
    m_duration = 0;
    m_videoFrameCount = 0;
    m_submittedFrameCount = 0;
    m_audioSampleCount = 0;
    m_lastDurationEmitMs = -1;
    
    // Reset timestamp normalization (single origin for A/V sync)
    m_firstVideoPts = -1;
    m_firstAudioPts = -1;
    m_firstPts = -1;
    
    // Start encoding thread
    m_stopThread = false;
    m_encodingThread = std::thread(&Recorder::processEncoding, this);
    
    emit started();
    
    qDebug() << "Recorder: started successfully";
    
    return true;
}

void Recorder::startAsync(const Settings& settings) {
    if (m_isRecording || m_starting) {
        qWarning() << "Recorder: already recording or start in progress";
        return;
    }
    m_settings = settings;
    if (m_settings.codec == Codec::PRORES_422 && m_settings.outputPath.endsWith(".mp4", Qt::CaseInsensitive)) {
        m_settings.outputPath.chop(4);
        m_settings.outputPath += ".mov";
    }
    if (m_settings.outputPath.isEmpty()) {
        emit error("Output path is empty");
        return;
    }
    if (m_settings.width <= 0 || m_settings.height <= 0) {
        m_settings.width = m_settings.width <= 0 ? 1920 : m_settings.width;
        m_settings.height = m_settings.height <= 0 ? 1080 : m_settings.height;
    }
    QFileInfo fileInfo(m_settings.outputPath);
    QDir dir = fileInfo.dir();
    if (!dir.exists()) dir.mkpath(".");
    if (fileInfo.isDir()) {
        QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss");
        m_settings.outputPath = QDir(m_settings.outputPath).filePath(QString("recording_%1.mp4").arg(timestamp));
    }

    m_isRecording = true;
    m_starting = true;
    m_initComplete.store(false, std::memory_order_release);
    m_recordClock.start();
    m_firstVideoPts = m_firstAudioPts = m_firstPts = -1;

    std::thread initThread([this]() {
        if (!initFFmpeg()) {
            cleanup();
            m_isRecording = false;
            m_starting = false;
            m_initComplete.store(false, std::memory_order_release);
            emit error("Failed to initialize FFmpeg");
            return;
        }
        m_startTime = QDateTime::currentMSecsSinceEpoch();
        m_duration = 0;
        m_videoFrameCount = 0;
        m_submittedFrameCount = 0;
        m_audioSampleCount = 0;
        m_lastDurationEmitMs = -1;
        m_firstVideoPts = -1;
        m_firstAudioPts = -1;
        m_firstPts = -1;

        flushPreRollToQueues();

        if (!m_isRecording || !m_starting) {
            cleanup();
            m_starting = false;
            m_initComplete.store(false, std::memory_order_release);
            return;
        }
        m_stopThread = false;
        m_encodingThread = std::thread(&Recorder::processEncoding, this);
        // Signal init complete only after codec contexts are fully written (synchronizes with addVideoFrame/addAudioData)
        m_initComplete.store(true, std::memory_order_release);
        m_starting = false;
        emit started();
        qDebug() << "Recorder: started successfully (async)";
    });
    initThread.detach();
}

void Recorder::stop() {
    if (!m_isRecording) {
        return;
    }
    
    qDebug() << "Recorder: stopping...";
    
    m_isRecording = false;
    m_starting = false;
    
    // Signal thread to stop
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        m_stopThread = true;
    }
    m_queueCond.notify_one();
    
    // Wait for thread to finish
    if (m_encodingThread.joinable()) {
        m_encodingThread.join();
    }
    
    // Flush any encoder-delayed packets and remaining audio tail before trailer.
    if (m_formatCtx) {
        auto writeAllPackets = [this](AVCodecContext* codecCtx, AVStream* stream) {
            if (!codecCtx || !stream) return;
            AVPacket* pkt = av_packet_alloc();
            if (!pkt) return;
            while (avcodec_receive_packet(codecCtx, pkt) >= 0) {
                av_packet_rescale_ts(pkt, codecCtx->time_base, stream->time_base);
                pkt->stream_index = stream->index;
                std::lock_guard<std::mutex> writeLock(m_writeMutex);
                av_interleaved_write_frame(m_formatCtx, pkt);
                av_packet_unref(pkt);
            }
            av_packet_free(&pkt);
        };

        // Drain partial audio left in FIFO by padding to full frame size.
        if (m_audioCodecCtx && m_audioFifo && m_audioFrame) {
            int frameSize = m_audioCodecCtx->frame_size;
            if (frameSize <= 0) frameSize = 1024;

            while (av_audio_fifo_size(m_audioFifo) > 0) {
                const int available = av_audio_fifo_size(m_audioFifo);
                const int toRead = std::min(available, frameSize);
                m_audioFrame->nb_samples = frameSize;
                if (av_frame_get_buffer(m_audioFrame, 0) < 0) {
                    break;
                }

                av_audio_fifo_read(m_audioFifo, reinterpret_cast<void**>(m_audioFrame->data), toRead);
                if (toRead < frameSize) {
                    av_samples_set_silence(
                        m_audioFrame->data,
                        toRead,
                        frameSize - toRead,
                        m_settings.audioChannels,
                        AV_SAMPLE_FMT_FLTP
                    );
                }

                m_audioFrame->pts = m_audioSampleCount;
                m_audioSampleCount += frameSize;

                if (avcodec_send_frame(m_audioCodecCtx, m_audioFrame) < 0) {
                    av_frame_unref(m_audioFrame);
                    break;
                }
                av_frame_unref(m_audioFrame);
                writeAllPackets(m_audioCodecCtx, m_audioStream);
            }
        }

        // Flush delayed packets from both encoders.
        if (m_videoCodecCtx) {
            avcodec_send_frame(m_videoCodecCtx, nullptr);
            writeAllPackets(m_videoCodecCtx, m_videoStream);
        }
        if (m_audioCodecCtx) {
            avcodec_send_frame(m_audioCodecCtx, nullptr);
            writeAllPackets(m_audioCodecCtx, m_audioStream);
        }

        av_write_trailer(m_formatCtx);
        avio_closep(&m_formatCtx->pb);
    }
    
    cleanup();
    
    qDebug() << "Recorder: stopped";
    qDebug() << "  Frames:" << m_videoFrameCount;
    qDebug() << "  Duration:" << m_duration << "ms";
    emitDurationIfNeeded(m_duration);
    emit stopped();
}

void Recorder::addVideoFrame(const QImage& frame, qint64 timestamp) {
    if (!m_isRecording) return;
    if (frame.isNull() || frame.width() <= 0 || frame.height() <= 0) return;

    qint64 pts = (timestamp >= 0) ? timestamp : (m_recordClock.isValid() ? m_recordClock.elapsed() : 0);
    VideoFrame vFrame;
    vFrame.image = frame.copy();
    vFrame.pts = pts;

    if (m_starting && !m_initComplete.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(m_preRollMutex);
        if (m_preRollVideo.size() < kMaxPreRollVideoFrames) {
            m_preRollVideo.push(vFrame);
        }
        return;
    }

    if (m_firstVideoPts < 0) m_firstVideoPts = pts;
    updateFirstPts();
    pts -= (m_firstPts >= 0 ? m_firstPts : 0);
    if (pts < 0) pts = 0;
    vFrame.pts = pts;

    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        if (m_videoQueue.size() > 60) {
            qWarning() << "Recorder: Dropping new video frame, encoder too slow";
            return;
        }
        m_videoQueue.push(vFrame);
        m_submittedFrameCount++;
    }
    m_queueCond.notify_one();
    m_duration = m_recordClock.isValid() ? m_recordClock.elapsed() : 0;
    emitDurationIfNeeded(m_duration);
}

void Recorder::addAudioData(const QByteArray& data, int samples, qint64 timestamp) {
    if (!m_isRecording || data.isEmpty()) return;

    qint64 pts = (timestamp >= 0) ? timestamp : (m_recordClock.isValid() ? m_recordClock.elapsed() : -1);
    AudioFrame aFrame;
    aFrame.data = data;
    aFrame.samples = samples;
    aFrame.pts = pts;

    if (m_starting && !m_initComplete.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lock(m_preRollMutex);
        if (m_preRollAudio.size() < kMaxPreRollAudioChunks) {
            m_preRollAudio.push(aFrame);
        }
        return;
    }
    if (!m_audioCodecCtx) return;

    if (m_firstAudioPts < 0) m_firstAudioPts = pts;
    updateFirstPts();
    pts -= (m_firstPts >= 0 ? m_firstPts : 0);
    if (pts < 0) pts = 0;
    aFrame.pts = pts;

    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        if (m_audioQueue.size() > 200) m_audioQueue.pop();
        m_audioQueue.push(aFrame);
    }
    m_queueCond.notify_one();
    if (m_recordClock.isValid()) {
        m_duration = m_recordClock.elapsed();
        emitDurationIfNeeded(m_duration);
    }
}

void Recorder::addRawAudio(const QByteArray& data, int samples, int sampleRate, int channels, qint64 timestamp) {
    if (!m_isRecording || data.isEmpty() || samples <= 0 || sampleRate <= 0 || channels <= 0) return;

    const int kTargetRate = 48000;
    const int kTargetCh = 2;
    const int bytesPerFrame = channels * sizeof(int16_t);
    if (data.size() < static_cast<int>(samples * bytesPerFrame)) return;

    if (sampleRate == kTargetRate && channels == kTargetCh) {
        addAudioData(data, samples, timestamp);
        return;
    }

    if (m_swrRaw == nullptr || m_rawInRate != sampleRate || m_rawChannels != channels) {
        if (m_swrRaw) swr_free(&m_swrRaw);
        m_swrRaw = nullptr;
        AVChannelLayout outLayout, inLayout;
        av_channel_layout_from_mask(&outLayout, AV_CH_LAYOUT_STEREO);
        av_channel_layout_from_mask(&inLayout, channels == 2 ? AV_CH_LAYOUT_STEREO : AV_CH_LAYOUT_MONO);
        int ret = swr_alloc_set_opts2(&m_swrRaw,
                                      &outLayout, AV_SAMPLE_FMT_S16, kTargetRate,
                                      &inLayout,  AV_SAMPLE_FMT_S16, sampleRate,
                                      0, nullptr);
        av_channel_layout_uninit(&outLayout);
        av_channel_layout_uninit(&inLayout);
        if (ret < 0 || !m_swrRaw || swr_init(m_swrRaw) < 0) {
            if (m_swrRaw) { swr_free(&m_swrRaw); m_swrRaw = nullptr; }
            qWarning() << "Recorder: could not init raw audio resampler" << sampleRate << "ch" << channels;
            return;
        }
        m_rawInRate = sampleRate;
        m_rawChannels = channels;
    }

    int outSamples = swr_get_out_samples(m_swrRaw, samples);
    if (outSamples <= 0) return;

    QByteArray out(outSamples * kTargetCh * sizeof(int16_t), 0);
    const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
    uint8_t* outPtr[] = { reinterpret_cast<uint8_t*>(out.data()) };
    int converted = swr_convert(m_swrRaw, outPtr, outSamples, in, samples);
    if (converted <= 0) return;
    out.resize(converted * kTargetCh * sizeof(int16_t));
    addAudioData(out, converted, timestamp);
}

void Recorder::emitDurationIfNeeded(qint64 durationMs) {
    if (m_lastDurationEmitMs < 0 || durationMs - m_lastDurationEmitMs >= 250) {
        m_lastDurationEmitMs = durationMs;
        emit durationChanged(durationMs);
    }
}

void Recorder::updateFirstPts() {
    qint64 v = m_firstVideoPts >= 0 ? m_firstVideoPts : (std::numeric_limits<qint64>::max)();
    qint64 a = m_firstAudioPts >= 0 ? m_firstAudioPts : (std::numeric_limits<qint64>::max)();
    if (v < (std::numeric_limits<qint64>::max)() || a < (std::numeric_limits<qint64>::max)())
        m_firstPts = (v <= a) ? v : a;
}

void Recorder::flushPreRollToQueues() {
    std::vector<VideoFrame> videoFrames;
    std::vector<AudioFrame> audioFrames;
    {
        std::lock_guard<std::mutex> lock(m_preRollMutex);
        while (!m_preRollVideo.empty()) {
            videoFrames.push_back(std::move(m_preRollVideo.front()));
            m_preRollVideo.pop();
        }
        while (!m_preRollAudio.empty()) {
            audioFrames.push_back(std::move(m_preRollAudio.front()));
            m_preRollAudio.pop();
        }
    }

    // Ensure file has an audio track even if no pre-roll audio arrived (e.g. mixer not ticked yet)
    const int kSilenceChunksFor2Sec = 200;
    if (audioFrames.empty()) {
        const int samplesPerChunk = 480;
        const int bytesPerChunk = samplesPerChunk * 2 * 2;
        for (int i = 0; i < kSilenceChunksFor2Sec; ++i) {
            AudioFrame af;
            af.data = QByteArray(bytesPerChunk, 0);  // each frame gets its own buffer (avoids shared COW → empty after first move)
            af.samples = samplesPerChunk;
            af.pts = i * 10;
            audioFrames.push_back(std::move(af));
        }
        qDebug() << "Recorder: no pre-roll audio; injected 2s silence so file has audio track";
    }

    qint64 minVideoPts = std::numeric_limits<qint64>::max();
    qint64 minAudioPts = std::numeric_limits<qint64>::max();
    for (const auto& f : videoFrames) { if (f.pts >= 0 && f.pts < minVideoPts) minVideoPts = f.pts; }
    for (const auto& f : audioFrames) { if (f.pts >= 0 && f.pts < minAudioPts) minAudioPts = f.pts; }
    if (minVideoPts == std::numeric_limits<qint64>::max()) minVideoPts = -1;
    if (minAudioPts == std::numeric_limits<qint64>::max()) minAudioPts = -1;
    qint64 base = -1;
    if (minVideoPts >= 0 && minAudioPts >= 0) base = (minVideoPts <= minAudioPts) ? minVideoPts : minAudioPts;
    else if (minVideoPts >= 0) base = minVideoPts;
    else if (minAudioPts >= 0) base = minAudioPts;
    if (base < 0) base = 0;
    if (m_firstPts < 0) m_firstPts = base;
    if (m_firstVideoPts < 0 && minVideoPts >= 0) m_firstVideoPts = minVideoPts;
    if (m_firstAudioPts < 0 && minAudioPts >= 0) m_firstAudioPts = minAudioPts;
    updateFirstPts();

    std::lock_guard<std::mutex> lock(m_queueMutex);
    for (auto& f : videoFrames) {
        qint64 pts = f.pts - base;
        if (pts < 0) pts = 0;
        f.pts = pts;
        m_videoQueue.push(std::move(f));
        m_submittedFrameCount++;
    }
    for (auto& f : audioFrames) {
        qint64 pts = f.pts - base;
        if (pts < 0) pts = 0;
        f.pts = pts;
        m_audioQueue.push(std::move(f));
    }
    m_queueCond.notify_all();
    if (!videoFrames.empty() || !audioFrames.empty()) {
        qDebug() << "Recorder: flushed pre-roll:" << videoFrames.size() << "video," << audioFrames.size() << "audio";
    }
}

void Recorder::processEncoding() {
    qDebug() << "Recorder: Encoding thread started";
    
    while (true) {
        VideoFrame vFrame;
        AudioFrame aFrame;
        bool hasVideo = false;
        bool hasAudio = false;
        
        {
            std::unique_lock<std::mutex> lock(m_queueMutex);
            m_queueCond.wait(lock, [this] {
                return !m_videoQueue.empty() || !m_audioQueue.empty() || m_stopThread;
            });
            
            if (m_stopThread && m_videoQueue.empty() && m_audioQueue.empty()) {
                break;
            }
            
            // Process in PTS order for proper A/V interleaving and sync
            if (!m_videoQueue.empty() && !m_audioQueue.empty()) {
                qint64 vPts = m_videoQueue.front().pts;
                qint64 aPts = m_audioQueue.front().pts;
                if (vPts <= aPts) {
                    vFrame = m_videoQueue.front();
                    m_videoQueue.pop();
                    hasVideo = true;
                } else {
                    aFrame = m_audioQueue.front();
                    m_audioQueue.pop();
                    hasAudio = true;
                }
            } else if (!m_videoQueue.empty()) {
                vFrame = m_videoQueue.front();
                m_videoQueue.pop();
                hasVideo = true;
            } else if (!m_audioQueue.empty()) {
                aFrame = m_audioQueue.front();
                m_audioQueue.pop();
                hasAudio = true;
            }
        }
        
        if (hasVideo && m_videoCodecCtx) {
            encodeVideoFrame(vFrame.image, vFrame.pts);
        }
        
        if (hasAudio && m_audioCodecCtx) {
            encodeAudioSamples(aFrame.data, aFrame.samples, aFrame.pts);
        }
    }
    
    qDebug() << "Recorder: Encoding thread stopped";
}

qint64 Recorder::fileSize() const {
    if (m_settings.outputPath.isEmpty()) {
        return 0;
    }
    
    QFileInfo fileInfo(m_settings.outputPath);
    return fileInfo.exists() ? fileInfo.size() : 0;
}

bool Recorder::initFFmpeg() {
    int ret;
    
    // Allocate output format context
    // Allocate output format context
    QByteArray filenameBytes = m_settings.outputPath.toUtf8();
    const char* filename = filenameBytes.constData();
    ret = avformat_alloc_output_context2(&m_formatCtx, nullptr, nullptr, filename);
    if (ret < 0 || !m_formatCtx) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Could not create output context:" << errbuf;
        return false;
    }
    
    // Initialize video encoder
    if (!initVideoEncoder()) {
        return false;
    }
    
    // Initialize audio encoder
    if (!initAudioEncoder()) {
        return false;
    }
    
    // Open output file
    if (!(m_formatCtx->oformat->flags & AVFMT_NOFILE)) {
        ret = avio_open(&m_formatCtx->pb, filename, AVIO_FLAG_WRITE);
        if (ret < 0) {
            char errbuf[256];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "Could not open output file:" << filename << "-" << errbuf;
            emit error(QString("Could not open file %1: %2").arg(filename, errbuf));
            return false;
        }
    }
    
    // Write header (faststart disabled — can corrupt file during live recording)
    ret = avformat_write_header(m_formatCtx, nullptr);
    if (ret < 0) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Error writing header:" << errbuf;
        emit error(QString("Error writing file header: %1").arg(errbuf));
        return false;
    }
    
    return true;
}

bool Recorder::initVideoEncoder() {
    int ret;
    const AVCodec* codec = nullptr;

    // Step 4: Hardware-first encoder selection with fallback chain
    switch (m_settings.codec) {
        case Codec::H264:
            codec = VideoEncoderConfig::findBestEncoder(VideoEncoderConfig::Codec::H264);
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_H264);
            break;
        case Codec::H265:
            codec = VideoEncoderConfig::findBestEncoder(VideoEncoderConfig::Codec::H265);
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_HEVC);
            break;
        case Codec::AV1:
            codec = VideoEncoderConfig::findBestEncoder(VideoEncoderConfig::Codec::AV1);
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_AV1);
            break;
        case Codec::H264_VIDEOTOOLBOX:
            codec = avcodec_find_encoder_by_name("h264_videotoolbox");
            break;
        case Codec::H265_VIDEOTOOLBOX:
            codec = avcodec_find_encoder_by_name("hevc_videotoolbox");
            break;
        case Codec::H264_SOFTWARE:
            codec = avcodec_find_encoder_by_name("libx264");
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_H264);
            break;
        case Codec::H265_SOFTWARE:
            codec = avcodec_find_encoder_by_name("libx265");
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_HEVC);
            break;
        case Codec::AV1_SVT:
            codec = avcodec_find_encoder_by_name("libsvtav1");
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_AV1);
            break;
        case Codec::PRORES_422:
            codec = VideoEncoderConfig::findBestEncoder(VideoEncoderConfig::Codec::ProRes422);
            if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_PRORES);
            break;
    }
    
    if (!codec) {
        qWarning() << "Video codec not found";
        return false;
    }
    
    // Create video stream
    m_videoStream = avformat_new_stream(m_formatCtx, nullptr);
    if (!m_videoStream) {
        qWarning() << "Could not create video stream";
        return false;
    }
    
    m_videoStream->id = m_formatCtx->nb_streams - 1;
    
    // Allocate codec context
    m_videoCodecCtx = avcodec_alloc_context3(codec);
    if (!m_videoCodecCtx) {
        qWarning() << "Could not allocate video codec context";
        return false;
    }
    
    // Set codec parameters
    m_videoCodecCtx->codec_id = codec->id;
    m_videoCodecCtx->bit_rate = m_settings.videoBitrate;
    // H.264/HEVC require even dimensions
    m_videoCodecCtx->width = m_settings.width & ~1;
    m_videoCodecCtx->height = m_settings.height & ~1;
    // Use millisecond precision for VFR support (1/1000) instead of 1/fps
    // This fixes speedup/jitter issues when frames don't arrive exactly at 1/30s intervals
    m_videoCodecCtx->time_base = AVRational{1, 1000};
    m_videoCodecCtx->framerate = AVRational{m_settings.fps, 1};
    // Keyframe every 2 seconds
    m_videoCodecCtx->gop_size = m_settings.fps * 2;
    
    // No B-frames for recording: eliminates encoder delay so first frame decodes immediately
    // (fixes "freeze at start then speed" playback; compression tradeoff is minor)
    m_videoCodecCtx->max_b_frames = 0;
    
    // ProRes requires 10-bit YUV422; others use YUV420P
    const bool isProRes = (m_settings.codec == Codec::PRORES_422) || (codec && strstr(codec->name, "prores"));
    if (isProRes) {
        m_videoCodecCtx->pix_fmt = AV_PIX_FMT_YUV422P10LE;
    } else {
        m_videoCodecCtx->pix_fmt = AV_PIX_FMT_YUV420P;
    }
    
    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_videoCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    // Keep stream and codec timebase consistent.
    m_videoStream->time_base = m_videoCodecCtx->time_base;
    // Explicit frame rate for correct playback (prevents "video plays fast" issues)
    m_videoStream->avg_frame_rate = AVRational{m_settings.fps, 1};
    m_videoStream->r_frame_rate = AVRational{m_settings.fps, 1};
    
    // Open video codec with encoder-specific options (hardware vs software)
    const bool isVT = codec && (strcmp(codec->name, "h264_videotoolbox") == 0 ||
                                 strcmp(codec->name, "hevc_videotoolbox") == 0 ||
                                 strcmp(codec->name, "av1_videotoolbox") == 0);
    const bool isLibx264 = codec && strcmp(codec->name, "libx264") == 0;
    const bool isLibx265 = codec && strcmp(codec->name, "libx265") == 0;
    const bool isSvtAv1 = codec && (strcmp(codec->name, "libsvtav1") == 0 || strcmp(codec->name, "libaom-av1") == 0);

    AVDictionary* options = nullptr;
    if (isVT) {
        // macOS VideoToolbox:
        // - disable "realtime" to allow B-frames and higher quality analysis
        // - "profile" high for H.264
        av_dict_set(&options, "profile", "high", 0);
        
        // Target a higher average bitrate for recording
        QByteArray bitrateStr = QByteArray::number(m_settings.videoBitrate);
        av_dict_set(&options, "average_bitrate", bitrateStr.constData(), 0);
        
        // Allow the encoder to exceed bitrate slightly for complex scenes (if supported by prop)
    } else if (isLibx264) {
        // x264: Use "medium" or "slow" for recording (better than "veryfast")
        // Remove "zerolatency" to allow B-frames
        av_dict_set(&options, "preset", "medium", 0);
        av_dict_set(&options, "profile", "high", 0);
        av_dict_set(&options, "crf", "18", 0); // Use CRF if bitrate mode allows, but we set bit_rate too
    } else if (isLibx265) {
        // x265: "medium" is a good balance
        av_dict_set(&options, "preset", "medium", 0);
        av_dict_set(&options, "profile", "main", 0);
    } else if (isSvtAv1) {
        // SVT-AV1: Preset 6 is good for real-time/live, 4 is better for offline but might be too slow for 4K live
        av_dict_set(&options, "preset", "6", 0);
        av_dict_set(&options, "tune", "0", 0);
    } else if (m_settings.codec == Codec::PRORES_422) {
        av_dict_set(&options, "profile", "3", 0);
    }
    
    ret = avcodec_open2(m_videoCodecCtx, codec, &options);
    av_dict_free(&options);
    if (ret < 0) {
        const AVCodec* fallback = nullptr;
        if (m_settings.codec == Codec::H264 || m_settings.codec == Codec::H264_VIDEOTOOLBOX) {
            if (strcmp(codec->name, "h264_videotoolbox") == 0) {
                fallback = avcodec_find_encoder_by_name("libx264");
                if (!fallback) fallback = avcodec_find_encoder(AV_CODEC_ID_H264);
            }
        } else if (m_settings.codec == Codec::H265 || m_settings.codec == Codec::H265_VIDEOTOOLBOX) {
            if (strcmp(codec->name, "hevc_videotoolbox") == 0) {
                fallback = avcodec_find_encoder_by_name("libx265");
                if (!fallback) fallback = avcodec_find_encoder(AV_CODEC_ID_HEVC);
            }
        } else if (m_settings.codec == Codec::AV1) {
            if (strcmp(codec->name, "av1_videotoolbox") == 0) {
                fallback = avcodec_find_encoder_by_name("libsvtav1");
                if (!fallback) fallback = avcodec_find_encoder(AV_CODEC_ID_AV1);
            }
        }
        if (fallback) {
            char errbuf[256];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "Hardware encoder failed (" << errbuf << "), falling back to" << fallback->name;
            avcodec_free_context(&m_videoCodecCtx);
            codec = fallback;
            m_videoCodecCtx = avcodec_alloc_context3(codec);
            if (m_videoCodecCtx) {
                m_videoCodecCtx->codec_id = codec->id;
                m_videoCodecCtx->bit_rate = m_settings.videoBitrate;
                m_videoCodecCtx->width = m_settings.width & ~1;
                m_videoCodecCtx->height = m_settings.height & ~1;
                // Match main encoder: millisecond precision for VFR (avoids speedup/jitter on fallback)
                m_videoCodecCtx->time_base = AVRational{1, 1000};
                m_videoCodecCtx->framerate = AVRational{m_settings.fps, 1};
                m_videoCodecCtx->gop_size = m_settings.fps * 2;
                m_videoCodecCtx->max_b_frames = 0;  // No B-frames: immediate decode
                m_videoCodecCtx->pix_fmt = AV_PIX_FMT_YUV420P;
                if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER)
                    m_videoCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
                m_videoStream->time_base = m_videoCodecCtx->time_base;
                m_videoStream->avg_frame_rate = AVRational{m_settings.fps, 1};
                m_videoStream->r_frame_rate = AVRational{m_settings.fps, 1};
                AVDictionary* opts2 = nullptr;
                if (strcmp(fallback->name, "libx264") == 0) {
                    av_dict_set(&opts2, "preset", "medium", 0);
                    av_dict_set(&opts2, "profile", "high", 0);
                } else if (strcmp(fallback->name, "libx265") == 0) {
                    av_dict_set(&opts2, "preset", "medium", 0);
                } else if (strcmp(fallback->name, "libsvtav1") == 0 || strcmp(fallback->name, "libaom-av1") == 0) {
                    av_dict_set(&opts2, "preset", "6", 0);
                }
                ret = avcodec_open2(m_videoCodecCtx, codec, &opts2);
                av_dict_free(&opts2);
            }
        }
        if (ret < 0) {
            char errbuf[256];
            av_strerror(ret, errbuf, sizeof(errbuf));
            QString encoderName = (codec ? codec->name : "?");
            qWarning() << "Could not open video codec:" << encoderName << "-" << errbuf;
            emit error(QString("Failed to open video encoder (%1): %2").arg(encoderName, errbuf));
            return false;
        }
    }
    
    // Copy parameters to stream
    if (avcodec_parameters_from_context(m_videoStream->codecpar, m_videoCodecCtx) < 0) {
        qWarning() << "Could not copy video codec parameters";
        return false;
    }

    qDebug() << "Video encoder initialized:" << m_videoCodecCtx->codec->name;
    
    return true;
}

bool Recorder::initAudioEncoder() {
    int ret;
    // Find encoder
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!codec) {
        qWarning() << "Audio codec not found";
        return false;
    }
    
    // Create audio stream
    m_audioStream = avformat_new_stream(m_formatCtx, nullptr);
    if (!m_audioStream) {
        qWarning() << "Could not create audio stream";
        return false;
    }
    
    m_audioStream->id = m_formatCtx->nb_streams - 1;
    
    // Allocate codec context
    m_audioCodecCtx = avcodec_alloc_context3(codec);
    if (!m_audioCodecCtx) {
        qWarning() << "Could not allocate audio codec context";
        return false;
    }
    
    // Set codec parameters
    m_audioCodecCtx->codec_id = codec->id;
    m_audioCodecCtx->bit_rate = m_settings.audioBitrate;
    m_audioCodecCtx->sample_rate = m_settings.audioSampleRate;
    
    // Set channel layout (avoid ternary with brace-init macros)
    if (m_settings.audioChannels == 2) {
        m_audioCodecCtx->ch_layout = AV_CHANNEL_LAYOUT_STEREO;
    } else {
        m_audioCodecCtx->ch_layout = AV_CHANNEL_LAYOUT_MONO;
    }
    
    m_audioCodecCtx->sample_fmt = AV_SAMPLE_FMT_FLTP;
    // Ensure deterministic audio PTS domain for AAC packet timestamping.
    m_audioCodecCtx->time_base = AVRational{1, m_audioCodecCtx->sample_rate};
    
    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_audioCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    // Keep stream and codec timebase consistent.
    m_audioStream->time_base = m_audioCodecCtx->time_base;
    
    // Open audio codec
    ret = avcodec_open2(m_audioCodecCtx, codec, nullptr);
    if (ret < 0) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Could not open audio codec:" << errbuf;
        emit error(QString("Failed to open audio encoder: %1").arg(errbuf));
        return false;
    }

    // Copy parameters to stream
    if (avcodec_parameters_from_context(m_audioStream->codecpar, m_audioCodecCtx) < 0) {
        qWarning() << "Could not copy audio codec parameters";
        return false;
    }

    // Resampler: input is S16 interleaved from AudioMixer (fixed 48kHz stereo), encoder expects FLTP
    // Always treat incoming mix as 48kHz stereo, then convert to recorder output settings.
    const int inRate = 48000;
    AVChannelLayout out_layout;
    AVChannelLayout in_layout;
    if (m_settings.audioChannels == 2) {
        out_layout = AV_CHANNEL_LAYOUT_STEREO;
    } else {
        out_layout = AV_CHANNEL_LAYOUT_MONO;
    }
    in_layout = AV_CHANNEL_LAYOUT_STEREO;
    int ret_swr = swr_alloc_set_opts2(&m_swrCtx,
                                      &out_layout, AV_SAMPLE_FMT_FLTP, m_settings.audioSampleRate,
                                      &in_layout,   AV_SAMPLE_FMT_S16,  inRate,
                                      0, nullptr);
    if (ret_swr < 0 || !m_swrCtx || swr_init(m_swrCtx) < 0) {
        qWarning() << "Could not init audio resampler";
        if (m_swrCtx) swr_free(&m_swrCtx);
        return false;
    }

    m_audioFrame = av_frame_alloc();
    if (!m_audioFrame) {
        qWarning() << "Could not allocate audio frame";
        return false;
    }
    m_audioFrame->format = AV_SAMPLE_FMT_FLTP;
    m_audioFrame->ch_layout = m_audioCodecCtx->ch_layout;
    m_audioFrame->sample_rate = m_audioCodecCtx->sample_rate;
    
    // Create FIFO
    m_audioFifo = av_audio_fifo_alloc(AV_SAMPLE_FMT_FLTP, m_settings.audioChannels, 1024 * 32);
    if (!m_audioFifo) {
        qWarning() << "Could not allocate audio FIFO";
        return false;
    }
    
    qDebug() << "Audio encoder initialized:" << codec->name;
    
    return true;
}

bool Recorder::encodeVideoFrame(const QImage& img, qint64 pts) {
    if (!m_videoCodecCtx || !m_videoStream) return false;
    if (img.isNull() || img.width() <= 0 || img.height() <= 0) return false;
    
    // Ensure image is in a format we can convert (ARGB32 = BGRA on little-endian)
    QImage formatImg = img;
    if (formatImg.format() != QImage::Format_ARGB32 && formatImg.format() != QImage::Format_RGB32) {
        formatImg = formatImg.convertToFormat(QImage::Format_ARGB32);
        if (formatImg.isNull()) {
            qWarning() << "Recorder: Failed to convert image format";
            return false;
        }
    }
    
    // Allocate frame if needed
    if (!m_videoFrame) {
        m_videoFrame = av_frame_alloc();
        m_videoFrame->format = m_videoCodecCtx->pix_fmt;
        m_videoFrame->width = m_videoCodecCtx->width;
        m_videoFrame->height = m_videoCodecCtx->height;
        av_frame_get_buffer(m_videoFrame, 32);
    }
    
    // Recreate sws context when dimensions change
    const int dstW = m_videoCodecCtx->width;
    const int dstH = m_videoCodecCtx->height;
    if (!m_swsCtx || m_swsSrcW != formatImg.width() || m_swsSrcH != formatImg.height() ||
        m_swsDstW != dstW || m_swsDstH != dstH) {
        if (m_swsCtx) {
            sws_freeContext(m_swsCtx);
            m_swsCtx = nullptr;
        }
        m_swsCtx = sws_getContext(
            formatImg.width(), formatImg.height(), AV_PIX_FMT_BGRA,
            dstW, dstH, m_videoCodecCtx->pix_fmt,
            SWS_BICUBIC, nullptr, nullptr, nullptr // Bicubic is faster than Lanczos
        );
        m_swsSrcW = formatImg.width();
        m_swsSrcH = formatImg.height();
        m_swsDstW = dstW;
        m_swsDstH = dstH;
        if (!m_swsCtx) {
            qWarning() << "Recorder: Failed to create swscale context";
            return false;
        }
    }
    
    // Perform conversion (QImage ARGB32 = BGRA in memory on little-endian)
    const uint8_t* srcSlice[] = { formatImg.constBits() };
    const int srcStride[] = { static_cast<int>(formatImg.bytesPerLine()) };
    
    sws_scale(m_swsCtx, srcSlice, srcStride, 0, formatImg.height(),
              m_videoFrame->data, m_videoFrame->linesize);
    
    // Set PTS in codec timebase (encoder input domain).
    if (pts >= 0) {
        m_videoFrame->pts = av_rescale_q(pts, {1, 1000}, m_videoCodecCtx->time_base);
    } else {
        m_videoFrame->pts = AV_NOPTS_VALUE;
    }
    
    // Force first frame as keyframe so player can decode immediately (fixes freeze at start)
    if (m_videoFrameCount == 0) {
        m_videoFrame->pict_type = AV_PICTURE_TYPE_I;
    }
    
    // 2. Send to encoder
    int ret = avcodec_send_frame(m_videoCodecCtx, m_videoFrame);
    if (ret < 0) {
        qWarning() << "Error sending frame to encoder:" << ret;
        return false;
    }
    
    // 3. Receive packets
    AVPacket* pkt = av_packet_alloc();
    while (ret >= 0) {
        ret = avcodec_receive_packet(m_videoCodecCtx, pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        } else if (ret < 0) {
            qWarning() << "Error encoding frame:" << ret;
            av_packet_free(&pkt);
            return false;
        }
        
        // Rescale packet timestamp to stream timebase
        av_packet_rescale_ts(pkt, m_videoCodecCtx->time_base, m_videoStream->time_base);
        pkt->stream_index = m_videoStream->index;
        {
            std::lock_guard<std::mutex> writeLock(m_writeMutex);
            av_interleaved_write_frame(m_formatCtx, pkt);
        }
        av_packet_unref(pkt);
        
        m_videoFrameCount++;
    }
    av_packet_free(&pkt);
    
    return true;
}

bool Recorder::encodeAudioSamples(const QByteArray& data, int samples, qint64 pts) {
    if (!m_audioCodecCtx || !m_audioStream || !m_swrCtx || !m_audioFrame || !m_audioFifo || data.isEmpty()) {
        return true;
    }

    (void)pts;

    // Mixer sends stereo interleaved S16; "samples" = stereo frame count (480 per 10ms block).
    // swr_convert expects in_count = samples per channel, so 480 for stereo is correct.
    const int bytesPerInputFrame = sizeof(int16_t) * 2;
    int framesFromBytes = data.size() / bytesPerInputFrame;
    if (framesFromBytes <= 0) return true;
    if (samples <= 0 || samples > framesFromBytes) {
        samples = framesFromBytes;
    }
    if (data.size() < samples * bytesPerInputFrame) {
        return true;
    }

    const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
    int out_samples = swr_get_out_samples(m_swrCtx, samples);
    if (out_samples <= 0) {
        return true;
    }
    
    // Use a temporary buffer for resampled data
    uint8_t** tmp_data = nullptr;
    if (av_samples_alloc_array_and_samples(&tmp_data, nullptr, m_settings.audioChannels, out_samples, AV_SAMPLE_FMT_FLTP, 0) < 0 || !tmp_data) {
        qWarning() << "Recorder: failed to allocate temporary audio buffer";
        return true;
    }
    
    int converted = swr_convert(m_swrCtx, tmp_data, out_samples, in, samples);
    if (converted > 0) {
        // Write to FIFO
        av_audio_fifo_write(m_audioFifo, (void**)tmp_data, converted);
    }
    av_freep(&tmp_data[0]);
    av_freep(&tmp_data);

    // 2. Pull from FIFO in blocks of m_audioCodecCtx->frame_size (usually 1024)
    int frame_size = m_audioCodecCtx->frame_size;
    if (frame_size <= 0) frame_size = 1024;

    while (av_audio_fifo_size(m_audioFifo) >= frame_size) {
        m_audioFrame->nb_samples = frame_size;
        if (av_frame_get_buffer(m_audioFrame, 0) < 0) break;
        
        av_audio_fifo_read(m_audioFifo, (void**)m_audioFrame->data, frame_size);
        
        // Audio frame PTS is in codec timebase; for AAC this is sample-based.
        m_audioFrame->pts = av_rescale_q(
            m_audioSampleCount,
            AVRational{1, m_audioCodecCtx->sample_rate},
            m_audioCodecCtx->time_base
        );
        m_audioSampleCount += frame_size;

        int ret = avcodec_send_frame(m_audioCodecCtx, m_audioFrame);
        av_frame_unref(m_audioFrame);
        
        if (ret < 0) {
            qWarning() << "Error sending audio frame to encoder:" << ret;
            break;
        }

        AVPacket* pkt = av_packet_alloc();
        if (!pkt) {
            break;
        }
        while (true) {
            ret = avcodec_receive_packet(m_audioCodecCtx, pkt);
            if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
                break;
            }
            if (ret < 0) {
                qWarning() << "Recorder: error receiving audio packet:" << ret;
                break;
            }
            av_packet_rescale_ts(pkt, m_audioCodecCtx->time_base, m_audioStream->time_base);
            pkt->stream_index = m_audioStream->index;
            {
                std::lock_guard<std::mutex> writeLock(m_writeMutex);
                const int writeRet = av_interleaved_write_frame(m_formatCtx, pkt);
                if (writeRet < 0) {
                    qWarning() << "Recorder: error writing audio packet:" << writeRet;
                } else {
                    static bool firstAudioLogged = false;
                    if (!firstAudioLogged) {
                        firstAudioLogged = true;
                        qDebug() << "Recorder: first audio packet written (mic/mixer -> file OK)";
                    }
                }
            }
            av_packet_unref(pkt);
        }
        av_packet_free(&pkt);
    }
    
    return true;
}

void Recorder::cleanup() {
    if (m_swsCtx) {
        sws_freeContext(m_swsCtx);
        m_swsCtx = nullptr;
        m_swsSrcW = m_swsSrcH = m_swsDstW = m_swsDstH = 0;
    }
    
    if (m_audioFifo) {
        av_audio_fifo_free(m_audioFifo);
        m_audioFifo = nullptr;
    }
    
    if (m_swrCtx) {
        swr_free(&m_swrCtx);
        m_swrCtx = nullptr;
    }
    if (m_swrRaw) {
        swr_free(&m_swrRaw);
        m_swrRaw = nullptr;
        m_rawInRate = m_rawChannels = 0;
    }
    
    if (m_videoFrame) {
        av_frame_free(&m_videoFrame);
        m_videoFrame = nullptr;
    }
    
    if (m_audioFrame) {
        av_frame_free(&m_audioFrame);
        m_audioFrame = nullptr;
    }
    
    if (m_videoCodecCtx) {
        avcodec_free_context(&m_videoCodecCtx);
        m_videoCodecCtx = nullptr;
    }
    
    if (m_audioCodecCtx) {
        avcodec_free_context(&m_audioCodecCtx);
        m_audioCodecCtx = nullptr;
    }
    
    if (m_formatCtx) {
        avformat_free_context(m_formatCtx);
        m_formatCtx = nullptr;
    }
    m_initComplete.store(false, std::memory_order_release);
}

} // namespace Core
