#include "Streamer.h"
#include "VideoEncoderConfig.h"
#include <QDebug>
#include <QDateTime>

extern "C" {
#include <libavutil/dict.h>
}

namespace Core {

Streamer::Streamer(QObject* parent)
    : QObject(parent)
{
}

Streamer::~Streamer() {
    if (m_isStreaming) {
        stop();
    }
    cleanup();
}

bool Streamer::start(const Settings& settings) {
    if (m_isStreaming) {
        qWarning() << "Streamer: already streaming";
        return false;
    }

    m_settings = settings;

    if (m_settings.streamUrl.isEmpty() || !m_settings.streamUrl.contains("rtmp")) {
        emit error("Stream URL must be a valid RTMP or RTMPS URL (e.g. rtmp://.../live/KEY)");
        return false;
    }

    qDebug() << "Streamer: starting...";
    qDebug() << "  URL:" << m_settings.streamUrl.left(m_settings.streamUrl.indexOf('/', 9) + 1) + "...";
    qDebug() << "  Video:" << m_settings.width << "x" << m_settings.height << "@" << m_settings.fps << "fps";

    if (!initFFmpeg()) {
        emit error("Failed to initialize stream (check URL and encoder)");
        return false;
    }

    m_isStreaming = true;
    m_startTime = QDateTime::currentMSecsSinceEpoch();
    m_duration = 0;
    m_videoFrameCount = 0;
    m_submittedFrameCount = 0;
    m_audioSampleCount = 0;

    m_stopThread = false;
    m_encodingThread = std::thread(&Streamer::processEncoding, this);

    emit started();
    qDebug() << "Streamer: live";
    return true;
}

void Streamer::stop() {
    if (!m_isStreaming) return;

    m_isStreaming = false;
    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        m_stopThread = true;
    }
    m_queueCond.notify_one();

    if (m_encodingThread.joinable()) {
        m_encodingThread.join();
    }

    if (m_formatCtx) {
        av_write_trailer(m_formatCtx);
        avio_closep(&m_formatCtx->pb);
    }
    cleanup();

    qDebug() << "Streamer: stopped";
    emit stopped();
}

void Streamer::addVideoFrame(const QImage& frame, qint64 timestamp) {
    if (!m_isStreaming) return;

    // Step 5: Audio master clock — use provided PTS when valid
    m_duration = (timestamp >= 0) ? timestamp : (QDateTime::currentMSecsSinceEpoch() - m_startTime);
    VideoFrame vFrame;
    vFrame.image = frame.copy();
    vFrame.pts = m_duration;

    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        if (m_videoQueue.size() > 30) {
            qWarning() << "Streamer: dropping video frame, encoder behind";
            m_videoQueue.pop();
        }
        m_submittedFrameCount++;
        m_videoQueue.push(vFrame);
    }
    m_queueCond.notify_one();

    if (m_submittedFrameCount % 30 == 0) {
        emit durationChanged(m_duration);
    }
}

void Streamer::addAudioData(const QByteArray& data, int samples, qint64 timestamp) {
    if (!m_isStreaming || !m_audioCodecCtx || data.isEmpty()) return;
    
    AudioFrame aFrame;
    aFrame.data = data;
    aFrame.samples = samples;
    // Step 5: Use audio master clock PTS (already relative to start)
    aFrame.pts = (timestamp >= 0) ? timestamp : -1;

    {
        std::lock_guard<std::mutex> lock(m_queueMutex);
        if (m_audioQueue.size() > 200) {
             m_audioQueue.pop();
        }
        m_audioQueue.push(aFrame);
    }
    m_queueCond.notify_one();
}

void Streamer::processEncoding() {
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
            if (m_stopThread && m_videoQueue.empty() && m_audioQueue.empty()) break;
            
            if (!m_videoQueue.empty()) {
                vFrame = m_videoQueue.front();
                m_videoQueue.pop();
                hasVideo = true;
            }
            if (!m_audioQueue.empty()) {
                aFrame = m_audioQueue.front();
                m_audioQueue.pop();
                hasAudio = true;
            }
        }
        if (m_reconnecting) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        if (hasVideo && m_videoCodecCtx) {
            if (!encodeVideoFrame(vFrame.image, vFrame.pts)) {
                triggerReconnection();
            }
        }
        if (hasAudio && m_audioCodecCtx) {
            if (!encodeAudioSamples(aFrame.data, aFrame.samples, aFrame.pts)) {
                triggerReconnection();
            }
        }
    }
}

bool Streamer::initFFmpeg() {
    int ret;

    QByteArray urlBytes = m_settings.streamUrl.toUtf8();
    const char* url = urlBytes.constData();

    ret = avformat_alloc_output_context2(&m_formatCtx, nullptr, "flv", url);
    if (ret < 0 || !m_formatCtx) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Streamer: could not create output context:" << errbuf;
        return false;
    }

    if (!initVideoEncoder() || !initAudioEncoder()) {
        return false;
    }

    if (!(m_formatCtx->oformat->flags & AVFMT_NOFILE)) {
        AVDictionary* io_opts = nullptr;
        av_dict_set(&io_opts, "stimeout", "10000000", 0);  // 10 second socket timeout (microseconds)
        ret = avio_open2(&m_formatCtx->pb, url, AVIO_FLAG_WRITE, nullptr, &io_opts);
        av_dict_free(&io_opts);
        if (ret < 0) {
            char errbuf[256];
            av_strerror(ret, errbuf, sizeof(errbuf));
            qWarning() << "Streamer: could not open RTMP URL:" << errbuf;
            QString msg = QString::fromUtf8(errbuf);
            QString hint = " Check your stream key in Settings → Streaming and ensure the platform is ready to receive (e.g. YouTube Studio → Go live → Start stream).";
            if (msg.contains("End of file", Qt::CaseInsensitive) || msg.contains("Connection refused", Qt::CaseInsensitive) || msg.contains("timed out", Qt::CaseInsensitive)) {
                emit error(tr("Could not connect to stream: %1.%2").arg(msg, hint));
            } else {
                emit error(tr("Could not connect to stream: %1").arg(msg));
            }
            return false;
        }
    }

    AVDictionary* opts = nullptr;
    av_dict_set(&opts, "rtmp_live", "live", 0);
    ret = avformat_write_header(m_formatCtx, &opts);
    av_dict_free(&opts);
    if (ret < 0) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Streamer: write_header:" << errbuf;
        QString msg = QString::fromUtf8(errbuf);
        QString hint = " Check your stream key and that the platform is ready (e.g. start the live event in YouTube Studio first).";
        emit error(tr("Stream handshake failed: %1.%2").arg(msg, hint));
        return false;
    }
    return true;
}

bool Streamer::initVideoEncoder() {
    // Step 4: Hardware-first H.264 for streaming (RTMP compatibility, low CPU, stable 60fps)
    const AVCodec* codec = VideoEncoderConfig::findBestEncoder(VideoEncoderConfig::Codec::H264);
    if (!codec) codec = avcodec_find_encoder(AV_CODEC_ID_H264);
    if (!codec) {
        qWarning() << "Streamer: H.264 codec not found";
        return false;
    }

    m_videoStream = avformat_new_stream(m_formatCtx, nullptr);
    if (!m_videoStream) return false;
    m_videoStream->id = m_formatCtx->nb_streams - 1;

    m_videoCodecCtx = avcodec_alloc_context3(codec);
    if (!m_videoCodecCtx) return false;

    m_videoCodecCtx->codec_id = AV_CODEC_ID_H264;
    m_videoCodecCtx->bit_rate = m_settings.videoBitrate;
    m_videoCodecCtx->width = m_settings.width & ~1;
    m_videoCodecCtx->height = m_settings.height & ~1;
    m_videoCodecCtx->time_base = AVRational{1, m_settings.fps};
    m_videoCodecCtx->framerate = AVRational{m_settings.fps, 1};
    m_videoCodecCtx->gop_size = m_settings.fps;
    m_videoCodecCtx->max_b_frames = 0;
    m_videoCodecCtx->pix_fmt = AV_PIX_FMT_YUV420P;

    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_videoCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    AVDictionary* options = nullptr;
    if (strcmp(codec->name, "h264_videotoolbox") == 0) {
        av_dict_set(&options, "realtime", "1", 0);
        av_dict_set(&options, "profile", "high", 0);
    } else if (strcmp(codec->name, "libx264") == 0) {
        av_dict_set(&options, "preset", "veryfast", 0);
        av_dict_set(&options, "tune", "zerolatency", 0);
        av_dict_set(&options, "profile", "high", 0);
    }

    int ret = avcodec_open2(m_videoCodecCtx, codec, &options);
    av_dict_free(&options);
    if (ret < 0) {
        char errbuf[256];
        av_strerror(ret, errbuf, sizeof(errbuf));
        qWarning() << "Streamer: could not open video codec:" << errbuf;
        return false;
    }

    if (avcodec_parameters_from_context(m_videoStream->codecpar, m_videoCodecCtx) < 0) {
        return false;
    }
    return true;
}

bool Streamer::initAudioEncoder() {
    const AVCodec* codec = avcodec_find_encoder(AV_CODEC_ID_AAC);
    if (!codec) {
        qWarning() << "Streamer: AAC codec not found";
        return false;
    }

    m_audioStream = avformat_new_stream(m_formatCtx, nullptr);
    if (!m_audioStream) return false;
    m_audioStream->id = m_formatCtx->nb_streams - 1;

    m_audioCodecCtx = avcodec_alloc_context3(codec);
    if (!m_audioCodecCtx) return false;

    m_audioCodecCtx->codec_id = AV_CODEC_ID_AAC;
    m_audioCodecCtx->bit_rate = m_settings.audioBitrate;
    m_audioCodecCtx->sample_rate = m_settings.audioSampleRate;
    if (m_settings.audioChannels == 2) {
        m_audioCodecCtx->ch_layout = AV_CHANNEL_LAYOUT_STEREO;
    } else {
        m_audioCodecCtx->ch_layout = AV_CHANNEL_LAYOUT_MONO;
    }
    m_audioCodecCtx->sample_fmt = AV_SAMPLE_FMT_FLTP;

    if (m_formatCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        m_audioCodecCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    if (avcodec_open2(m_audioCodecCtx, codec, nullptr) < 0) {
        qWarning() << "Streamer: could not open audio codec";
        return false;
    }
    if (avcodec_parameters_from_context(m_audioStream->codecpar, m_audioCodecCtx) < 0) {
        return false;
    }

    AVChannelLayout outLayout = m_audioCodecCtx->ch_layout;
    AVChannelLayout inLayout;
    if (m_settings.audioChannels == 2) {
        inLayout = AV_CHANNEL_LAYOUT_STEREO;
    } else {
        inLayout = AV_CHANNEL_LAYOUT_MONO;
    }
    int ret = swr_alloc_set_opts2(&m_swrCtx,
                                  &outLayout, AV_SAMPLE_FMT_FLTP, m_settings.audioSampleRate,
                                  &inLayout, AV_SAMPLE_FMT_S16, m_settings.audioSampleRate,
                                  0, nullptr);
    if (ret < 0 || !m_swrCtx || swr_init(m_swrCtx) < 0) {
        if (m_swrCtx) swr_free(&m_swrCtx);
        m_swrCtx = nullptr;
        return false;
    }

    m_audioFrame = av_frame_alloc();
    if (!m_audioFrame) return false;
    m_audioFrame->format = AV_SAMPLE_FMT_FLTP;
    m_audioFrame->ch_layout = m_audioCodecCtx->ch_layout;
    m_audioFrame->sample_rate = m_audioCodecCtx->sample_rate;

    m_audioFifo = av_audio_fifo_alloc(AV_SAMPLE_FMT_FLTP, m_settings.audioChannels, 1024 * 32);
    if (!m_audioFifo) return false;

    return true;
}

bool Streamer::encodeVideoFrame(const QImage& img, qint64 pts) {
    if (!m_videoCodecCtx || !m_videoStream) return false;

    if (!m_videoFrame) {
        m_videoFrame = av_frame_alloc();
        m_videoFrame->format = m_videoCodecCtx->pix_fmt;
        m_videoFrame->width = m_videoCodecCtx->width;
        m_videoFrame->height = m_videoCodecCtx->height;
        av_frame_get_buffer(m_videoFrame, 32);
    }

    if (!m_swsCtx) {
        m_swsCtx = sws_getContext(
            img.width(), img.height(), AV_PIX_FMT_BGRA,
            m_videoCodecCtx->width, m_videoCodecCtx->height, m_videoCodecCtx->pix_fmt,
            SWS_LANCZOS, nullptr, nullptr, nullptr);
    }

    const uint8_t* srcSlice[] = { img.constBits() };
    int srcStride[] = { (int)img.bytesPerLine() };
    sws_scale(m_swsCtx, srcSlice, srcStride, 0, img.height(),
              m_videoFrame->data, m_videoFrame->linesize);

    m_videoFrame->pts = av_rescale_q(pts, AVRational{1, 1000}, m_videoStream->time_base);

    int ret = avcodec_send_frame(m_videoCodecCtx, m_videoFrame);
    if (ret < 0) return false;

    AVPacket* pkt = av_packet_alloc();
    while (true) {
        ret = avcodec_receive_packet(m_videoCodecCtx, pkt);
        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) break;
        if (ret < 0) {
            av_packet_free(&pkt);
            return false;
        }
        av_packet_rescale_ts(pkt, m_videoCodecCtx->time_base, m_videoStream->time_base);
        pkt->stream_index = m_videoStream->index;
        {
            std::lock_guard<std::mutex> writeLock(m_writeMutex);
            if (!m_reconnecting) {
                ret = av_interleaved_write_frame(m_formatCtx, pkt);
                if (ret < 0 && m_isStreaming && !m_reconnecting) {
                    qWarning() << "Streamer: video write error" << ret;
                    triggerReconnection();
                }
            }
        }
        av_packet_unref(pkt);
        m_videoFrameCount++;
    }
    av_packet_free(&pkt);
    return true;
}

bool Streamer::encodeAudioSamples(const QByteArray& data, int samples, qint64 pts) {
    if (!m_audioCodecCtx || !m_audioStream || !m_swrCtx || !m_audioFrame || !m_audioFifo || data.isEmpty() || samples <= 0) {
        return true;
    }

    const uint8_t* in[] = { reinterpret_cast<const uint8_t*>(data.constData()) };
    int out_samples = swr_get_out_samples(m_swrCtx, samples);
    
    uint8_t** tmp_data = nullptr;
    av_samples_alloc_array_and_samples(&tmp_data, nullptr, m_settings.audioChannels, out_samples, AV_SAMPLE_FMT_FLTP, 0);
    
    int converted = swr_convert(m_swrCtx, tmp_data, out_samples, in, samples);
    if (converted > 0) {
        av_audio_fifo_write(m_audioFifo, (void**)tmp_data, converted);
    }
    av_freep(&tmp_data[0]);
    av_freep(&tmp_data);

    int frame_size = m_audioCodecCtx->frame_size;
    if (frame_size <= 0) frame_size = 1024;

    while (av_audio_fifo_size(m_audioFifo) >= frame_size) {
        m_audioFrame->nb_samples = frame_size;
        if (av_frame_get_buffer(m_audioFrame, 0) < 0) break;
        
        av_audio_fifo_read(m_audioFifo, (void**)m_audioFrame->data, frame_size);
        m_audioFrame->pts = av_rescale_q(m_audioSampleCount, {1, m_audioCodecCtx->sample_rate}, m_audioStream->time_base);
        m_audioSampleCount += frame_size;

        int ret = avcodec_send_frame(m_audioCodecCtx, m_audioFrame);
        av_frame_unref(m_audioFrame);
        
        if (ret < 0) break;

        AVPacket* pkt = av_packet_alloc();
        while (avcodec_receive_packet(m_audioCodecCtx, pkt) >= 0) {
            av_packet_rescale_ts(pkt, m_audioCodecCtx->time_base, m_audioStream->time_base);
            pkt->stream_index = m_audioStream->index;
            {
                std::lock_guard<std::mutex> writeLock(m_writeMutex);
                av_interleaved_write_frame(m_formatCtx, pkt);
            }
            av_packet_unref(pkt);
        }
        av_packet_free(&pkt);
    }
    return true;
}

void Streamer::triggerReconnection() {
    if (m_reconnecting || !m_isStreaming) return;
    
    m_reconnecting = true;
    m_reconnectAttempts++;
    
    if (m_reconnectAttempts > m_maxReconnectAttempts) {
        qWarning() << "Streamer: max reconnection attempts reached";
        emit error("Stream lost: max reconnection attempts reached.");
        stop();
        return;
    }

    qDebug() << "Streamer: triggering reconnection attempt" << m_reconnectAttempts;
    emit reconnecting(m_reconnectAttempts);
    
    std::thread([this]() {
        std::this_thread::sleep_for(std::chrono::seconds(2 * m_reconnectAttempts));
        
        {
            std::lock_guard<std::mutex> writeLock(m_writeMutex);
            // Cleanup RTMP context only, keep encoders for continuity if possible? 
            // Actually FFmpeg requires full restart for RTSP/RTMP if socket closed.
            if (m_formatCtx) {
                if (m_formatCtx->pb) avio_closep(&m_formatCtx->pb);
                avformat_free_context(m_formatCtx);
                m_formatCtx = nullptr;
            }
        }
        
        if (initFFmpeg()) {
            qDebug() << "Streamer: reconnected successfully";
            m_reconnectAttempts = 0;
            m_reconnecting = false;
        } else {
            qDebug() << "Streamer: reconnection failed";
            m_reconnecting = false;
            triggerReconnection(); // Retry
        }
    }).detach();
}

void Streamer::cleanup() {
    if (m_swsCtx) { sws_freeContext(m_swsCtx); m_swsCtx = nullptr; }
    if (m_audioFifo) { av_audio_fifo_free(m_audioFifo); m_audioFifo = nullptr; }
    if (m_swrCtx) { swr_free(&m_swrCtx); m_swrCtx = nullptr; }
    if (m_videoFrame) { av_frame_free(&m_videoFrame); m_videoFrame = nullptr; }
    if (m_audioFrame) { av_frame_free(&m_audioFrame); m_audioFrame = nullptr; }
    if (m_videoCodecCtx) { avcodec_free_context(&m_videoCodecCtx); m_videoCodecCtx = nullptr; }
    if (m_audioCodecCtx) { avcodec_free_context(&m_audioCodecCtx); m_audioCodecCtx = nullptr; }
    if (m_formatCtx) { avformat_free_context(m_formatCtx); m_formatCtx = nullptr; }
}

} // namespace Core
