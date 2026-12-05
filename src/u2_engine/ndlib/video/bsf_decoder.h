#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace u2::engine {

class BsfVideoDecoder {
public:
    BsfVideoDecoder();
    ~BsfVideoDecoder();

    BsfVideoDecoder(const BsfVideoDecoder &) = delete;
    BsfVideoDecoder &operator=(const BsfVideoDecoder &) = delete;

    bool open(const char *path_or_guest_path);
    void close();

    bool is_open() const;
    int width() const { return m_width; }
    int height() const { return m_height; }
    double fps() const { return m_fps; }

    // Decodes the next frame as tightly-packed RGBA32 (width * height * 4 bytes).
    // Returns false on EOF or error.
    bool next_frame(std::vector<uint8_t> &rgba_out);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    int m_width{0};
    int m_height{0};
    double m_fps{30.0};
};

} // namespace u2::engine
