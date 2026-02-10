#include "Recorder.h"
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>

namespace Core {

Recorder::Recorder(QObject* parent)
    : QObject(parent)
{
    // Initialize FFmpeg (only needed once)
    static bool ffmpegInitialized = false;
    if (!ffmpegInitialized) {
        qDebug() << "FFmpeg version:" << av_version_info();
        av_log_set_level(AV_LOG_DEBUG);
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
    
    // Validate settings
    if (m_settings.outputPath.isEmpty()) {
        emit error("Output path is empty");
        return false;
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
    m_duration = 0;
    m_videoFrameCount = 0;
    m_submittedFrameCount = 0;
    m_audioSampleCount = 0;
    
    // Start encoding thread
    m_stopThread = false;
    m_encodingThread = std::thread(&Recorder::processEncoding, this);
    
    emit started();
    
    qDebug() << "Recorder: started successfully";
    
    return true;
}

void Recorder::stop() {
    if (!m_isRecording) {
        return;
    }
    
    qDebug() << "Recorder: stopping...";
    
    m_isRecording = false;
    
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
    
    // Write trailer and close file
    if (m_formatCtx) {
        av_write_trailer(m_formatCtx);
        avio_closep(&m_formatCtx->pb);
    }
    
    cleanup();
    
    qDebug() << "Recorder: stopped";
    qDebug() << "  Frames:" << m_videoFrameCount;
    qDebug() << "  Duration:" << m_duration << "ms";
    
    emit stopped();
}

void Recorder::addVideoFrame(const QImage& frame, qint64 timestamp) {
    if (!m_isRecording) {
        return;
    }
    
    // Update duration
    m_duration = timestamp - m_startTime;
    
    // Create copy for thread safety (QImage implicit sharing makes this fast unless detached)
    // We force a deep copy if the image is sharing data to avoid thread issues
    VideoFrame vFrame;
    vFrame.image = frame.copy(); 
    vFrame.pts = m_duration; // Use relative time as PTS
    
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        // Limit queue size to prevent OOM if encoding is too slow
        if (m_videoQueue.size() > 60) {
            qWarning() << "Recorder: Dropping frame, encoder too slow";
            m_videoQueue.pop(); 
        }
        
        // CFR Logic: Calculate PTS based on sequence index to ensure perfect 30fps/60fps
        vFrame.pts = m_submittedFrameCount++ * 1000 / m_settings.fps;
        m_videoQueue.push(vFrame);
    }
    
    m_queueCond.notify_one();
    
    if (m_videoFrameCount % 30 == 0) {
        emit durationChanged(m_duration);
    }
}

void Recorder::addAudioData(const QByteArray& data, int samples, qint64 timestamp) {
    if (!m_isRecording || !m_audioCodecCtx) {
        return;
    }
    qint64 pts = (timestamp >= 0 && m_startTime >= 0) ? (timestamp - m_startTime) : -1;
    encodeAudioSamples(data, samples, pts);
}

void Recorder::processEncoding() {
    qDebug() << "Recorder: Encoding thread started";
    
    while (true) {
        VideoFrame frame;
        
        {
            std::unique_lock<std::mutex> lock(m_queueMutex);
            m_queueCond.wait(lock, [this] {
                return !m_videoQueue.empty() || m_stopThread;
            });
            
            if (m_stopThread && m_videoQueue.empty()) {
                break;
            }
            
            if (!m_videoQueue.empty()) {
                frame = m_videoQueue.front();
                m_videoQueue.pop();
            } else {
                continue;
            }
        }
        
        if (m_videoCodecCtx) {
            encodeVideoFrame(frame.image, frame.pts);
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
    
    // Write header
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
    // Find encoder
    const AVCodec* codec = nullptr;
    
    switch (m_settings.codec) {
        case Codec::H264:
            codec = avcodec_find_encoder(AV_CODEC_ID_H264);
            break;
        case Codec::H265:
            codec = avcodec_find_encoder(AV_CODEC_ID_HEVC);
            break;
        case Codec::H264_VIDEOTOOLBOX:
            codec = avcodec_find_encoder_by_name("h264_videotoolbox");
            break;
        case Codec::H265_VIDEOTOOLBOX:
            codec = avcodec_find_encoder_by_name("hevc_videotoolbox");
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
    m_videoCodecCtx->width = m_settings.width;
    m_videoCodecCtx->height = m_settings.height;
    m_videoCodecCtx->time_base = AVRational{1, m_settings.fps};
    m_videoCodecCtx->framerate = AVRational{m_settings.fps, 1};
    m_videoCodecCtx->gop_size = m_settings.fps * 2; // Keyframe every 2 seconds
    m_videoCodecCtx->max_b_frames = 0;
    m_videoCodecCtx->pix_fmt = AV_PIX_FMT_YUV420P;
    
    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_videoCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    
    // Open video codec
    AVDictionary* options = nullptr;
    if (m_settings.codec == Codec::H264 || m_settings.codec == Codec::H265) {
        av_dict_set(&options, "preset", "medium", 0);
        av_dict_set(&options, "tune", "none", 0);
        av_dict_set(&options, "profile", "high", 0);
    } else if (m_settings.codec == Codec::H264_VIDEOTOOLBOX || m_settings.codec == Codec::H265_VIDEOTOOLBOX) {
        av_dict_set(&options, "realtime", "0", 0); // Prioritize quality over latency for recording
        av_dict_set(&options, "profile", "high", 0);
    }
    
    ret = avcodec_open2(m_videoCodecCtx, codec, &options);
    if (ret < 0) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Could not open video codec:" << codec->name << "-" << errbuf;
        emit error(QString("Failed to open video encoder %1: %2").arg(codec->name, errbuf));
        av_dict_free(&options);
        return false;
    }
    av_dict_free(&options);
    
    // Copy parameters to stream
    if (avcodec_parameters_from_context(m_videoStream->codecpar, m_videoCodecCtx) < 0) {
        qWarning() << "Could not copy video codec parameters";
        return false;
    }

    qDebug() << "Video encoder initialized:" << codec->name;
    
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
    
    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_audioCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }
    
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

    // Resampler: capture is S16 interleaved, encoder expects FLTP
    AVChannelLayout out_layout;
    AVChannelLayout in_layout;
    if (m_settings.audioChannels == 2) {
        out_layout = AV_CHANNEL_LAYOUT_STEREO;
        in_layout  = AV_CHANNEL_LAYOUT_STEREO;
    } else {
        out_layout = AV_CHANNEL_LAYOUT_MONO;
        in_layout  = AV_CHANNEL_LAYOUT_MONO;
    }
    int ret_swr = swr_alloc_set_opts2(&m_swrCtx,
                                      &out_layout, AV_SAMPLE_FMT_FLTP, m_settings.audioSampleRate,
                                      &in_layout,   AV_SAMPLE_FMT_S16,  m_settings.audioSampleRate,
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
    
    qDebug() << "Audio encoder initialized:" << codec->name;
    
    return true;
}

bool Recorder::encodeVideoFrame(const QImage& img, qint64 pts) {
    if (!m_videoCodecCtx || !m_videoStream) return false;
    
    // 1. Convert QImage (ARGB/BGRA) to YUV420P
    // Allocate frame if needed
    if (!m_videoFrame) {
        m_videoFrame = av_frame_alloc();
        m_videoFrame->format = m_videoCodecCtx->pix_fmt;
        m_videoFrame->width = m_videoCodecCtx->width;
        m_videoFrame->height = m_videoCodecCtx->height;
        av_frame_get_buffer(m_videoFrame, 32);
    }
    
    // Prepare sws context if needed
    // QImage::Format_ARGB32 is usually BGRA on little endian
    if (!m_swsCtx) {
        m_swsCtx = sws_getContext(
            img.width(), img.height(), AV_PIX_FMT_BGRA,
            m_videoCodecCtx->width, m_videoCodecCtx->height, m_videoCodecCtx->pix_fmt,
            SWS_BICUBIC, nullptr, nullptr, nullptr
        );
    }
    
    // Perform conversion
    // QImage data is packed [B, G, R, A] typically
    const uint8_t* srcSlice[] = { img.constBits() };
    int srcStride[] = { (int)img.bytesPerLine() };
    
    sws_scale(m_swsCtx, srcSlice, srcStride, 0, img.height(),
              m_videoFrame->data, m_videoFrame->linesize);
    
    // Set PTS (rescale from ms to stream timebase)
    // 1000 ms base -> stream timebase
    if (pts >= 0) {
        m_videoFrame->pts = av_rescale_q(pts, {1, 1000}, m_videoStream->time_base);
    } else {
        m_videoFrame->pts = AV_NOPTS_VALUE;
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
    if (!m_audioCodecCtx || !m_audioStream || !m_swrCtx || !m_audioFrame || data.isEmpty() || samples <= 0) {
        return true;
    }
    const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
    int in_samples = samples;
    int out_samples = swr_get_out_samples(m_swrCtx, in_samples);
    if (out_samples <= 0) {
        return true;
    }
    m_audioFrame->nb_samples = out_samples;
    if (av_frame_get_buffer(m_audioFrame, 0) < 0) {
        qWarning() << "Could not get audio frame buffer";
        return false;
    }
    int converted = swr_convert(m_swrCtx,
                                m_audioFrame->data, out_samples,
                                in, in_samples);
    if (converted <= 0) {
        av_frame_unref(m_audioFrame);
        return converted == 0;
    }
    if (converted != out_samples) {
        m_audioFrame->nb_samples = converted;
    }
    m_audioFrame->pts = pts >= 0 ? av_rescale_q(pts, AVRational{1, 1000}, m_audioStream->time_base) : AV_NOPTS_VALUE;

    int ret = avcodec_send_frame(m_audioCodecCtx, m_audioFrame);
    av_frame_unref(m_audioFrame);
    if (ret < 0) {
        qWarning() << "Error sending audio frame to encoder:" << ret;
        return false;
    }
    AVPacket* pkt = av_packet_alloc();
    while (true) {
        ret = avcodec_receive_packet(m_audioCodecCtx, pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        }
        if (ret < 0) {
            qWarning() << "Error encoding audio:" << ret;
            av_packet_free(&pkt);
            return false;
        }
        av_packet_rescale_ts(pkt, m_audioCodecCtx->time_base, m_audioStream->time_base);
        pkt->stream_index = m_audioStream->index;
        {
            std::lock_guard<std::mutex> writeLock(m_writeMutex);
            av_interleaved_write_frame(m_formatCtx, pkt);
        }
        av_packet_unref(pkt);
        m_audioSampleCount += pkt->duration;
    }
    av_packet_free(&pkt);
    return true;
}

void Recorder::cleanup() {
    if (m_swsCtx) {
        sws_freeContext(m_swsCtx);
        m_swsCtx = nullptr;
    }
    
    if (m_swrCtx) {
        swr_free(&m_swrCtx);
        m_swrCtx = nullptr;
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
}

} // namespace Core
