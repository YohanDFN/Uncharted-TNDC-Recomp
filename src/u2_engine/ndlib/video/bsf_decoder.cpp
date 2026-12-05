#include "bsf_decoder.h"

#include "runtime.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cstring>

namespace u2::engine {

struct BsfVideoDecoder::Impl {
    AVFormatContext *fmt = nullptr;
    AVCodecContext *codec = nullptr;
    SwsContext *sws = nullptr;
    AVPacket *pkt = nullptr;
    AVFrame *frame = nullptr;
    int stream_idx = -1;
    bool eof_sent = false;

    ~Impl() { reset(); }

    void reset() {
        if (pkt) av_packet_free(&pkt);
        if (frame) av_frame_free(&frame);
        if (sws) {
            sws_freeContext(sws);
            sws = nullptr;
        }
        if (codec) avcodec_free_context(&codec);
        if (fmt) avformat_close_input(&fmt);
        stream_idx = -1;
        eof_sent = false;
    }
};

BsfVideoDecoder::BsfVideoDecoder() = default;
BsfVideoDecoder::~BsfVideoDecoder() { close(); }

bool BsfVideoDecoder::is_open() const { return m_impl && m_impl->codec != nullptr; }

void BsfVideoDecoder::close() {
    if (m_impl) {
        m_impl->reset();
        m_impl.reset();
    }
    m_width = 0;
    m_height = 0;
    m_fps = 30.0;
}

bool BsfVideoDecoder::open(const char *path_or_guest_path) {
    close();
    if (!path_or_guest_path || !*path_or_guest_path) return false;

    char translated[1024]{};
    const char *host_path = path_or_guest_path;
    if (path_or_guest_path[0] == '/' &&
        runtime_file_translate(path_or_guest_path, translated, sizeof(translated)) == 0 &&
        translated[0] != '\0') {
        host_path = translated;
    }

    auto impl = std::make_unique<Impl>();
    const AVInputFormat *h264_fmt = av_find_input_format("h264");
    if (avformat_open_input(&impl->fmt, host_path, h264_fmt, nullptr) < 0) {
        if (avformat_open_input(&impl->fmt, host_path, nullptr, nullptr) < 0) return false;
    }
    if (avformat_find_stream_info(impl->fmt, nullptr) < 0) return false;

    const AVCodec *dec = nullptr;
    impl->stream_idx = av_find_best_stream(impl->fmt, AVMEDIA_TYPE_VIDEO, -1, -1, &dec, 0);
    if (impl->stream_idx < 0 || !dec) return false;

    AVStream *st = impl->fmt->streams[impl->stream_idx];
    impl->codec = avcodec_alloc_context3(dec);
    if (!impl->codec) return false;
    if (avcodec_parameters_to_context(impl->codec, st->codecpar) < 0) return false;
    if (avcodec_open2(impl->codec, dec, nullptr) < 0) return false;

    impl->pkt = av_packet_alloc();
    impl->frame = av_frame_alloc();
    if (!impl->pkt || !impl->frame) return false;

    m_width = impl->codec->width;
    m_height = impl->codec->height;
    if (m_width <= 0 || m_height <= 0) return false;

    AVRational fr = av_guess_frame_rate(impl->fmt, st, nullptr);
    if (fr.num > 0 && fr.den > 0) {
        m_fps = std::clamp(av_q2d(fr), 1.0, 120.0);
    } else {
        m_fps = 30.0;
    }

    m_impl = std::move(impl);
    return true;
}

bool BsfVideoDecoder::next_frame(std::vector<uint8_t> &rgba_out) {
    if (!is_open()) return false;

    for (;;) {
        const int rx = avcodec_receive_frame(m_impl->codec, m_impl->frame);
        if (rx == 0) {
            const int w = m_impl->frame->width > 0 ? m_impl->frame->width : m_width;
            const int h = m_impl->frame->height > 0 ? m_impl->frame->height : m_height;
            m_width = w;
            m_height = h;
            if (!m_impl->sws) {
                m_impl->sws = sws_getContext(
                    w, h, static_cast<AVPixelFormat>(m_impl->frame->format),
                    w, h, AV_PIX_FMT_RGBA,
                    SWS_BILINEAR, nullptr, nullptr, nullptr);
                if (!m_impl->sws) return false;
            }
            rgba_out.resize(size_t(w) * size_t(h) * 4u);
            uint8_t *dst_data[4]{rgba_out.data(), nullptr, nullptr, nullptr};
            int dst_linesize[4]{w * 4, 0, 0, 0};
            sws_scale(m_impl->sws, m_impl->frame->data, m_impl->frame->linesize, 0, h, dst_data, dst_linesize);
            av_frame_unref(m_impl->frame);
            return true;
        }
        if (rx == AVERROR_EOF) return false;
        if (rx != AVERROR(EAGAIN)) return false;

        if (m_impl->eof_sent) return false;

        int rd = 0;
        while ((rd = av_read_frame(m_impl->fmt, m_impl->pkt)) >= 0) {
            if (m_impl->pkt->stream_index == m_impl->stream_idx) {
                const int sx = avcodec_send_packet(m_impl->codec, m_impl->pkt);
                av_packet_unref(m_impl->pkt);
                if (sx < 0 && sx != AVERROR(EAGAIN)) return false;
                break;
            }
            av_packet_unref(m_impl->pkt);
        }
        if (rd < 0) {
            m_impl->eof_sent = true;
            avcodec_send_packet(m_impl->codec, nullptr);
        }
    }
}

} // namespace u2::engine
