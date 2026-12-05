#include "u2_asset_export/media_text_exporter.h"
#include "u2_asset_export/texture_exporter.h"
#include "ndlib/render/ngen/font_preview.h"
#include "ndlib/render/ngen/fx_preview.h"
#include "ndlib/render/ngen/menu_preview.h"
#include "third_party/LibAtrac9/C/src/libatrac9.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>

namespace {

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
uint32_t be32(const uint8_t *p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

void put_le16(std::vector<uint8_t> &b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}
void put_le32(std::vector<uint8_t> &b, uint32_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
    b.push_back(uint8_t((v >> 16) & 0xFF));
    b.push_back(uint8_t((v >> 24) & 0xFF));
}

bool read_file_bytes(const std::filesystem::path &path, std::vector<uint8_t> *out) {
    std::ifstream fp(path, std::ios::binary | std::ios::ate);
    if (!fp) return false;
    const auto sz = fp.tellg();
    if (sz <= 0) return false;
    out->resize(size_t(sz));
    fp.seekg(0);
    fp.read(reinterpret_cast<char *>(out->data()), sz);
    return fp.good();
}

bool write_bytes(const std::filesystem::path &path, const uint8_t *data, size_t size) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream fp(path, std::ios::binary | std::ios::trunc);
    if (!fp) return false;
    fp.write(reinterpret_cast<const char *>(data), std::streamsize(size));
    return fp.good();
}

bool write_wav_pcm16(const std::filesystem::path &path, uint32_t sample_rate,
                     uint16_t channels, const std::vector<int16_t> &pcm) {
    if (!sample_rate || !channels || pcm.empty()) return false;
    const uint32_t data_bytes = uint32_t(pcm.size() * sizeof(int16_t));
    std::vector<uint8_t> wav;
    wav.reserve(44 + data_bytes);
    wav.insert(wav.end(), {'R','I','F','F'});
    put_le32(wav, 36 + data_bytes);
    wav.insert(wav.end(), {'W','A','V','E','f','m','t',' '});
    put_le32(wav, 16);
    put_le16(wav, 1); // PCM
    put_le16(wav, channels);
    put_le32(wav, sample_rate);
    put_le32(wav, sample_rate * channels * 2);
    put_le16(wav, uint16_t(channels * 2));
    put_le16(wav, 16);
    wav.insert(wav.end(), {'d','a','t','a'});
    put_le32(wav, data_bytes);
    const auto *raw = reinterpret_cast<const uint8_t *>(pcm.data());
    wav.insert(wav.end(), raw, raw + data_bytes);
    return write_bytes(path, wav.data(), wav.size());
}

std::string json_esc(const std::string &s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
        } else out.push_back(char(c));
    }
    return out;
}

} // namespace

bool u2_export_DecodeXvagToWav(const std::filesystem::path &xvag_path,
                               const std::filesystem::path &wav_path) {
    std::vector<uint8_t> data;
    if (!read_file_bytes(xvag_path, &data) || data.size() < 0x74) return false;
    if (std::memcmp(data.data(), "XVAG", 4) != 0) return false;
    const uint32_t hdr_size = le32(data.data() + 4);
    if (hdr_size < 0x60 || hdr_size >= data.size()) return false;

    bool have_a9 = false;
    uint32_t codec = 0, channels = 0, sample_rate = 0;
    unsigned char cfg[4]{};
    for (size_t pos = 0x20; pos + 8 <= hdr_size;) {
        const uint32_t csz = le32(data.data() + pos + 4);
        if (pos + 8 + csz > hdr_size) break;
        if (std::memcmp(data.data() + pos, "fmat", 4) == 0 && csz >= 0x20) {
            channels = le32(data.data() + pos + 8);
            codec = le32(data.data() + pos + 12);
            sample_rate = le32(data.data() + pos + 28);
        } else if (std::memcmp(data.data() + pos, "a9in", 4) == 0 && csz >= 0x14) {
            std::memcpy(cfg, data.data() + pos + 16, 4);
            have_a9 = true;
        }
        pos += 8 + csz;
    }
    if (codec != 9 || !have_a9) return false;

    void *handle = Atrac9GetHandle();
    if (!handle) return false;
    if (Atrac9InitDecoder(handle, cfg) != 0) {
        Atrac9ReleaseHandle(handle);
        return false;
    }
    Atrac9CodecInfo info{};
    if (Atrac9GetCodecInfo(handle, &info) != 0 || info.channels <= 0 || info.frameSamples <= 0) {
        Atrac9ReleaseHandle(handle);
        return false;
    }
    (void)channels;
    const uint32_t out_rate = sample_rate ? sample_rate : uint32_t(info.samplingRate);

    std::vector<int16_t> pcm_all;
    std::vector<int16_t> frame_pcm(size_t(info.frameSamples) * size_t(info.channels));
    size_t stream_start = hdr_size;
    size_t stream_end = data.size();
    const size_t scan_lim = std::min(data.size(), size_t(hdr_size) + 4096);
    for (size_t p = hdr_size; p + 12 <= scan_lim; ++p) {
        if (std::memcmp(data.data() + p, "RIFF", 4) == 0 && std::memcmp(data.data() + p + 8, "WAVE", 4) == 0) {
            size_t rp = p + 12;
            while (rp + 8 <= data.size()) {
                const uint32_t rsz = le32(data.data() + rp + 4);
                if (std::memcmp(data.data() + rp, "data", 4) == 0) {
                    stream_start = rp + 8;
                    stream_end = std::min(data.size(), stream_start + size_t(rsz));
                    break;
                }
                rp += 8 + size_t(rsz) + (rsz & 1u);
            }
            break;
        }
    }
    const size_t sf_min = size_t(std::max(1, info.superframeSize));
    size_t at = stream_start;
    while (at + sf_min <= stream_end) {
        int used = 0;
        const int rc = Atrac9Decode(handle, data.data() + at, frame_pcm.data(), &used);
        if (rc != 0 || used <= 0) break;
        pcm_all.insert(pcm_all.end(), frame_pcm.begin(), frame_pcm.end());
        at += size_t(used);
    }
    Atrac9ReleaseHandle(handle);
    if (pcm_all.empty()) return false;
    return write_wav_pcm16(wav_path, out_rate, uint16_t(info.channels), pcm_all);
}

bool u2_export_DecodeVagToWav(const std::filesystem::path &vag_path,
                              const std::filesystem::path &wav_path) {
    std::vector<uint8_t> data;
    if (!read_file_bytes(vag_path, &data) || data.size() < 0x40) return false;
    if (std::memcmp(data.data(), "VAGp", 4) != 0) return false;
    const uint32_t sample_rate = be32(data.data() + 0x10);
    if (!sample_rate || sample_rate > 192000) return false;

    static constexpr double kF0[5]{0.0, 60.0 / 64.0, 115.0 / 64.0, 98.0 / 64.0, 122.0 / 64.0};
    static constexpr double kF1[5]{0.0, 0.0, -52.0 / 64.0, -55.0 / 64.0, -60.0 / 64.0};
    double s1 = 0.0, s2 = 0.0;
    std::vector<int16_t> pcm;
    for (size_t pos = 0x30; pos + 16 <= data.size(); pos += 16) {
        const uint8_t pred_shift = data[pos];
        const uint8_t flags = data[pos + 1];
        if (flags == 7) break;
        const int shift = pred_shift & 0x0F;
        const int pred = std::min(4, int(pred_shift >> 4));
        for (int i = 0; i < 14; ++i) {
            const uint8_t b = data[pos + 2 + i];
            for (int nib = 0; nib < 2; ++nib) {
                int s = (nib == 0) ? (b & 0x0F) : (b >> 4);
                if (s & 8) s -= 16;
                double sample = double(s << 12 >> shift) + s1 * kF0[pred] + s2 * kF1[pred];
                s2 = s1;
                s1 = sample;
                const int clamped = std::clamp(int(std::lrint(sample)), -32768, 32767);
                pcm.push_back(int16_t(clamped));
            }
        }
    }
    return write_wav_pcm16(wav_path, sample_rate, 1, pcm);
}

bool u2_export_ExtractTextAndDc(const char *host_u2data_main_dir,
                                const char *out_dir,
                                U2AssetPhase4Stats *stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetPhase4Stats local;
    U2AssetPhase4Stats *st = stats ? stats : &local;
    const std::filesystem::path text_out = std::filesystem::path(out_dir) / "text";
    const std::filesystem::path dc_out = std::filesystem::path(out_dir) / "dc";

    // 1. menu.bin + localized pages
    U2NativePostStartMenuPreview menu{};
    if (u2_native_LoadPostStartMenuPreview(&menu)) {
        std::ostringstream js;
        js << "{\n  \"select_label\": \"" << json_esc(menu.select_label) << "\",\n";
        js << "  \"back_label\": \"" << json_esc(menu.back_label) << "\",\n";
        js << "  \"pages\": [\n";
        for (size_t i = 0; i < menu.pages.size(); ++i) {
            const auto &p = menu.pages[i];
            js << "    {\"id\": " << p.id << ", \"name\": \"" << json_esc(p.name)
               << "\", \"title\": \"" << json_esc(p.title) << "\", \"controls\": [";
            for (size_t c = 0; c < p.controls.size(); ++c) {
                if (c) js << ", ";
                js << "{\"name\": \"" << json_esc(p.controls[c].name)
                   << "\", \"label\": \"" << json_esc(p.controls[c].label) << "\"}";
            }
            js << "]}";
            if (i + 1 < menu.pages.size()) js << ",";
            js << "\n";
        }
        js << "  ]\n}\n";
        const std::string s = js.str();
        if (write_bytes(text_out / "menu_pages.json", reinterpret_cast<const uint8_t *>(s.data()), s.size())) {
            ++st->text_json_written;
        }
    }

    // 2. All localization files in text1/ps4/
    const std::filesystem::path t1_dir = std::filesystem::path(host_u2data_main_dir) / "text1" / "ps4";
    std::error_code ec;
    if (std::filesystem::is_directory(t1_dir, ec)) {
        for (const auto &ent : std::filesystem::directory_iterator(t1_dir, ec)) {
            if (!ent.is_regular_file()) continue;
            std::vector<uint8_t> raw;
            if (!read_file_bytes(ent.path(), &raw)) continue;
            std::map<uint32_t, std::string> tbl;
            if (!u2_native_ReadLocalizationTable(&tbl, raw.data(), raw.size()) || tbl.empty()) continue;
            std::ostringstream js;
            js << "{\n";
            size_t idx = 0;
            for (const auto &[k, v] : tbl) {
                js << "  \"" << k << "\": \"" << json_esc(v) << "\"";
                if (++idx < tbl.size()) js << ",";
                js << "\n";
            }
            js << "}\n";
            const std::string s = js.str();
            const std::string fname = ent.path().filename().string() + ".json";
            if (write_bytes(text_out / fname, reinterpret_cast<const uint8_t *>(s.data()), s.size())) {
                ++st->text_json_written;
            }
        }
    }

    // 3. Fonts -> PNG
    U2NativeFontPreview main_f{}, sym_f{};
    if (u2_native_LoadMainFontPreview(&main_f) && u2_export_WritePngRgba(text_out / "main_00.png", main_f.atlas)) {
        ++st->font_png_written;
    }
    if (u2_native_LoadSymbolFontPreview(&sym_f) && u2_export_WritePngRgba(text_out / "symbol3_00.png", sym_f.atlas)) {
        ++st->font_png_written;
    }

    // 4. part-menu.bin + DC00 headers & strings across dc1/ and dc2/
    U2NativeGodrayPartParams part_p{};
    if (u2_native_LoadMenuFxParamsFromPartModule("/app0/u2data/build/main/dc2/part-module/part-menu.bin", &part_p)) {
        std::ostringstream js;
        js << "{\n  \"barndoor\": {\"half_width\": " << part_p.barndoor_half_width
           << ", \"half_depth\": " << part_p.barndoor_half_depth
           << ", \"length\": " << part_p.barndoor_length
           << ", \"tint\": [" << part_p.barndoor_color_tint[0] << ", " << part_p.barndoor_color_tint[1] << ", " << part_p.barndoor_color_tint[2] << "]},\n"
           << "  \"skinny\": {\"half_width\": " << part_p.skinny_half_width
           << ", \"top\": " << part_p.skinny_top << ", \"bottom\": " << part_p.skinny_bottom
           << ", \"tint\": [" << part_p.skinny_color_tint[0] << ", " << part_p.skinny_color_tint[1] << ", " << part_p.skinny_color_tint[2] << "]}\n}\n";
        const std::string s = js.str();
        if (write_bytes(dc_out / "part-menu.json", reinterpret_cast<const uint8_t *>(s.data()), s.size())) {
            ++st->dc_json_written;
        }
    }
    for (const char *sub : {"dc1", "dc2"}) {
        const std::filesystem::path ddir = std::filesystem::path(host_u2data_main_dir) / sub;
        if (!std::filesystem::is_directory(ddir, ec)) continue;
        for (const auto &ent : std::filesystem::recursive_directory_iterator(ddir, ec)) {
            if (!ent.is_regular_file() || ent.path().extension() != ".bin") continue;
            std::vector<uint8_t> raw;
            if (!read_file_bytes(ent.path(), &raw) || raw.size() < 32) continue;
            if (std::memcmp(raw.data(), "00CD", 4) != 0) continue;
            std::vector<std::string> strings;
            std::string cur;
            for (size_t i = 32; i < raw.size() && strings.size() < 2048; ++i) {
                const uint8_t c = raw[i];
                if (c >= 0x20 && c < 0x7F) cur.push_back(char(c));
                else {
                    if (c == 0 && cur.size() >= 3) strings.push_back(cur);
                    cur.clear();
                }
            }
            std::ostringstream js;
            js << "{\n  \"file\": \"" << json_esc(ent.path().filename().string())
               << "\", \"size\": " << raw.size()
               << ", \"version\": " << le32(raw.data() + 4)
               << ", \"strings\": [";
            for (size_t i = 0; i < strings.size(); ++i) {
                if (i) js << ", ";
                js << "\"" << json_esc(strings[i]) << "\"";
            }
            js << "]\n}\n";
            const std::string s = js.str();
            const std::filesystem::path rel = std::filesystem::relative(ent.path(), ddir, ec);
            std::filesystem::path dst = dc_out / sub / rel;
            dst.replace_extension(".json");
            if (write_bytes(dst, reinterpret_cast<const uint8_t *>(s.data()), s.size())) {
                ++st->dc_json_written;
            }
        }
    }
    return true;
}

bool u2_export_ExtractAllAudio(const char *host_u2data_main_dir,
                               const char *out_dir,
                               U2AssetPhase4Stats *stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetPhase4Stats local;
    U2AssetPhase4Stats *st = stats ? stats : &local;
    const std::filesystem::path sdir = std::filesystem::path(host_u2data_main_dir) / "sound1";
    const std::filesystem::path odir(out_dir);
    std::error_code ec;
    if (!std::filesystem::is_directory(sdir, ec)) return false;

    for (const auto &ent : std::filesystem::recursive_directory_iterator(sdir, ec)) {
        if (!ent.is_regular_file()) continue;
        const std::string ext = ent.path().extension().string();
        if (ext != ".xvag" && ext != ".vag" && ext != ".wav") continue;
        const std::filesystem::path rel = std::filesystem::relative(ent.path(), sdir, ec);
        std::filesystem::path dst = odir / rel;
        dst.replace_extension(".wav");
        if (ext == ".wav") {
            std::filesystem::create_directories(dst.parent_path(), ec);
            std::filesystem::copy_file(ent.path(), dst, std::filesystem::copy_options::overwrite_existing, ec);
        } else if (ext == ".xvag") {
            if (u2_export_DecodeXvagToWav(ent.path(), dst)) ++st->xvag_decoded;
            else ++st->audio_failed;
        } else {
            if (u2_export_DecodeVagToWav(ent.path(), dst)) ++st->vag_decoded;
            else ++st->audio_failed;
        }
    }
    return true;
}

bool u2_export_ExtractAllMovies(const char *host_u2data_main_dir,
                                const char *out_dir,
                                U2AssetPhase4Stats *stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_dir || !*out_dir) return false;
    U2AssetPhase4Stats local;
    U2AssetPhase4Stats *st = stats ? stats : &local;
    const std::filesystem::path mdir = std::filesystem::path(host_u2data_main_dir) / "movie1" / "ps4";
    const std::filesystem::path odir(out_dir);
    std::error_code ec;
    if (!std::filesystem::is_directory(mdir, ec)) return false;
    std::filesystem::create_directories(odir, ec);

    const char *ffmpeg_exe = "C:/msys64/clang64/bin/ffmpeg.exe";
    for (const auto &ent : std::filesystem::directory_iterator(mdir, ec)) {
        if (!ent.is_regular_file() || ent.path().extension() != ".bsf") continue;
        std::filesystem::path dst = odir / ent.path().filename();
        dst.replace_extension(".mp4");
        if (std::filesystem::exists(dst, ec) && std::filesystem::file_size(dst, ec) > 0) {
            ++st->bsf_converted;
            continue;
        }
        std::string cmd = std::string("\"") + ffmpeg_exe + "\" -y -loglevel error -f h264 -i \"" +
                          ent.path().string() + "\" -c:v copy \"" + dst.string() + "\"";
        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, 30000);
            DWORD code = 1;
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            if (code == 0 && std::filesystem::exists(dst, ec)) ++st->bsf_converted;
            else ++st->bsf_failed;
        } else {
            ++st->bsf_failed;
        }
    }
    return true;
}

bool u2_export_ExtractPhase4All(const char *host_u2data_main_dir,
                                const char *out_root,
                                U2AssetPhase4Stats *out_stats) {
    if (!host_u2data_main_dir || !*host_u2data_main_dir || !out_root || !*out_root) return false;
    U2AssetPhase4Stats st;
    const std::filesystem::path root(out_root);
    u2_export_ExtractTextAndDc(host_u2data_main_dir, root.string().c_str(), &st);
    u2_export_ExtractAllAudio(host_u2data_main_dir, (root / "audio").string().c_str(), &st);
    u2_export_ExtractAllMovies(host_u2data_main_dir, (root / "movies").string().c_str(), &st);
    std::printf("[ExportPhase4] text_json=%zu font_png=%zu dc_json=%zu xvag_wav=%zu vag_wav=%zu audio_fail=%zu mp4=%zu mp4_fail=%zu out='%s'\n",
                st.text_json_written, st.font_png_written, st.dc_json_written,
                st.xvag_decoded, st.vag_decoded, st.audio_failed,
                st.bsf_converted, st.bsf_failed, out_root);
    if (out_stats) *out_stats = st;
    return st.text_json_written > 0 && st.xvag_decoded > 0 && st.bsf_converted > 0;
}
