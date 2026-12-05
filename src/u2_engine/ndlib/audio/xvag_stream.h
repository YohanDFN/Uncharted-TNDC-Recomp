#pragma once

#include <cstdint>
#include <memory>
#include <vector>

namespace u2::engine {

class XvagStreamDecoder {
public:
    XvagStreamDecoder();
    ~XvagStreamDecoder();

    XvagStreamDecoder(const XvagStreamDecoder &) = delete;
    XvagStreamDecoder &operator=(const XvagStreamDecoder &) = delete;

    bool open(const char *path_or_guest_path);
    void close();
    void rewind();

    bool is_open() const;
    uint32_t sample_rate() const { return m_sample_rate; }
    uint16_t channels() const { return m_channels; }

    // Decodes up to max_superframes ATRAC9 superframes into interleaved PCM16.
    // Returns false when EOF is reached (if loop == false) or on error.
    bool read_pcm(std::vector<int16_t> &pcm_out, size_t max_superframes = 16, bool loop = false);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    uint32_t m_sample_rate{0};
    uint16_t m_channels{0};
};

const char *u2_native_ResolveLevelMusicPath(const char *package_name);
const char *u2_native_ResolveMovieAudioPath(const char *movie_name_or_path);

} // namespace u2::engine
