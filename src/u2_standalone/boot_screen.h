#pragma once

#include "../gpu/third_party/miniz/miniz.h"
#include "../src/runtime.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace u2::standalone {

inline uint64_t psarc_be(const uint8_t *p, size_t n) {
    uint64_t v = 0;
    for (size_t i = 0; i < n; ++i) v = (v << 8) | p[i];
    return v;
}

inline uint32_t dds_le32(const uint8_t *p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

inline uint16_t dds_le16(const uint8_t *p) {
    uint16_t v = 0;
    std::memcpy(&v, p, 2);
    return v;
}

// Extract a named entry from a PSARC v1.4 zlib archive (e.g. "/app0/u2data/build/main/bin.psarc").
// On failure, *out is left untouched.
inline bool u2_native_ExtractPsarcEntry(const char *psarc_virtual_path,
                                        std::string_view entry_name,
                                        std::vector<uint8_t> *out) {
    if (!psarc_virtual_path || !psarc_virtual_path[0] || entry_name.empty() || !out) return false;
    constexpr uint64_t kMaxArchiveBytes = 512ull * 1024ull * 1024ull;
    constexpr uint64_t kMaxEntryBytes   = 32ull * 1024ull * 1024ull;

    const int fd = int(runtime_file_open(psarc_virtual_path, 0, 0));
    if (fd < 0) return false;
    struct FdGuard {
        int f;
        ~FdGuard() { if (f >= 0) runtime_file_close(f); }
    } guard{fd};

    const int64_t file_size = runtime_file_lseek(fd, 0, 2);
    if (file_size < 32 || uint64_t(file_size) > kMaxArchiveBytes) return false;

    uint8_t header[32]{};
    if (runtime_file_pread(fd, header, sizeof(header), 0) != int64_t(sizeof(header))) return false;
    if (std::memcmp(header, "PSAR", 4) != 0 || std::memcmp(header + 8, "zlib", 4) != 0) return false;

    const uint32_t toc_len    = uint32_t(psarc_be(header + 12, 4));
    const uint32_t entry_sz   = uint32_t(psarc_be(header + 16, 4));
    const uint32_t num_entries = uint32_t(psarc_be(header + 20, 4));
    const uint32_t block_sz   = uint32_t(psarc_be(header + 24, 4));
    if (toc_len < 32 || toc_len > 32u * 1024u * 1024u || entry_sz != 30 ||
        num_entries < 2 || block_sz == 0 || block_sz > 1024u * 1024u ||
        uint64_t(num_entries) * 30ull + 32ull > toc_len || toc_len > uint64_t(file_size)) {
        return false;
    }

    std::vector<uint8_t> toc(size_t(toc_len - 32u));
    if (runtime_file_pread(fd, toc.data(), toc.size(), 32) != int64_t(toc.size())) return false;

    const size_t block_table_off = size_t(num_entries) * 30u;
    const size_t num_blocks = (toc.size() - block_table_off) / 2u;

    auto extract_index = [&](uint32_t idx, std::vector<uint8_t> &dest) -> bool {
        if (idx >= num_entries) return false;
        const uint8_t *e = toc.data() + size_t(idx) * 30u;
        const uint32_t first_block = uint32_t(psarc_be(e + 16, 4));
        const uint64_t usize       = psarc_be(e + 20, 5);
        const uint64_t foff        = psarc_be(e + 25, 5);
        if (usize == 0 || usize > kMaxEntryBytes || foff < toc_len || foff >= uint64_t(file_size)) return false;

        dest.clear();
        dest.reserve(size_t(usize));
        std::vector<uint8_t> compressed_buf;
        std::vector<uint8_t> uncompressed_buf(block_sz);

        uint64_t cur_off = foff;
        size_t bi = first_block;
        while (dest.size() < usize) {
            if (bi >= num_blocks) return false;
            const uint16_t zs = uint16_t(psarc_be(toc.data() + block_table_off + bi * 2u, 2));
            ++bi;
            const size_t rem = size_t(std::min<uint64_t>(block_sz, usize - dest.size()));
            if (zs == 0) {
                if (cur_off + rem > uint64_t(file_size)) return false;
                const size_t old_sz = dest.size();
                dest.resize(old_sz + rem);
                if (runtime_file_pread(fd, dest.data() + old_sz, rem, int64_t(cur_off)) != int64_t(rem)) return false;
                cur_off += rem;
            } else {
                if (cur_off + zs > uint64_t(file_size)) return false;
                compressed_buf.resize(zs);
                if (runtime_file_pread(fd, compressed_buf.data(), zs, int64_t(cur_off)) != int64_t(zs)) return false;
                cur_off += zs;
                const bool is_zlib = (zs >= 2 && compressed_buf[0] == 0x78u &&
                                      (compressed_buf[1] == 0x01u || compressed_buf[1] == 0x9cu || compressed_buf[1] == 0xdau));
                if (is_zlib) {
                    mz_ulong dst_len = mz_ulong(uncompressed_buf.size());
                    if (mz_uncompress(uncompressed_buf.data(), &dst_len,
                                      compressed_buf.data(), mz_ulong(compressed_buf.size())) != MZ_OK) {
                        return false;
                    }
                    const size_t copy_n = std::min<size_t>(size_t(dst_len), rem);
                    dest.insert(dest.end(), uncompressed_buf.begin(), uncompressed_buf.begin() + ptrdiff_t(copy_n));
                } else {
                    const size_t copy_n = std::min<size_t>(compressed_buf.size(), rem);
                    dest.insert(dest.end(), compressed_buf.begin(), compressed_buf.begin() + ptrdiff_t(copy_n));
                }
            }
        }
        return dest.size() == usize;
    };

    std::vector<uint8_t> manifest_bytes;
    if (!extract_index(0, manifest_bytes)) return false;

    const std::string_view manifest(reinterpret_cast<const char *>(manifest_bytes.data()), manifest_bytes.size());
    size_t pos = 0;
    uint32_t idx = 1;
    while (pos <= manifest.size() && idx < num_entries) {
        size_t nl = manifest.find('\n', pos);
        if (nl == std::string_view::npos) nl = manifest.size();
        std::string_view line = manifest.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (!line.empty() && line.front() == '/') line.remove_prefix(1);
        std::string_view target = entry_name;
        if (!target.empty() && target.front() == '/') target.remove_prefix(1);
        if (line == target) {
            std::vector<uint8_t> result;
            if (!extract_index(idx, result)) return false;
            *out = std::move(result);
            return true;
        }
        if (nl == manifest.size()) break;
        pos = nl + 1;
        ++idx;
    }
    return false;
}

// Decode a standard DDS DXT1/BC1 image (128-byte header + BC1 blocks) into RGBA8888.
inline bool u2_native_DecodeDdsDxt1ToRgba(const uint8_t *dds,
                                          size_t size,
                                          uint32_t *out_w,
                                          uint32_t *out_h,
                                          std::vector<uint8_t> *out_rgba) {
    if (!dds || size < 128 || !out_w || !out_h || !out_rgba) return false;
    if (std::memcmp(dds, "DDS ", 4) != 0) return false;
    if (dds_le32(dds + 4) != 124u) return false;
    const uint32_t height = dds_le32(dds + 12);
    const uint32_t width  = dds_le32(dds + 16);
    if (width == 0 || height == 0 || width > 8192u || height > 8192u ||
        (width % 4u) != 0 || (height % 4u) != 0) {
        return false;
    }
    if (std::memcmp(dds + 84, "DXT1", 4) != 0) return false;

    const size_t bx_count = width / 4u;
    const size_t by_count = height / 4u;
    const size_t expected_payload = bx_count * by_count * 8u;
    if (size < 128u + expected_payload) return false;

    std::vector<uint8_t> rgba(size_t(width) * size_t(height) * 4u, 0u);
    auto rgb565 = [](uint16_t c, uint8_t out[4]) {
        const uint8_t r = uint8_t((c >> 11) & 31u);
        const uint8_t g = uint8_t((c >> 5) & 63u);
        const uint8_t b = uint8_t(c & 31u);
        out[0] = uint8_t((r << 3) | (r >> 2));
        out[1] = uint8_t((g << 2) | (g >> 4));
        out[2] = uint8_t((b << 3) | (b >> 2));
        out[3] = 255u;
    };

    const uint8_t *src = dds + 128;
    for (size_t by = 0; by < by_count; ++by) {
        for (size_t bx = 0; bx < bx_count; ++bx) {
            const uint16_t c0 = dds_le16(src);
            const uint16_t c1 = dds_le16(src + 2);
            const uint32_t bits = dds_le32(src + 4);
            src += 8;

            uint8_t pal[4][4]{};
            rgb565(c0, pal[0]);
            rgb565(c1, pal[1]);
            if (c0 > c1) {
                for (int k = 0; k < 3; ++k) {
                    pal[2][k] = uint8_t((2u * pal[0][k] + pal[1][k]) / 3u);
                    pal[3][k] = uint8_t((pal[0][k] + 2u * pal[1][k]) / 3u);
                }
                pal[2][3] = 255u;
                pal[3][3] = 255u;
            } else {
                for (int k = 0; k < 3; ++k) {
                    pal[2][k] = uint8_t((pal[0][k] + pal[1][k]) / 2u);
                    pal[3][k] = 0u;
                }
                pal[2][3] = 255u;
                pal[3][3] = 0u;
            }

            for (size_t py = 0; py < 4u; ++py) {
                const size_t y = by * 4u + py;
                for (size_t px = 0; px < 4u; ++px) {
                    const size_t x = bx * 4u + px;
                    const uint32_t idx = (bits >> (2u * (py * 4u + px))) & 3u;
                    uint8_t *dst = rgba.data() + (y * width + x) * 4u;
                    dst[0] = pal[idx][0];
                    dst[1] = pal[idx][1];
                    dst[2] = pal[idx][2];
                    dst[3] = pal[idx][3];
                }
            }
        }
    }

    *out_w = width;
    *out_h = height;
    *out_rgba = std::move(rgba);
    return true;
}

// Native loading screen backed by bin.psarc boot1/coin.dds (32x 128x128 spinning dagger/coin)
// and optional boot1/j1hd.dds backdrop.
class U2NativeLoadingScreen {
public:
    ~U2NativeLoadingScreen() { reset(); }

    void reset() {
        if (m_coin_tex) { SDL_DestroyTexture(m_coin_tex); m_coin_tex = nullptr; }
        if (m_backdrop_tex) { SDL_DestroyTexture(m_backdrop_tex); m_backdrop_tex = nullptr; }
        m_coin_w = m_coin_h = m_frame_count = 0;
        m_backdrop_w = m_backdrop_h = 0;
    }

    bool load(SDL_Renderer *renderer,
              const char *bin_psarc_path = "/app0/u2data/build/main/bin.psarc") {
        reset();
        if (!renderer) return false;
        std::vector<uint8_t> dds, rgba;
        uint32_t w = 0, h = 0;
        if (!u2_native_ExtractPsarcEntry(bin_psarc_path, "boot1/coin.dds", &dds) ||
            !u2_native_DecodeDdsDxt1ToRgba(dds.data(), dds.size(), &w, &h, &rgba) ||
            h == 0 || (w % h) != 0) {
            return false;
        }
        // DXT1 coin sprite uses black background; convert near-black pixels to transparent for clean overlay.
        for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
            const uint8_t mx = std::max({rgba[i], rgba[i + 1], rgba[i + 2]});
            if (mx < 12u) rgba[i + 3] = 0u;
        }
        m_coin_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, int(w), int(h));
        if (!m_coin_tex) return false;
        SDL_SetTextureBlendMode(m_coin_tex, SDL_BLENDMODE_BLEND);
        SDL_UpdateTexture(m_coin_tex, nullptr, rgba.data(), int(w * 4u));
        m_coin_w = w;
        m_coin_h = h;
        m_frame_count = w / h;

        // Optional journal backdrop (boot1/j1hd.dds)
        std::vector<uint8_t> bg_dds, bg_rgba;
        uint32_t bw = 0, bh = 0;
        if (u2_native_ExtractPsarcEntry(bin_psarc_path, "boot1/j1hd.dds", &bg_dds) &&
            u2_native_DecodeDdsDxt1ToRgba(bg_dds.data(), bg_dds.size(), &bw, &bh, &bg_rgba)) {
            m_backdrop_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, int(bw), int(bh));
            if (m_backdrop_tex) {
                SDL_UpdateTexture(m_backdrop_tex, nullptr, bg_rgba.data(), int(bw * 4u));
                m_backdrop_w = bw;
                m_backdrop_h = bh;
            }
        }
        return true;
    }

    bool ready() const noexcept { return m_coin_tex != nullptr && m_frame_count > 0; }
    uint32_t frame_count() const noexcept { return m_frame_count; }

    void render(SDL_Renderer *renderer, float elapsed_sec, bool draw_backdrop) const {
        if (!renderer || !ready()) return;
        if (draw_backdrop) {
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            if (m_backdrop_tex) {
                const SDL_FRect dst{0.0f, 0.0f, 1920.0f, 1080.0f};
                SDL_RenderTexture(renderer, m_backdrop_tex, nullptr, &dst);
            }
        }
        const uint32_t frame = uint32_t(elapsed_sec * 24.0f) % m_frame_count;
        const SDL_FRect src{float(frame * m_coin_h), 0.0f, float(m_coin_h), float(m_coin_h)};
        const SDL_FRect dst{1920.0f - 180.0f, 1080.0f - 180.0f, 112.0f, 112.0f};
        SDL_RenderTexture(renderer, m_coin_tex, &src, &dst);
    }

private:
    SDL_Texture *m_coin_tex{nullptr};
    SDL_Texture *m_backdrop_tex{nullptr};
    uint32_t m_coin_w{0};
    uint32_t m_coin_h{0};
    uint32_t m_frame_count{0};
    uint32_t m_backdrop_w{0};
    uint32_t m_backdrop_h{0};
};

} // namespace u2::standalone
