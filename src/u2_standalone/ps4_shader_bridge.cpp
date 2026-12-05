#include "ps4_shader_bridge.h"

#include <bit>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>

#include "shader_recompiler/backend/bindings.h"
#include "shader_recompiler/backend/spirv/emit_spirv.h"
#include "shader_recompiler/info.h"
#include "shader_recompiler/params.h"
#include "shader_recompiler/profile.h"
#include "shader_recompiler/recompiler.h"
#include "shader_recompiler/runtime_info.h"
#include "video_core/amdgpu/pixel_format.h"
#include "video_core/amdgpu/resource.h"

namespace u2::standalone {

namespace {

constexpr uint8_t kOrbShdrMagic[7] = {'O', 'r', 'b', 'S', 'h', 'd', 'r'};
constexpr uint32_t kSpirvMagic = 0x07230203u;
constexpr size_t kTonemapSrtDwords = 52;
constexpr int32_t kTonemapSrtSgpr = 12;

template <typename Sharp>
void clear_resource_address(uint32_t* words) {
    Sharp sharp;
    std::memcpy(&sharp, words, sizeof(sharp));
    sharp.base_address = 0;
    std::memcpy(words, &sharp, sizeof(sharp));
}

uint32_t read_le32(const uint8_t* p) {
    return uint32_t{p[0]} | (uint32_t{p[1]} << 8) | (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
}

bool parse_orb_header(const uint8_t* data, size_t size, size_t orb_offset,
                      uint32_t* out_hash, uint32_t* out_code_bytes) {
    if (orb_offset + 24 > size) {
        return false;
    }
    const uint32_t len_word = read_le32(data + orb_offset + 8);
    const uint32_t code_bytes = len_word >> 8;
    if (code_bytes == 0 || (code_bytes & 3u) != 0 || code_bytes > orb_offset || code_bytes > 512u * 1024u) {
        return false;
    }
    const uint32_t hash = read_le32(data + orb_offset + 16);
    if (out_hash) {
        *out_hash = hash;
    }
    if (out_code_bytes) {
        *out_code_bytes = code_bytes;
    }
    return true;
}

bool try_load_spirv_cache(const std::filesystem::path& path, std::vector<uint32_t>* out_spv) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        return false;
    }
    const auto sz = in.tellg();
    if (sz < 20 || (sz % 4) != 0 || sz > 4 * 1024 * 1024) {
        return false;
    }
    std::vector<uint32_t> spv(static_cast<size_t>(sz) / 4);
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(spv.data()), sz)) {
        return false;
    }
    if (spv[0] != kSpirvMagic) {
        return false;
    }
    *out_spv = std::move(spv);
    return true;
}

void try_save_spirv_cache(const std::filesystem::path& path, const std::vector<uint32_t>& spv) {
    if (spv.empty() || spv[0] != kSpirvMagic) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return;
    }
    out.write(reinterpret_cast<const char*>(spv.data()),
              static_cast<std::streamsize>(spv.size() * sizeof(uint32_t)));
}

} // namespace

size_t u2_native_ScanOrbShdrCount(const uint8_t* data, size_t size) {
    if (!data || size < 32) {
        return 0;
    }
    size_t count = 0;
    for (size_t pos = 0; pos + 24 <= size;) {
        const auto* hit = static_cast<const uint8_t*>(
            std::memchr(data + pos, kOrbShdrMagic[0], size - 24 - pos + 1));
        if (!hit) {
            break;
        }
        const size_t idx = static_cast<size_t>(hit - data);
        if (std::memcmp(hit, kOrbShdrMagic, sizeof(kOrbShdrMagic)) == 0 &&
            parse_orb_header(data, size, idx, nullptr, nullptr)) {
            ++count;
            pos = idx + sizeof(kOrbShdrMagic);
        } else {
            pos = idx + 1;
        }
    }
    return count;
}

bool u2_native_ExtractOrbShdrFromBytes(const uint8_t* data, size_t size,
                                       uint32_t target_hash, Ps4GcnShaderBlob* out) {
    if (!data || size < 32 || !out) {
        return false;
    }
    for (size_t pos = 0; pos + 24 <= size;) {
        const auto* hit = static_cast<const uint8_t*>(
            std::memchr(data + pos, kOrbShdrMagic[0], size - 24 - pos + 1));
        if (!hit) {
            break;
        }
        const size_t idx = static_cast<size_t>(hit - data);
        uint32_t hash = 0;
        uint32_t code_bytes = 0;
        if (std::memcmp(hit, kOrbShdrMagic, sizeof(kOrbShdrMagic)) == 0 &&
            parse_orb_header(data, size, idx, &hash, &code_bytes) &&
            hash == target_hash) {
            // C116b (bb-probe capture of 0x3371ae8d): the BinaryInfo ("OrbShdr") sits (imm+1)*8
            // bytes after the program start, where the program starts with
            // `s_mov_b32 vcc_hi, #imm` (0xBEEB03FF, imm). The BinaryInfo length field is the code
            // size starting at that address (1484 bytes). Not simply `orb - code_bytes`.
            size_t code_start = 0;
            bool found_start = false;
            const size_t max_back = std::min<size_t>(idx, 512u * 1024u + 4096u);
            for (size_t back = 8; back <= max_back; back += 4) {
                const size_t p = idx - back;
                if (read_le32(data + p) != 0xBEEB03FFu || p + 8 > size) {
                    continue;
                }
                if (static_cast<size_t>(read_le32(data + p + 4) + 1u) * 8u == back) {
                    code_start = p;
                    found_start = true;
                    break;
                }
            }
            if (!found_start || code_bytes > idx - code_start) {
                pos = idx + 1;
                continue;
            }
            Ps4GcnShaderBlob blob;
            blob.pgm_hash = hash;
            blob.code_bytes = code_bytes;
            blob.code.resize(code_bytes / 4);
            std::memcpy(blob.code.data(), data + code_start, code_bytes);
            *out = std::move(blob);
            return true;
        }
        pos = idx + 1;
    }
    return false;
}

bool u2_native_ExtractOrbShdrFromFile(const char* file_path, uint32_t target_hash,
                                      Ps4GcnShaderBlob* out) {
    if (!file_path || !*file_path || !out) {
        return false;
    }
    std::ifstream in(file_path, std::ios::binary | std::ios::ate);
    if (!in) {
        return false;
    }
    const auto sz = in.tellg();
    if (sz < 32) {
        return false;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(sz));
    in.seekg(0, std::ios::beg);
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) {
        return false;
    }
    return u2_native_ExtractOrbShdrFromBytes(buf.data(), buf.size(), target_hash, out);
}

bool u2_native_RecompilePs4PixelShader(const Ps4GcnShaderBlob& blob,
                                       const Ps4PixelCompileDesc& desc,
                                       Ps4RecompiledShader* out,
                                       const char* cache_dir) {
    // GPU library asserts (fatal) on unknown export formats: refuse them here.
    if (!out || blob.code.empty() || blob.pgm_hash == 0 || desc.export_format > 9 ||
        desc.num_inputs > desc.inputs.size() ||
        (desc.needs_manual_interpolation && !desc.supports_fragment_shader_barycentric)) {
        return false;
    }
    if (blob.pgm_hash == 0x3371ae8d &&
        (desc.table_sgpr_pair != kTonemapSrtSgpr || desc.descriptor_table.size() != kTonemapSrtDwords)) {
        return false;
    }

    std::array<uint32_t, 16> ud = desc.user_data;
    std::vector<uint32_t> table_storage = desc.descriptor_table;
    for (const auto& patch : desc.table_patches) {
        if (static_cast<size_t>(patch.dword_offset) + 2 > table_storage.size() ||
            static_cast<size_t>(patch.target_dword) >= table_storage.size()) {
            return false;
        }
        const uint64_t ptr = reinterpret_cast<uint64_t>(table_storage.data() + patch.target_dword);
        table_storage[patch.dword_offset] = static_cast<uint32_t>(ptr & 0xFFFFFFFFull);
        table_storage[patch.dword_offset + 1] = static_cast<uint32_t>(ptr >> 32);
    }
    if (desc.table_sgpr_pair >= 0 && desc.table_sgpr_pair <= 14 && !table_storage.empty()) {
        const uint64_t ptr = reinterpret_cast<uint64_t>(table_storage.data());
        ud[static_cast<size_t>(desc.table_sgpr_pair)] = static_cast<uint32_t>(ptr & 0xFFFFFFFFull);
        ud[static_cast<size_t>(desc.table_sgpr_pair + 1)] = static_cast<uint32_t>(ptr >> 32);
    }
    if (desc.second_table_sgpr_pair >= 0 && desc.second_table_sgpr_pair <= 14) {
        if (static_cast<size_t>(desc.second_table_dword_offset) >= table_storage.size()) {
            return false;
        }
        const uint64_t ptr = reinterpret_cast<uint64_t>(table_storage.data() + desc.second_table_dword_offset);
        ud[static_cast<size_t>(desc.second_table_sgpr_pair)] = static_cast<uint32_t>(ptr & 0xFFFFFFFFull);
        ud[static_cast<size_t>(desc.second_table_sgpr_pair + 1)] = static_cast<uint32_t>(ptr >> 32);
    }

    Shader::ShaderParams params{
        std::span<const u32, Shader::ShaderParams::NumShaderUserData>{ud},
        std::span<const u32>{blob.code.data(), blob.code.size()},
        blob.pgm_hash,
    };

    Shader::Info info{Shader::HwStage::Fragment, Shader::SwStage::Fragment, params};

    Shader::RuntimeInfo runtime_info{};
    runtime_info.Initialize(Shader::HwStage::Fragment, Shader::SwStage::Fragment);
    runtime_info.props.num_user_data = 16;
    runtime_info.props.num_allocated_vgprs = 64;
    auto& fs = runtime_info.hw.fs;
    fs.en_flags = std::bit_cast<AmdGpu::PsInput>(desc.ps_input_ena);
    fs.addr_flags = std::bit_cast<AmdGpu::PsInput>(desc.ps_input_addr);
    fs.num_inputs = desc.num_inputs;
    for (uint32_t i = 0; i < desc.num_inputs; ++i) {
        const auto& input = desc.inputs[i];
        fs.inputs[i] = {input.param_index, input.is_default, input.is_flat, input.default_value};
    }
    auto& cb0 = fs.color_buffers[0];
    if (desc.output_fp16) {
        cb0.data_format = AmdGpu::DataFormat::Format16_16_16_16;
        cb0.num_format = AmdGpu::NumberFormat::Float;
    } else {
        cb0.data_format = AmdGpu::DataFormat::Format8_8_8_8;
        cb0.num_format = desc.output_srgb ? AmdGpu::NumberFormat::Srgb : AmdGpu::NumberFormat::Unorm;
    }
    cb0.export_format = static_cast<AmdGpu::ShaderExportFormat>(desc.export_format);
    cb0.swizzle = AmdGpu::IdentityMapping;

    Shader::Profile profile{};
    profile.max_viewport_width = 16384;
    profile.max_viewport_height = 16384;
    profile.max_shared_memory_size = 32768;
    profile.supported_spirv = 0x00010500u; // SPIR-V 1.5 (Vulkan 1.2)
    profile.subgroup_size = 32;
    profile.support_int8 = true;
    profile.support_int16 = true;
    profile.support_int64 = true;
    profile.support_float16 = true;
    profile.supports_fragment_shader_barycentric = desc.supports_fragment_shader_barycentric;
    profile.needs_manual_interpolation = desc.needs_manual_interpolation;
    profile.needs_buffer_offsets = desc.needs_buffer_offsets;

    Shader::Pools pools{};
    const auto ir_program = Shader::TranslateProgram(params.code, pools, info, runtime_info, profile);
    if (info.translation_failed) {
        return false;
    }
    info.RefreshFlatBuf();

    Ps4RecompiledShader result{};
    result.pgm_hash = blob.pgm_hash;
    result.flattened_ud_buf = info.flattened_ud_buf;
    result.num_buffers = static_cast<uint32_t>(info.buffers.size());
    result.num_images = static_cast<uint32_t>(info.images.size());
    result.num_samplers = static_cast<uint32_t>(info.samplers.size());
    result.num_user_data_regs = info.ud_mask.NumRegs();

    std::filesystem::path cache_path;
    if (cache_dir && *cache_dir) {
        char name_buf[32];
        std::snprintf(name_buf, sizeof(name_buf), "ps_%08x.spv", blob.pgm_hash);
        cache_path = std::filesystem::path(cache_dir) / name_buf;
        if (try_load_spirv_cache(cache_path, &result.spirv)) {
            result.from_cache = true;
            result.valid = true;
            *out = std::move(result);
            return true;
        }
    }

    Shader::Backend::Bindings binding{};
    result.spirv = Shader::Backend::SPIRV::EmitSPIRV(profile, runtime_info, ir_program, binding);
    if (result.spirv.empty() || result.spirv[0] != kSpirvMagic) {
        return false;
    }
    if (!cache_path.empty()) {
        try_save_spirv_cache(cache_path, result.spirv);
    }
    result.valid = true;
    *out = std::move(result);
    return true;
}

bool u2_native_LoadPs4Tonemap3371ae8dDesc(const char* capture_path, Ps4PixelCompileDesc* out) {
    if (!capture_path || !out) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    std::array<uint32_t, kTonemapSrtDwords> table{};
    std::ifstream capture(capture_path, std::ios::binary);
    if (!capture.read(reinterpret_cast<char*>(desc.user_data.data()), sizeof(desc.user_data)) ||
        !capture.read(reinterpret_cast<char*>(table.data()), sizeof(table)) ||
        capture.peek() != std::char_traits<char>::eof()) {
        return false;
    }

    // C116d: the walker copies the complete 52-dword table. Five T# follow the
    // direct T# in user data, then one S# and two V# in the table.
    clear_resource_address<AmdGpu::Image>(desc.user_data.data());
    for (size_t offset : {0u, 8u, 16u, 24u, 32u}) {
        clear_resource_address<AmdGpu::Image>(table.data() + offset);
    }
    clear_resource_address<AmdGpu::Buffer>(table.data() + 44);
    clear_resource_address<AmdGpu::Buffer>(table.data() + 48);
    desc.table_sgpr_pair = kTonemapSrtSgpr;
    desc.user_data[kTonemapSrtSgpr] = 0;
    desc.user_data[kTonemapSrtSgpr + 1] = 0;
    desc.descriptor_table.assign(table.begin(), table.end());

    // C116c: both registers select perspective-center I/J in v0/v1. Input 0 is
    // interpolated parameter 0. The reference SPIR-V uses per-vertex values and I/J.
    desc.num_inputs = 1;
    desc.ps_input_ena = 0x0002;
    desc.ps_input_addr = 0x0002;
    desc.inputs[0] = {0, false, false, 0};
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.output_fp16 = false;  // C116 capture (bb-probe): cb0 data=8_8_8_8 (10) num=Unorm (0)
    desc.export_format = 4;    // C116 capture: color_export_format.raw=4 (ABGR_FP16), num_interp=1
    desc.needs_buffer_offsets = false;
    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4GammaLumaDesc(uint32_t pgm_hash, Ps4PixelCompileDesc* out) {
    if (!out || (pgm_hash != 0x484cdbf5u && pgm_hash != 0x6bd1e015u)) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    // Shdr pixel registers agree with the reference GLSL: perspective-center
    // I/J (v0/v1), interpolated parameter 0 and a compressed ABGR_FP16 export.
    desc.ps_input_ena = 0x0002;
    desc.ps_input_addr = 0x0002;
    desc.inputs[0] = {0, false, false, 0};
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.export_format = 4;

    if (pgm_hash == 0x484cdbf5u) {
        // C36 draw 132: T# for fs_img1 and S# for fs_samp0 are direct.
        // GCN SMRD loads from s[12:13] at dword offsets 0 (fs_img2),
        // 8 (fs_img0), and 16 (V# for ssbo_1).
        desc.user_data = {
            0, 0x00a00000, 0x010dc77f, 0x94e00fac, 0x00efe000, 0, 0, 0,
            0x00000092, 0x00fff000, 0x08500000, 0x40000000,
        };
        desc.descriptor_table = {
            0, 0x00a00000, 0x0086c3bf, 0x94e00fac, 0x007fe000, 0, 0, 0,
            0, 0x1cc00000, 0x004341df, 0x94e00fac, 0x003fe000, 0, 0, 0,
            0, 0x00100000, 0x0000001c, 0x20077fac,
        };
        desc.table_sgpr_pair = 12;
        desc.needs_buffer_offsets = true;
        desc.output_srgb = true;
    } else {
        // The only image_sample in #52 uses direct s[0:7] (2D RGBA8 sRGB)
        // and s[8:11] (normalized sampler). Filtering is set by Vulkan.
        auto image = AmdGpu::Image::Null(false);
        image.num_format = static_cast<uint64_t>(AmdGpu::NumberFormat::Srgb);
        image.width = 1920 - 1;
        image.height = 1080 - 1;
        std::memcpy(desc.user_data.data(), &image, sizeof(image));
    }
    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4Fxaa749bbec9Desc(Ps4PixelCompileDesc* out) {
    if (!out) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    desc.ps_input_ena = 0x0002;
    desc.ps_input_addr = 0x0002;
    desc.inputs[0] = {0, false, false, 0};
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.export_format = 4;
    desc.needs_buffer_offsets = true;

    // 0x749bbec9 uses direct SGPRs only (no SRT):
    // s[0:7] = T# 2D RGBA8_UNORM 1920x1080 (#52 luma output),
    // s[8:11] = S# normalized sampler,
    // s[12:15] = V# 5-dword (20 B) FXAA constants buffer.
    auto image = AmdGpu::Image::Null(false);
    image.num_format = static_cast<uint64_t>(AmdGpu::NumberFormat::Unorm);
    image.width = 1920 - 1;
    image.height = 1080 - 1;
    std::memcpy(desc.user_data.data(), &image, sizeof(image));
    desc.user_data[8] = 0x00000092u;
    desc.user_data[9] = 0x00fff000u;
    desc.user_data[10] = 0x08500000u;
    desc.user_data[11] = 0x40000000u;
    desc.user_data[12] = 0u;
    desc.user_data[13] = 0x00100000u;
    desc.user_data[14] = 0x00000014u; // 20 bytes (5 dwords)
    desc.user_data[15] = 0x20077facu;

    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4Fog84adaaeaDesc(Ps4PixelCompileDesc* out) {
    if (!out) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    desc.ps_input_ena = 0x0002;
    desc.ps_input_addr = 0x0002;
    desc.inputs[0] = {0, false, false, 0};
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.needs_buffer_offsets = true;
    desc.output_fp16 = true;
    desc.export_format = 4;

    // C36 draw 82: direct depth T# and point S#, with GPU addresses cleared.
    desc.user_data = {
        0, 0x1c400000, 0x010dc77f, 0x94000924, 0x00ffe000, 0, 0, 0,
        0x00000092, 0x00fff000, 0x04000000, 0x40000000,
    };
    // s[12:13] points to the mask T#, linear S# and constant V# (18 * 16 bytes).
    // Keep the captured mask metadata for compilation. The shader samples normalized UVs.
    desc.table_sgpr_pair = 12;
    desc.descriptor_table = {
        0, 0x1cc00000, 0x004341df, 0x94e00fac, 0x003fe000, 0, 0, 0,
        0x00000092, 0x00fff000, 0x08500000, 0x40000000,
        0, 0x00100000, 0x00000012, 0x20077fac,
    };
    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4FogNoiseE743d3d2Desc(Ps4PixelCompileDesc* out) {
    if (!out) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    desc.ps_input_ena = 0x0002;
    desc.ps_input_addr = 0x0002;
    desc.inputs[0] = {0, false, false, 0};
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.needs_buffer_offsets = true;
    desc.output_fp16 = true;
    desc.export_format = 4;

    // C114 draw 81: direct depth T# (s[0:7]) and point S# (s[8:11]), GPU addresses cleared.
    desc.user_data = {
        0, 0x1c400000, 0x010dc77f, 0x94000924, 0x00ffe000, 0, 0, 0,
        0x00000092, 0x00fff000, 0x04000000, 0x40000000,
    };
    // s[12:13] points to a 16-dword SRT: 512x512 R8 noise T#, linear repeat S#, V# (12 * 16 bytes = 192 B).
    desc.table_sgpr_pair = 12;
    desc.descriptor_table.assign(16, 0u);
    auto noise_img = AmdGpu::Image::Null(false);
    noise_img.data_format = static_cast<uint64_t>(AmdGpu::DataFormat::Format8);
    noise_img.num_format = static_cast<uint64_t>(AmdGpu::NumberFormat::Unorm);
    noise_img.width = 512 - 1;
    noise_img.height = 512 - 1;
    std::memcpy(desc.descriptor_table.data(), &noise_img, sizeof(noise_img));
    desc.descriptor_table[8] = 0x00000092u;
    desc.descriptor_table[9] = 0x00fff000u;
    desc.descriptor_table[10] = 0x08500000u;
    desc.descriptor_table[11] = 0x40000000u;
    desc.descriptor_table[12] = 0u;
    desc.descriptor_table[13] = 0x00100000u;
    desc.descriptor_table[14] = 0x0000000cu; // 12 records * 16 bytes = 192 bytes (48 dwords)
    desc.descriptor_table[15] = 0x20077facu;

    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4BakedOpaqueDesc(uint32_t pgm_hash,
                                       const Ps4BakedMaterialParams& mat,
                                       Ps4PixelCompileDesc* out) {
    if (!out) {
        return false;
    }
    const bool is_7img = (pgm_hash == 0x8bfd9667u || pgm_hash == 0xc215c20du);
    const bool is_10img = (pgm_hash == 0x55af766bu || pgm_hash == 0xf1ef5c58u || pgm_hash == 0x56f7ad4cu);
    const bool is_11img = (pgm_hash == 0x6d84e189u);
    if (!is_7img && !is_10img && !is_11img) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    desc.num_inputs = is_7img ? 7u : 8u;
    // persp_center_ena (bit 1) + pos_x/y_float_ena (bits 8..9) [+ front_face_ena (bit 12) for 8bfd9667].
    const uint32_t ena = (pgm_hash == 0x8bfd9667u) ? 0x1302u : 0x0302u;
    desc.ps_input_ena = ena;
    desc.ps_input_addr = ena;
    for (uint32_t i = 0; i < desc.num_inputs; ++i) {
        desc.inputs[i] = {static_cast<uint8_t>(i), false, false, 0};
    }
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.needs_buffer_offsets = false;
    desc.output_fp16 = true;
    desc.export_format = 4;

    // Unified host-owned descriptor_table layout for all 6 baked menu-temple #21 shaders:
    //   [0..97]    root SRT (s[0:1]): 4 sub-table ptrs [2..9] + 7/10/11 image T# [10..97]
    //   [98..149]  sampler SRT (s[2:3]): S#0 at +0..3, S#1 at +48..51
    //   [150..219] ptr_A (70 dwords, shader reads dw 62..69)
    //   [220..239] ptr_mat (20 dwords, shader reads dw 0..16)
    //   [240..291] ptr_scene (52 dwords, shader reads dw 4..13 and dw 50)
    //   [292..295] ptr_cam (4 dwords, shader reads dw 0..3)
    constexpr uint32_t kSamplersOff = 98;
    constexpr uint32_t kPtrAOff = 150;
    constexpr uint32_t kPtrMatOff = 220;
    constexpr uint32_t kPtrSceneOff = 240;
    constexpr uint32_t kPtrCamOff = 292;
    desc.descriptor_table.assign(296, 0u);
    desc.table_sgpr_pair = 0;
    desc.second_table_sgpr_pair = 2;
    desc.second_table_dword_offset = kSamplersOff;
    desc.table_patches = {
        {2, kPtrAOff},
        {4, kPtrMatOff},
        {6, kPtrSceneOff},
        {8, kPtrCamOff},
    };

    auto put_img = [&](uint32_t dw, uint32_t w, uint32_t h, AmdGpu::DataFormat df, AmdGpu::NumberFormat nf) {
        auto img = AmdGpu::Image::Null(false);
        img.data_format = static_cast<uint64_t>(df);
        img.num_format = static_cast<uint64_t>(nf);
        img.width = w - 1;
        img.height = h - 1;
        std::memcpy(desc.descriptor_table.data() + dw, &img, sizeof(img));
    };
    // 4 screen-space FP16 targets: #14 reflection, #8 G-buffer normal, #13 diff, #13 spec
    put_img(10, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(18, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(26, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(34, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    // Layer 1 material maps: color1 (sRGB) at dw 42, specMask1 (UNORM) at dw 50
    put_img(42, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Srgb);
    put_img(50, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
    if (is_7img) {
        put_img(58, 960, 540, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
    } else if (is_10img) {
        put_img(58, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Srgb);
        put_img(66, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
        put_img(74, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
        put_img(82, 960, 540, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
    } else {
        // 0x6d84e189 (11 images): layer2 color/spec, blend + detail map, SSAO at dw 90
        put_img(58, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Srgb);
        put_img(66, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
        put_img(74, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
        put_img(82, 512, 512, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
        put_img(90, 960, 540, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
    }

    desc.descriptor_table[kSamplersOff + 0] = 0x00000400u;
    desc.descriptor_table[kSamplersOff + 1] = 0x00fff000u;
    desc.descriptor_table[kSamplersOff + 2] = 0x08f00000u;
    desc.descriptor_table[kSamplersOff + 3] = 0x40000000u;
    desc.descriptor_table[kSamplersOff + 48] = 0x00000200u;
    desc.descriptor_table[kSamplersOff + 49] = 0x00fff000u;
    desc.descriptor_table[kSamplersOff + 50] = 0x08f00000u;
    desc.descriptor_table[kSamplersOff + 51] = 0x40000000u;

    auto put_f = [&](uint32_t off, float v) {
        desc.descriptor_table[off] = std::bit_cast<uint32_t>(v);
    };
    put_f(kPtrAOff + 62, 89.1389923f);
    put_f(kPtrAOff + 63, 69.8635406f);
    put_f(kPtrAOff + 64, 46.2246017f);
    put_f(kPtrAOff + 65, 1.f);
    put_f(kPtrAOff + 66, 0.064319998f);
    put_f(kPtrAOff + 67, -1.f);
    put_f(kPtrAOff + 68, 0.176630005f);
    put_f(kPtrAOff + 69, 1.f);

    // Common ptr_mat[0..6]: metallic/smoothness/AO contrast+bias, poidsIndirect=0
    put_f(kPtrMatOff + 0, 1.f); put_f(kPtrMatOff + 1, 0.f);
    put_f(kPtrMatOff + 2, 1.f); put_f(kPtrMatOff + 3, 0.f);
    put_f(kPtrMatOff + 4, 1.f); put_f(kPtrMatOff + 5, 0.f);
    put_f(kPtrMatOff + 6, 0.f);
    if (pgm_hash == 0x55af766bu) {
        put_f(kPtrMatOff + 7, mat.blend_softness);
        put_f(kPtrMatOff + 8, 1.f);
        put_f(kPtrMatOff + 9, 1.f);
        put_f(kPtrMatOff + 10, mat.blend_uv_scale);
    } else if (pgm_hash == 0xf1ef5c58u) {
        put_f(kPtrMatOff + 7, mat.diffuse2_tint[0]);
        put_f(kPtrMatOff + 8, mat.diffuse2_tint[1]);
        put_f(kPtrMatOff + 9, mat.diffuse2_tint[2]);
        put_f(kPtrMatOff + 10, 1.f);
        put_f(kPtrMatOff + 11, 1.f);
        put_f(kPtrMatOff + 12, 1.f);
        put_f(kPtrMatOff + 13, mat.blend_softness);
        put_f(kPtrMatOff + 14, 1.f);
        put_f(kPtrMatOff + 15, 1.f);
        put_f(kPtrMatOff + 16, mat.blend_uv_scale);
    } else if (pgm_hash == 0x56f7ad4cu) {
        put_f(kPtrMatOff + 7, mat.blend_color[0]);
        put_f(kPtrMatOff + 8, mat.blend_color[1]);
        put_f(kPtrMatOff + 9, mat.blend_color[2]);
        put_f(kPtrMatOff + 10, mat.blend_softness);
        put_f(kPtrMatOff + 11, 1.f);
        put_f(kPtrMatOff + 12, 1.f);
        put_f(kPtrMatOff + 13, mat.blend_uv_scale);
        put_f(kPtrMatOff + 14, 1.f);
    } else if (pgm_hash == 0x6d84e189u) {
        put_f(kPtrMatOff + 7, mat.blend_color[0]);
        put_f(kPtrMatOff + 8, mat.blend_color[1]);
        put_f(kPtrMatOff + 9, mat.blend_color[2]);
        put_f(kPtrMatOff + 10, 0.19f);
        put_f(kPtrMatOff + 11, 1.f);
        put_f(kPtrMatOff + 12, mat.blend_softness);
        put_f(kPtrMatOff + 13, 1.f);
        put_f(kPtrMatOff + 14, mat.blend_uv_scale);
        put_f(kPtrMatOff + 15, 1.f);
    } else if (pgm_hash == 0x8bfd9667u) {
        put_f(kPtrMatOff + 7, 1.f);
        put_f(kPtrMatOff + 8, mat.translucency_rgb[0]);
        put_f(kPtrMatOff + 9, mat.translucency_rgb[1]);
        put_f(kPtrMatOff + 10, mat.translucency_rgb[2]);
        put_f(kPtrMatOff + 11, 1.f);
    } else {
        // 0xc215c20d
        put_f(kPtrMatOff + 7, 1.f);
    }

    desc.descriptor_table[kPtrSceneOff + 4] = 1u;
    desc.descriptor_table[kPtrSceneOff + 5] = 1u;
    put_f(kPtrSceneOff + 6, 1.f);
    put_f(kPtrSceneOff + 7, 0.5f);
    put_f(kPtrSceneOff + 8, -0.2f);
    put_f(kPtrSceneOff + 9, 4.f);
    put_f(kPtrSceneOff + 10, 1.f / 1920.f);
    put_f(kPtrSceneOff + 11, 1.f / 1080.f);
    put_f(kPtrSceneOff + 12, -1.f / 1920.f);
    put_f(kPtrSceneOff + 13, 1.f / 1080.f);
    put_f(kPtrSceneOff + 50, 1.f);
    put_f(kPtrCamOff + 0, -78.2667007f);
    put_f(kPtrCamOff + 1, 26.8946991f);
    put_f(kPtrCamOff + 2, -29.7005005f);
    put_f(kPtrCamOff + 3, 1.f);

    *out = std::move(desc);
    return true;
}

bool u2_native_BuildPs4Opaque55af766bDesc(Ps4PixelCompileDesc* out) {
    return u2_native_BuildPs4BakedOpaqueDesc(0x55af766bu, {}, out);
}

bool u2_native_BuildPs4ActorShDesc(uint32_t pgm_hash,
                                   const std::array<std::array<float, 4>, 9>& sh,
                                   Ps4PixelCompileDesc* out) {
    if (!out || (pgm_hash != 0x617ebf88u && pgm_hash != 0xa3abc74eu)) {
        return false;
    }

    Ps4PixelCompileDesc desc{};
    desc.num_inputs = (pgm_hash == 0x617ebf88u) ? 6u : 5u;
    desc.ps_input_ena = 0x0302u;
    desc.ps_input_addr = 0x0302u;
    for (uint32_t i = 0; i < desc.num_inputs; ++i) {
        desc.inputs[i] = {static_cast<uint8_t>(i), false, false, 0};
    }
    desc.supports_fragment_shader_barycentric = true;
    desc.needs_manual_interpolation = true;
    desc.needs_buffer_offsets = false;
    desc.output_fp16 = true;
    desc.export_format = 4;

    // 7-image actor SH layout (0x617ebf88 & 0xa3abc74e):
    //   [0..65]    root SRT (s[0:1]): 4 sub-table ptrs [2..9] + 7 image T# [10..65]
    //   [66..71]   sampler SRT (s[2:3]): S#0 at +0..3
    //   [72..141]  ptr_A (70 dwords: SH 4x4 symmetric matrix at dw 22..61 + sunRGB/-Lraw at dw 62..69)
    //   [142..155] ptr_mat (14 dwords)
    //   [156..207] ptr_scene (52 dwords)
    //   [208..211] ptr_cam (4 dwords)
    constexpr uint32_t kSamplersOff = 66;
    constexpr uint32_t kPtrAOff = 72;
    constexpr uint32_t kPtrMatOff = 142;
    constexpr uint32_t kPtrSceneOff = 156;
    constexpr uint32_t kPtrCamOff = 208;
    desc.descriptor_table.assign(212, 0u);
    desc.table_sgpr_pair = 0;
    desc.second_table_sgpr_pair = 2;
    desc.second_table_dword_offset = kSamplersOff;
    desc.table_patches = {
        {2, kPtrAOff},
        {4, kPtrMatOff},
        {6, kPtrSceneOff},
        {8, kPtrCamOff},
    };

    auto put_img = [&](uint32_t dw, uint32_t w, uint32_t h, AmdGpu::DataFormat df, AmdGpu::NumberFormat nf) {
        auto img = AmdGpu::Image::Null(false);
        img.data_format = static_cast<uint64_t>(df);
        img.num_format = static_cast<uint64_t>(nf);
        img.width = w - 1;
        img.height = h - 1;
        std::memcpy(desc.descriptor_table.data() + dw, &img, sizeof(img));
    };
    put_img(10, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(18, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(26, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(34, 1920, 1080, AmdGpu::DataFormat::Format16_16_16_16, AmdGpu::NumberFormat::Float);
    put_img(42, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Srgb);
    put_img(50, 1024, 1024, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);
    put_img(58, 960, 540, AmdGpu::DataFormat::Format8_8_8_8, AmdGpu::NumberFormat::Unorm);

    desc.descriptor_table[kSamplersOff + 0] = 0x00000400u;
    desc.descriptor_table[kSamplersOff + 1] = 0x00fff000u;
    desc.descriptor_table[kSamplersOff + 2] = 0x08f00000u;
    desc.descriptor_table[kSamplersOff + 3] = 0x40000000u;

    auto put_f = [&](uint32_t off, float v) {
        desc.descriptor_table[off] = std::bit_cast<uint32_t>(v);
    };
    auto put_rgb = [&](uint32_t off, float r, float g, float b) {
        put_f(off + 0, r); put_f(off + 1, g); put_f(off + 2, b); put_f(off + 3, 0.f);
    };
    // Ramamoorthi-Hanrahan 4x4 symmetric SH matrix in ptr_A[22..61] (10 vec4s: M00,M01,M11,M02,M12,M22,M03,M13,M23,M33).
    constexpr float c1 = 0.429043f, c2 = 0.511664f, c3 = 0.743125f, c4 = 0.886227f, c5 = 0.247708f;
    put_rgb(kPtrAOff + 22,  c1 * sh[8][0],  c1 * sh[8][1],  c1 * sh[8][2]);
    put_rgb(kPtrAOff + 26,  c1 * sh[4][0],  c1 * sh[4][1],  c1 * sh[4][2]);
    put_rgb(kPtrAOff + 30, -c1 * sh[8][0], -c1 * sh[8][1], -c1 * sh[8][2]);
    put_rgb(kPtrAOff + 34,  c1 * sh[7][0],  c1 * sh[7][1],  c1 * sh[7][2]);
    put_rgb(kPtrAOff + 38,  c1 * sh[5][0],  c1 * sh[5][1],  c1 * sh[5][2]);
    put_rgb(kPtrAOff + 42,  c3 * sh[6][0],  c3 * sh[6][1],  c3 * sh[6][2]);
    put_rgb(kPtrAOff + 46,  c2 * sh[3][0],  c2 * sh[3][1],  c2 * sh[3][2]);
    put_rgb(kPtrAOff + 50,  c2 * sh[1][0],  c2 * sh[1][1],  c2 * sh[1][2]);
    put_rgb(kPtrAOff + 54,  c2 * sh[2][0],  c2 * sh[2][1],  c2 * sh[2][2]);
    put_rgb(kPtrAOff + 58,  c4 * sh[0][0] - c5 * sh[6][0],
                            c4 * sh[0][1] - c5 * sh[6][1],
                            c4 * sh[0][2] - c5 * sh[6][2]);

    put_f(kPtrAOff + 62, 89.1389923f);
    put_f(kPtrAOff + 63, 69.8635406f);
    put_f(kPtrAOff + 64, 46.2246017f);
    put_f(kPtrAOff + 65, 1.f);
    put_f(kPtrAOff + 66, 0.064319998f);
    put_f(kPtrAOff + 67, -1.f);
    put_f(kPtrAOff + 68, 0.176630005f);
    put_f(kPtrAOff + 69, 1.f);

    put_f(kPtrMatOff + 0, 1.f); put_f(kPtrMatOff + 1, 0.f);
    put_f(kPtrMatOff + 2, 1.f); put_f(kPtrMatOff + 3, 0.f);
    put_f(kPtrMatOff + 4, 1.f); put_f(kPtrMatOff + 5, 0.f);
    put_f(kPtrMatOff + 6, 0.f);
    if (pgm_hash == 0x617ebf88u) {
        // Captured banner indirect tint c = fd[135..137] and dynAo = 1.0
        put_f(kPtrMatOff + 7, 0.004077f);
        put_f(kPtrMatOff + 8, 0.005004f);
        put_f(kPtrMatOff + 9, 0.000354f);
        put_f(kPtrMatOff + 10, 1.f);
    } else {
        put_f(kPtrMatOff + 7, 1.f);
    }

    desc.descriptor_table[kPtrSceneOff + 4] = 1u;
    desc.descriptor_table[kPtrSceneOff + 5] = 1u;
    put_f(kPtrSceneOff + 6, 1.f);
    put_f(kPtrSceneOff + 7, 0.5f);
    put_f(kPtrSceneOff + 8, -0.2f);
    put_f(kPtrSceneOff + 9, 4.f);
    put_f(kPtrSceneOff + 10, 1.f / 1920.f);
    put_f(kPtrSceneOff + 11, 1.f / 1080.f);
    put_f(kPtrSceneOff + 12, -1.f / 1920.f);
    put_f(kPtrSceneOff + 13, 1.f / 1080.f);
    put_f(kPtrSceneOff + 50, 1.f);
    put_f(kPtrCamOff + 0, -78.2667007f);
    put_f(kPtrCamOff + 1, 26.8946991f);
    put_f(kPtrCamOff + 2, -29.7005005f);
    put_f(kPtrCamOff + 3, 1.f);

    *out = std::move(desc);
    return true;
}

} // namespace u2::standalone
