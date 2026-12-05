#include "u2_asset_export/texture_exporter.h"

#include "ndlib/io/package_manager.h"
#include "miniz.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

extern "C" {
int runtime_file_open(const char *path, int flags, int mode);
int64_t runtime_file_lseek(int fd, int64_t offset, int whence);
int64_t runtime_file_pread(int fd, void *buf, size_t count, int64_t offset);
int runtime_file_close(int fd);
}

namespace {

void write_be32(std::vector<uint8_t> &dst, uint32_t v) {
    dst.push_back(uint8_t((v >> 24) & 0xFF));
    dst.push_back(uint8_t((v >> 16) & 0xFF));
    dst.push_back(uint8_t((v >> 8) & 0xFF));
    dst.push_back(uint8_t(v & 0xFF));
}

void write_le32(std::vector<uint8_t> &dst, uint32_t v) {
    dst.push_back(uint8_t(v & 0xFF));
    dst.push_back(uint8_t((v >> 8) & 0xFF));
    dst.push_back(uint8_t((v >> 16) & 0xFF));
    dst.push_back(uint8_t((v >> 24) & 0xFF));
}

void append_png_chunk(std::vector<uint8_t> &out, const char type[4], const uint8_t *data, size_t len) {
    write_be32(out, uint32_t(len));
    const size_t type_pos = out.size();
    out.insert(out.end(), type, type + 4);
    if (len && data) out.insert(out.end(), data, data + len);
    const mz_ulong crc = mz_crc32(MZ_CRC32_INIT, out.data() + type_pos, 4 + len);
    write_be32(out, uint32_t(crc));
}

uint32_t dxgi_format_for_u2(uint32_t format) {
    switch (format) {
        case 71: return 71; // DXGI_FORMAT_BC1_UNORM
        case 72: return 72; // DXGI_FORMAT_BC1_UNORM_SRGB
        case 77: return 77; // DXGI_FORMAT_BC3_UNORM
        case 78: return 78; // DXGI_FORMAT_BC3_UNORM_SRGB
        case 80: return 80; // DXGI_FORMAT_BC4_UNORM
        case 83: return 83; // DXGI_FORMAT_BC5_UNORM
        case 87: return 87; // DXGI_FORMAT_B8G8R8A8_UNORM
        case 91: return 91; // DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
        default: return 0;
    }
}

std::string sanitize_filename(const std::string &raw, size_t idx) {
    std::string out = raw;
    if (out.empty()) out = "tex_" + std::to_string(idx);
    for (char &c : out) {
        if (c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            c = '_';
        }
    }
    return out;
}

bool write_binary_file(const std::filesystem::path &path, const uint8_t *data, size_t size) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream fp(path, std::ios::binary | std::ios::trunc);
    if (!fp) return false;
    fp.write(reinterpret_cast<const char *>(data), std::streamsize(size));
    return fp.good();
}

} // namespace

bool u2_export_EncodePngRgba(const U2NativeTexturePixels &pixels,
                             std::vector<uint8_t> *out_png) {
    if (!out_png || !pixels.width || !pixels.height ||
        pixels.rgba.size() != size_t(pixels.width) * pixels.height) {
        return false;
    }
    try {
        const size_t row_bytes = size_t(pixels.width) * 4 + 1;
        std::vector<uint8_t> raw(row_bytes * pixels.height);
        for (uint32_t y = 0; y < pixels.height; ++y) {
            uint8_t *dst = raw.data() + size_t(y) * row_bytes;
            dst[0] = 0; // Filter type 0 (None)
            const uint32_t *src = pixels.rgba.data() + size_t(y) * pixels.width;
            for (uint32_t x = 0; x < pixels.width; ++x) {
                const uint32_t c = src[x];
                dst[1 + x * 4 + 0] = uint8_t(c & 0xFF);
                dst[1 + x * 4 + 1] = uint8_t((c >> 8) & 0xFF);
                dst[1 + x * 4 + 2] = uint8_t((c >> 16) & 0xFF);
                dst[1 + x * 4 + 3] = uint8_t((c >> 24) & 0xFF);
            }
        }
        mz_ulong comp_len = mz_compressBound(mz_ulong(raw.size()));
        std::vector<uint8_t> comp(comp_len);
        if (mz_compress2(comp.data(), &comp_len, raw.data(), mz_ulong(raw.size()), MZ_BEST_SPEED) != MZ_OK) {
            return false;
        }

        std::vector<uint8_t> png;
        const uint8_t sig[8]{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
        png.insert(png.end(), sig, sig + 8);

        std::vector<uint8_t> ihdr;
        write_be32(ihdr, pixels.width);
        write_be32(ihdr, pixels.height);
        ihdr.push_back(8); // bit depth
        ihdr.push_back(6); // RGBA
        ihdr.push_back(0); // compression
        ihdr.push_back(0); // filter
        ihdr.push_back(0); // interlace
        append_png_chunk(png, "IHDR", ihdr.data(), ihdr.size());
        append_png_chunk(png, "IDAT", comp.data(), size_t(comp_len));
        append_png_chunk(png, "IEND", nullptr, 0);
        *out_png = std::move(png);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_export_WritePngRgba(const std::filesystem::path &out_path,
                            const U2NativeTexturePixels &pixels) {
    std::vector<uint8_t> png;
    return u2_export_EncodePngRgba(pixels, &png) &&
           write_binary_file(out_path, png.data(), png.size());
}

bool u2_export_WriteDds(const std::filesystem::path &out_path,
                        const U2NativeTexturePreview &tex) {
    const uint32_t dxgi = dxgi_format_for_u2(tex.format);
    if (!dxgi || tex.resident_blocks.empty()) {
        return false;
    }
    std::vector<uint8_t> linear;
    if (!u2_native_UnswizzleThinToLinear(&linear, tex.format, tex.width, tex.height,
                                         tex.resident_blocks.data(), tex.resident_blocks.size())) {
        return false;
    }
    std::vector<uint8_t> dds;
    dds.reserve(148 + linear.size());
    const char magic[4]{'D', 'D', 'S', ' '};
    dds.insert(dds.end(), magic, magic + 4);
    write_le32(dds, 124);       // dwSize
    write_le32(dds, 0x00001007); // CAPS | HEIGHT | WIDTH | PIXELFORMAT
    write_le32(dds, tex.height);
    write_le32(dds, tex.width);
    write_le32(dds, uint32_t(linear.size())); // dwPitchOrLinearSize
    write_le32(dds, 0);         // dwDepth
    write_le32(dds, 1);         // dwMipMapCount
    for (int i = 0; i < 11; ++i) write_le32(dds, 0);
    // DDS_PIXELFORMAT (32 bytes) -> DX10
    write_le32(dds, 32);
    write_le32(dds, 0x4); // DDPF_FOURCC
    const char dx10[4]{'D', 'X', '1', '0'};
    dds.insert(dds.end(), dx10, dx10 + 4);
    for (int i = 0; i < 5; ++i) write_le32(dds, 0);
    write_le32(dds, 0x1000); // DDSCAPS_TEXTURE
    for (int i = 0; i < 4; ++i) write_le32(dds, 0);
    // DDS_HEADER_DXT10 (20 bytes)
    write_le32(dds, dxgi);
    write_le32(dds, 3); // D3D10_RESOURCE_DIMENSION_TEXTURE2D
    write_le32(dds, 0); // miscFlag
    write_le32(dds, 1); // arraySize
    write_le32(dds, 0); // miscFlags2
    dds.insert(dds.end(), linear.begin(), linear.end());
    return write_binary_file(out_path, dds.data(), dds.size());
}

bool u2_export_ExtractPakTextures(const char *pak_guest_path,
                                  const char *out_dir,
                                  U2AssetTextureExportStats *stats,
                                  bool only_if_missing) {
    if (!pak_guest_path || !*pak_guest_path || !out_dir || !*out_dir) return false;
    U2AssetTextureExportStats local_stats;
    U2AssetTextureExportStats *st = stats ? stats : &local_stats;

    const std::string pak_stem = std::filesystem::path(pak_guest_path).stem().string();
    // Use PackageMgr request when possible to reuse full relocation + VRAM + texture table decoding.
    if (!u2_cpp_PackageMgr_RequestPackage(nullptr, pak_stem.c_str())) {
        ++st->paks_failed;
        return false;
    }
    ++st->paks_scanned;
    const U2NativePackageInfo *info = u2_cpp_PackageMgr_FindNativeRequest(pak_stem.c_str());
    if (!info || !info->texture_table_loaded) return true;

    static const char *kDicts[] = {
        "chunk-21-tstrm", "chunk-21-tstrm-1", "chunk-22-tstrm", "chunk-23-tstrm",
        "common-tstrm", "common-tstrm-1", "common-tstrm-2", "common-tstrm-3"
    };

    const std::filesystem::path pak_out = std::filesystem::path(out_dir) / pak_stem;
    for (uint32_t i = 0; i < info->texture_images; ++i) {
        U2NativeTexturePreview tex;
        if (!u2_cpp_PackageMgr_GetNativeTexturePreview(pak_stem.c_str(), i, &tex)) continue;
        ++st->textures_seen;
        const std::string pre_base = sanitize_filename(tex.resource_name, i);
        std::error_code ec;
        if (only_if_missing && std::filesystem::exists(pak_out / (pre_base + ".png"), ec)) continue;

        U2NativeTexturePreview upgraded;
        bool is_upgraded = false;
        if (!tex.cooked_name.empty()) {
            for (const char *dict : kDicts) {
                if (u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview(dict, tex.cooked_name.c_str(), &upgraded) &&
                    !upgraded.mipmaps.empty()) {
                    is_upgraded = true;
                    ++st->dictionary_upgraded;
                    break;
                }
            }
        }
        U2NativeTexturePreview src = is_upgraded ? upgraded : tex;
        const U2NativeTexturePixels *px = nullptr;
        if (is_upgraded && !src.mipmaps.empty()) px = &src.mipmaps[0];
        else if (!src.pixels.rgba.empty()) px = &src.pixels;
        else if (u2_native_DecodeResidentTextureForExport(&src)) px = &src.pixels;

        const std::string base = sanitize_filename(src.resource_name, i);
        if (px && u2_export_WritePngRgba(pak_out / (base + ".png"), *px)) {
            ++st->png_written;
        } else if (!px) {
            ++st->skipped_unsupported;
        }
        if (u2_export_WriteDds(pak_out / (base + ".dds"), src)) {
            ++st->dds_written;
        }
    }
    return true;
}

namespace {

uint32_t exp_le32(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
uint64_t exp_le64(const uint8_t *p) {
    return uint64_t(exp_le32(p)) | (uint64_t(exp_le32(p + 4)) << 32);
}

bool export_pak_stateless_missing(const char *guest_path, const char *out_dir,
                                  U2AssetTextureExportStats *st, bool only_if_missing) {
    const int fd = runtime_file_open(guest_path, 0, 0);
    if (fd < 0) return false;
    const int64_t file_size = runtime_file_lseek(fd, 0, 2);
    std::array<uint8_t, 0x18> prefix{};
    uint32_t page_count = 0, pt_off = 0;
    if (file_size < 0x18 ||
        runtime_file_pread(fd, prefix.data(), prefix.size(), 0) != int64_t(prefix.size()) ||
        !u2_cpp_PackageMgr_InspectHeader(prefix.data(), prefix.size(), uint64_t(file_size), &page_count, &pt_off) ||
        page_count < 2 || page_count > 64) {
        runtime_file_close(fd);
        return false;
    }
    std::vector<std::array<uint8_t, 12>> entries(page_count);
    for (uint32_t i = 0; i < page_count; ++i) {
        if (runtime_file_pread(fd, entries[i].data(), 12, uint64_t(pt_off) + uint64_t(i) * 12) != 12) {
            runtime_file_close(fd);
            return false;
        }
    }
    const uint32_t first_off = exp_le32(entries[0].data());
    constexpr uint32_t kBudget = 4 * 1024 * 1024;
    if (first_off < 0x18 || first_off > kBudget || first_off > uint64_t(file_size)) {
        runtime_file_close(fd);
        return false;
    }
    std::vector<uint8_t> header(first_off);
    if (runtime_file_pread(fd, header.data(), header.size(), 0) != int64_t(header.size())) {
        runtime_file_close(fd);
        return false;
    }
    std::vector<std::vector<uint8_t>> page_storage(page_count);
    uint64_t max_end = 0;
    for (uint32_t i = 0; i < page_count; ++i) {
        const uint32_t poff = exp_le32(entries[i].data());
        const uint32_t psize = exp_le32(entries[i].data() + 4);
        if (psize < 16 || psize > kBudget || poff > uint64_t(file_size) || psize > uint64_t(file_size) - poff) {
            runtime_file_close(fd);
            return false;
        }
        page_storage[i].resize(psize);
        if (runtime_file_pread(fd, page_storage[i].data(), psize, poff) != int64_t(psize) ||
            !u2_cpp_PackageMgr_CheckPage(entries[i].data(), 12, uint64_t(file_size), page_storage[i].data(), psize)) {
            runtime_file_close(fd);
            return false;
        }
        max_end = std::max(max_end, uint64_t(poff) + uint64_t(psize));
    }
    uint64_t vram_off = 0, vram_bytes = 0;
    if (!u2_cpp_PackageMgr_InspectVramExtent(header.data(), header.size(), uint64_t(file_size), &vram_off, &vram_bytes)) {
        const uint64_t rem = uint64_t(file_size) > max_end ? uint64_t(file_size) - max_end : 0;
        if (rem && header.size() >= 0x24 && rem == exp_le32(header.data() + 0x20) && rem <= 256ull * 1024 * 1024) {
            vram_off = max_end;
            vram_bytes = rem;
        }
    }
    if (!vram_bytes || vram_bytes > 256ull * 1024 * 1024) {
        runtime_file_close(fd);
        return true;
    }
    std::vector<uint8_t> vram_buf(static_cast<size_t>(vram_bytes));
    if (runtime_file_pread(fd, vram_buf.data(), vram_buf.size(), int64_t(vram_off)) != int64_t(vram_buf.size())) {
        runtime_file_close(fd);
        return false;
    }
    runtime_file_close(fd);

    // Relocate local + cross-page fixups using PackageMgr's RelocatePages when 2 pages,
    // or fallback to RequestPackage for multi-page.
    // Note: menu.pak has 2 pages, and pak22/actor27 with layers=2/tag=3 are read via RelocatePages or RequestPackage.
    if (page_count == 2) {
        bool reloc = false;
        if (!u2_cpp_PackageMgr_RelocatePages(header.data(), header.size(),
                                             page_storage[0].data(), page_storage[0].size(),
                                             page_storage[1].data(), page_storage[1].size(), &reloc) || !reloc) {
            return false;
        }
        const uint32_t root_idx = exp_le32(header.data() + 8);
        const uint32_t root_off = exp_le32(header.data() + 12);
        if (root_idx >= 2 || root_off + 0x28 > page_storage[root_idx].size()) return false;
        const uint8_t *root = page_storage[root_idx].data() + root_off;
        const uint32_t login_cnt = exp_le32(root + 0x20);
        const std::string pak_stem = std::filesystem::path(guest_path).stem().string();
        const std::filesystem::path pak_out = std::filesystem::path(out_dir) / pak_stem;
        for (uint32_t li = 0; li < login_cnt; ++li) {
            const uint32_t p_idx = exp_le32(root + 0x28 + li * 8);
            const uint32_t meta = exp_le32(root + 0x2C + li * 8);
            if (p_idx >= 2 || meta + 0x40 > page_storage[p_idx].size()) continue;
            const uint8_t *tp = page_storage[p_idx].data();
            const size_t tsz = page_storage[p_idx].size();
            const uint64_t tname_addr = exp_le64(tp + meta + 8);
            const auto base_addr = reinterpret_cast<uintptr_t>(tp);
            if (tname_addr < base_addr || tname_addr - base_addr >= tsz) continue;
            const char *tname = reinterpret_cast<const char *>(uintptr_t(tname_addr));
            if (std::strcmp(tname, "TEXTURE_TABLE") != 0) continue;

            std::vector<U2NativeTexturePreview> images;
            if (!u2_native_ReadTextureTablePreview(&images, tp, tsz, meta, vram_buf.data(), vram_buf.size())) {
                std::printf("[ExportMissing] ReadTextureTablePreview failed on %s (meta=0x%X vram=%zu)\n",
                            guest_path, meta, vram_buf.size());
                continue;
            }
            for (size_t i = 0; i < images.size(); ++i) {
                auto &tex = images[i];
                ++st->textures_seen;
                const std::string base = sanitize_filename(tex.resource_name, i);
                const auto png_p = pak_out / (base + ".png");
                const auto dds_p = pak_out / (base + ".dds");
                std::error_code ec;
                if (only_if_missing && std::filesystem::exists(png_p, ec)) continue;
                if (tex.pixels.rgba.empty()) u2_native_DecodeResidentTextureForExport(&tex);
                if (!tex.pixels.rgba.empty() && u2_export_WritePngRgba(png_p, tex.pixels)) {
                    ++st->png_written;
                } else if (tex.pixels.rgba.empty()) {
                    ++st->skipped_unsupported;
                }
                if ((!only_if_missing || !std::filesystem::exists(dds_p, ec)) &&
                    u2_export_WriteDds(dds_p, tex)) {
                    ++st->dds_written;
                }
            }
        }
    }
    return true;
}

} // namespace

bool u2_export_ExtractMissingTextures(const char *host_u2data_main_dir,
                                      const char *out_dir,
                                      U2AssetTextureExportStats *out_stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetTextureExportStats st;
    // 1. Extract menu.pak UI textures (excluded by RequestPackage)
    ++st.paks_scanned;
    export_pak_stateless_missing("/app0/u2data/build/main/pak22/ps4/menu.pak", out_dir, &st, false);

    // 2. Scan pak22/ps4 and actor27/ps4 for any PAKs containing layout_tag==3 or layers==2
    //    and extract only missing textures without touching existing PNGs.
    for (const char *sub : {"pak22/ps4", "actor27/ps4"}) {
        const std::filesystem::path dir = std::filesystem::path(host_u2data_main_dir) / sub;
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) continue;
        for (const auto &ent : std::filesystem::directory_iterator(dir, ec)) {
            if (ent.path().extension() != ".pak") continue;
            const std::string fname = ent.path().filename().string();
            if (fname == "menu.pak") continue;
            const std::string guest = std::string("/app0/u2data/build/main/") + sub + "/" + fname;
            U2NativePakSummary sum;
            if (!u2_native_InspectPakStateless(guest.c_str(), &sum)) continue;
            bool has_missing_type = false;
            for (const auto &td : sum.texture_descs) {
                if (td.layers == 2 || td.layout_tag == 3) { has_missing_type = true; break; }
            }
            if (!has_missing_type) continue;
            ++st.paks_scanned;
            if (sum.page_count == 2) {
                export_pak_stateless_missing(guest.c_str(), out_dir, &st, true);
            } else {
                if (u2_cpp_PackageMgr_GetNativeRequestCount() >= 56) {
                    u2_cpp_PackageMgr_ResetNativeRequestsForTests();
                }
                u2_export_ExtractPakTextures(guest.c_str(), out_dir, &st, true);
            }
        }
    }
    std::printf("[ExportMissingTextures] paks=%zu seen=%zu png=%zu dds=%zu skipped=%zu out='%s'\n",
                st.paks_scanned, st.textures_seen, st.png_written, st.dds_written, st.skipped_unsupported, out_dir);
    if (out_stats) *out_stats = st;
    return true;
}

bool u2_export_ExtractAllTextures(const char *host_u2data_main_dir,
                                  const char *out_dir,
                                  U2AssetTextureExportStats *out_stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetTextureExportStats total;
    for (const char *sub : {"pak22/ps4", "actor27/ps4"}) {
        const std::filesystem::path dir = std::filesystem::path(host_u2data_main_dir) / sub;
        std::error_code ec;
        if (!std::filesystem::is_directory(dir, ec)) continue;
        for (const auto &ent : std::filesystem::directory_iterator(dir, ec)) {
            if (ent.path().extension() != ".pak") continue;
            const std::string guest = std::string("/app0/u2data/build/main/") + sub + "/" +
                                      ent.path().filename().string();
            // Reset the 64-slot registry between batches so all 2,065 PAKs can be exported cleanly.
            if (u2_cpp_PackageMgr_GetNativeRequestCount() >= 56) {
                u2_cpp_PackageMgr_ResetNativeRequestsForTests();
            }
            u2_export_ExtractPakTextures(guest.c_str(), out_dir, &total);
        }
    }
    std::printf("[ExportTextures] paks=%zu failed=%zu seen=%zu png=%zu dds=%zu upgraded=%zu skipped=%zu out='%s'\n",
                total.paks_scanned, total.paks_failed, total.textures_seen,
                total.png_written, total.dds_written, total.dictionary_upgraded,
                total.skipped_unsupported, out_dir);
    if (out_stats) *out_stats = total;
    return total.paks_scanned > 0;
}
