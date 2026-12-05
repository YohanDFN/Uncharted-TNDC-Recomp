#include "xvag_stream.h"

#include "runtime.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

namespace u2::engine {

namespace {

inline uint32_t read_le32(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

struct MemReader {
    const uint8_t *buf = nullptr;
    size_t size = 0;
    size_t pos = 0;
};

int mem_read_packet(void *opaque, uint8_t *dst, int buf_size) {
    auto *mr = static_cast<MemReader *>(opaque);
    if (!mr || mr->pos >= mr->size) return AVERROR_EOF;
    const size_t avail = mr->size - mr->pos;
    const size_t n = std::min<size_t>(avail, size_t(std::max(0, buf_size)));
    if (n == 0) return AVERROR_EOF;
    std::memcpy(dst, mr->buf + mr->pos, n);
    mr->pos += n;
    return int(n);
}

int64_t mem_seek_packet(void *opaque, int64_t offset, int whence) {
    auto *mr = static_cast<MemReader *>(opaque);
    if (!mr) return -1;
    if (whence == AVSEEK_SIZE) return int64_t(mr->size);
    int64_t target = 0;
    if (whence == SEEK_SET) target = offset;
    else if (whence == SEEK_CUR) target = int64_t(mr->pos) + offset;
    else if (whence == SEEK_END) target = int64_t(mr->size) + offset;
    else return -1;
    if (target < 0 || size_t(target) > mr->size) return -1;
    mr->pos = size_t(target);
    return target;
}

} // namespace

struct XvagStreamDecoder::Impl {
    std::vector<uint8_t> data;
    MemReader reader{};
    AVIOContext *avio = nullptr;
    AVFormatContext *fmt = nullptr;
    AVCodecContext *codec = nullptr;
    SwrContext *swr = nullptr;
    AVPacket *pkt = nullptr;
    AVFrame *frame = nullptr;
    int stream_idx = -1;
    bool eof_sent = false;
    uint16_t out_channels = 2;

    ~Impl() { reset(); }

    void reset_decoder() {
        if (pkt) av_packet_free(&pkt);
        if (frame) av_frame_free(&frame);
        if (swr) swr_free(&swr);
        if (codec) avcodec_free_context(&codec);
        if (fmt) avformat_close_input(&fmt);
        if (avio) {
            av_freep(&avio->buffer);
            avio_context_free(&avio);
        }
        stream_idx = -1;
        eof_sent = false;
    }

    void reset() {
        reset_decoder();
        data.clear();
    }

    bool init_ffmpeg_from_riff(size_t riff_offset) {
        reset_decoder();
        if (riff_offset >= data.size()) return false;

        reader.buf = data.data() + riff_offset;
        reader.size = data.size() - riff_offset;
        reader.pos = 0;

        constexpr int kAvioBufSize = 16384;
        auto *avio_buf = static_cast<uint8_t *>(av_malloc(kAvioBufSize));
        if (!avio_buf) return false;

        avio = avio_alloc_context(avio_buf, kAvioBufSize, 0, &reader, mem_read_packet, nullptr, mem_seek_packet);
        if (!avio) {
            av_free(avio_buf);
            return false;
        }

        fmt = avformat_alloc_context();
        if (!fmt) return false;
        fmt->pb = avio;
        fmt->flags |= AVFMT_FLAG_CUSTOM_IO;

        if (avformat_open_input(&fmt, nullptr, nullptr, nullptr) < 0) return false;
        if (avformat_find_stream_info(fmt, nullptr) < 0) return false;

        const AVCodec *dec = nullptr;
        stream_idx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, &dec, 0);
        if (stream_idx < 0 || !dec) return false;

        AVStream *st = fmt->streams[stream_idx];
        codec = avcodec_alloc_context3(dec);
        if (!codec) return false;
        if (avcodec_parameters_to_context(codec, st->codecpar) < 0) return false;
        if (avcodec_open2(codec, dec, nullptr) < 0) return false;

        out_channels = (codec->ch_layout.nb_channels <= 1) ? 1u : 2u;
        AVChannelLayout out_layout{};
        av_channel_layout_default(&out_layout, int(out_channels));
        if (swr_alloc_set_opts2(&swr,
                                &out_layout, AV_SAMPLE_FMT_S16, codec->sample_rate,
                                &codec->ch_layout, codec->sample_fmt, codec->sample_rate,
                                0, nullptr) < 0 ||
            !swr || swr_init(swr) < 0) {
            av_channel_layout_uninit(&out_layout);
            return false;
        }
        av_channel_layout_uninit(&out_layout);

        pkt = av_packet_alloc();
        frame = av_frame_alloc();
        return pkt != nullptr && frame != nullptr;
    }
};

XvagStreamDecoder::XvagStreamDecoder() = default;
XvagStreamDecoder::~XvagStreamDecoder() { close(); }

bool XvagStreamDecoder::is_open() const { return m_impl && m_impl->codec != nullptr; }

void XvagStreamDecoder::close() {
    if (m_impl) {
        m_impl->reset();
        m_impl.reset();
    }
    m_sample_rate = 0;
    m_channels = 0;
}

void XvagStreamDecoder::rewind() {
    if (!is_open()) return;
    if (av_seek_frame(m_impl->fmt, m_impl->stream_idx, 0, AVSEEK_FLAG_BYTE) >= 0) {
        avcodec_flush_buffers(m_impl->codec);
        m_impl->eof_sent = false;
    }
}

bool XvagStreamDecoder::open(const char *path_or_guest_path) {
    close();
    if (!path_or_guest_path || !*path_or_guest_path) return false;

    char translated[1024]{};
    const char *host_path = path_or_guest_path;
    if (path_or_guest_path[0] == '/' &&
        runtime_file_translate(path_or_guest_path, translated, sizeof(translated)) == 0 &&
        translated[0] != '\0') {
        host_path = translated;
    }

    FILE *f = std::fopen(host_path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    const long fsize = std::ftell(f);
    if (fsize < 0x74) {
        std::fclose(f);
        return false;
    }
    std::fseek(f, 0, SEEK_SET);

    auto impl = std::make_unique<Impl>();
    impl->data.resize(size_t(fsize));
    const size_t rd = std::fread(impl->data.data(), 1, impl->data.size(), f);
    std::fclose(f);
    if (rd != impl->data.size()) return false;
    if (std::memcmp(impl->data.data(), "XVAG", 4) != 0) return false;

    const uint32_t hdr_size = read_le32(impl->data.data() + 4);
    if (hdr_size < 0x60 || hdr_size >= impl->data.size()) return false;

    size_t riff_offset = SIZE_MAX;
    const size_t scan_lim = std::min(impl->data.size(), size_t(hdr_size) + 4096);
    for (size_t p = hdr_size; p + 12 <= scan_lim; ++p) {
        if (std::memcmp(impl->data.data() + p, "RIFF", 4) == 0 &&
            std::memcmp(impl->data.data() + p + 8, "WAVE", 4) == 0) {
            riff_offset = p;
            break;
        }
    }
    if (riff_offset == SIZE_MAX) return false;
    if (!impl->init_ffmpeg_from_riff(riff_offset)) return false;

    m_sample_rate = uint32_t(impl->codec->sample_rate);
    m_channels = impl->out_channels;
    m_impl = std::move(impl);
    return m_sample_rate > 0 && m_channels > 0;
}

bool XvagStreamDecoder::read_pcm(std::vector<int16_t> &pcm_out, size_t max_superframes, bool loop) {
    pcm_out.clear();
    if (!is_open() || max_superframes == 0) return false;

    size_t frames_decoded = 0;
    while (frames_decoded < max_superframes) {
        const int rx = avcodec_receive_frame(m_impl->codec, m_impl->frame);
        if (rx == 0) {
            const int in_samples = m_impl->frame->nb_samples;
            const int out_cap = swr_get_out_samples(m_impl->swr, in_samples);
            if (out_cap > 0) {
                const size_t base = pcm_out.size();
                pcm_out.resize(base + size_t(out_cap) * size_t(m_channels));
                uint8_t *out_ptr = reinterpret_cast<uint8_t *>(pcm_out.data() + base);
                const int converted = swr_convert(
                    m_impl->swr, &out_ptr, out_cap,
                    const_cast<const uint8_t **>(m_impl->frame->extended_data), in_samples);
                if (converted >= 0) {
                    pcm_out.resize(base + size_t(converted) * size_t(m_channels));
                } else {
                    pcm_out.resize(base);
                }
            }
            av_frame_unref(m_impl->frame);
            ++frames_decoded;
            continue;
        }
        if (rx == AVERROR_EOF) {
            if (!loop) break;
            rewind();
            if (!pcm_out.empty()) break;
            continue;
        }
        if (rx != AVERROR(EAGAIN)) break;

        if (m_impl->eof_sent) {
            if (!loop) break;
            rewind();
            if (!pcm_out.empty()) break;
            continue;
        }

        int rd = 0;
        while ((rd = av_read_frame(m_impl->fmt, m_impl->pkt)) >= 0) {
            if (m_impl->pkt->stream_index == m_impl->stream_idx) {
                const int sx = avcodec_send_packet(m_impl->codec, m_impl->pkt);
                av_packet_unref(m_impl->pkt);
                if (sx < 0 && sx != AVERROR(EAGAIN)) return !pcm_out.empty();
                break;
            }
            av_packet_unref(m_impl->pkt);
        }
        if (rd < 0) {
            m_impl->eof_sent = true;
            avcodec_send_packet(m_impl->codec, nullptr);
        }
    }
    return !pcm_out.empty();
}

const char *u2_native_ResolveLevelMusicPath(const char *package_name) {
    if (!package_name || !*package_name || std::strcmp(package_name, "menu-temple") == 0) {
        return "/app0/u2data/build/main/sound1/music/534_NatesTheme_U3.xvag";
    }
    if (std::strcmp(package_name, "con-1-start") == 0 || std::strcmp(package_name, "con-2-mid") == 0) {
        return "/app0/u2data/build/main/sound1/music/079_TrainRun.xvag";
    }
    if (std::strcmp(package_name, "museum-courtyard-1") == 0) {
        return "/app0/u2data/build/main/sound1/music/078_Stealth.xvag";
    }
    if (std::strcmp(package_name, "gompa-entrance") == 0) {
        return "/app0/u2data/build/main/sound1/music/064_LongGompa.xvag";
    }
    if (std::strcmp(package_name, "dig-01-approach") == 0) {
        return "/app0/u2data/build/main/sound1/music/082_DigSiteCombat.xvag";
    }
    return "/app0/u2data/build/main/sound1/music/086_TempleExplore.xvag";
}

const char *u2_native_ResolveMovieAudioPath(const char *movie_name_or_path) {
    if (!movie_name_or_path || !*movie_name_or_path) return nullptr;
    if (std::strstr(movie_name_or_path, "intro-cliffhanger") != nullptr) {
        return "/app0/u2data/build/main/sound1/streams/cliffhanger-audio-v1-18fr.xvag";
    }
    return nullptr;
}

} // namespace u2::engine
