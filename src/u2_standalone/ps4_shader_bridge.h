#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace u2::standalone {

// Extracted PS4 GCN shader bytecode from an OrbShdr record inside a .pak or .psarc archive.
// ADR-007: zero PS4 CPU code execution; GPU shader bytecode is recompiled to native Vulkan SPIR-V.
struct Ps4GcnShaderBlob {
    uint32_t pgm_hash{0};
    uint32_t code_bytes{0};
    std::vector<uint32_t> code;
};

// Minimal host-side descriptor metadata needed by bbgpu's GCN->SPIR-V recompiler when no PS4 GPU
// register file is present. Descriptors live purely in host memory (never guest pointers).
struct Ps4PixelCompileDesc {
    struct Input {
        uint8_t param_index{};
        bool is_default{};
        bool is_flat{};
        uint8_t default_value{};
    };

    uint32_t num_inputs{1};
    uint32_t ps_input_ena{};  // SPI_PS_INPUT_ENA
    uint32_t ps_input_addr{}; // SPI_PS_INPUT_ADDR
    std::array<Input, 32> inputs{};
    bool supports_fragment_shader_barycentric{false};
    bool needs_manual_interpolation{false};
    bool output_fp16{false}; // RT0 memory format: true = 16_16_16_16 FLOAT, false = 8_8_8_8
    bool output_srgb{false}; // 8_8_8_8 SRGB instead of UNORM
    // Raw AmdGpu::ShaderExportFormat (SPI_SHADER_COL_FORMAT, RT0): 4 = ABGR_FP16, 5 = ABGR_UNORM16,
    // 9 = ABGR_32. Independent from the RT memory format; compressed exports (`exp compr`) need 4..8.
    uint32_t export_format{9};
    bool needs_buffer_offsets{false};
    // User data and optional host-owned descriptor table referenced by an SGPR pair.
    struct TablePatch {
        uint32_t dword_offset{};
        uint32_t target_dword{};
    };
    std::array<uint32_t, 16> user_data{};
    std::vector<uint32_t> descriptor_table;
    int32_t table_sgpr_pair{-1}; // If >= 0 (e.g. 0 or 2), writes &descriptor_table[0] into user_data[pair..pair+1].
    int32_t second_table_sgpr_pair{-1};
    uint32_t second_table_dword_offset{0};
    std::vector<TablePatch> table_patches;
};

struct Ps4RecompiledShader {
    uint32_t pgm_hash{0};
    std::vector<uint32_t> spirv;
    std::vector<uint32_t> flattened_ud_buf;
    uint32_t num_buffers{0};
    uint32_t num_images{0};
    uint32_t num_samplers{0};
    uint32_t num_user_data_regs{0};
    bool from_cache{false};
    bool valid{false};
};

// Scans a raw memory buffer (.pak or .psarc) and counts valid OrbShdr shader records.
size_t u2_native_ScanOrbShdrCount(const uint8_t* data, size_t size);

// Extracts a specific OrbShdr shader by its 32-bit pgm_hash from a raw memory buffer.
bool u2_native_ExtractOrbShdrFromBytes(const uint8_t* data, size_t size,
                                       uint32_t target_hash, Ps4GcnShaderBlob* out);

// Extracts a specific OrbShdr shader by its 32-bit pgm_hash from a file on disk.
bool u2_native_ExtractOrbShdrFromFile(const char* file_path, uint32_t target_hash,
                                      Ps4GcnShaderBlob* out);

// Recompiles an extracted PS4 GCN pixel shader blob to native Vulkan SPIR-V using bbgpu's
// shader_recompiler. If cache_dir is non-null and non-empty, caches/loads <cache_dir>/<hash>.spv.
bool u2_native_RecompilePs4PixelShader(const Ps4GcnShaderBlob& blob,
                                       const Ps4PixelCompileDesc& desc,
                                       Ps4RecompiledShader* out,
                                       const char* cache_dir = nullptr);

// Builds the #48 compile descriptor from 16 captured user-data and 52 SRT dwords.
// Resource addresses are removed. The SRT pointer is installed only during compilation.
bool u2_native_LoadPs4Tonemap3371ae8dDesc(const char* capture_path, Ps4PixelCompileDesc* out);

// Builds the compile metadata for the PS4 gamma (#51) or luma (#52) pass.
bool u2_native_BuildPs4GammaLumaDesc(uint32_t pgm_hash, Ps4PixelCompileDesc* out);

// Builds the compile metadata for the PS4 FXAA (#53, 0x749bbec9) pass.
bool u2_native_BuildPs4Fxaa749bbec9Desc(Ps4PixelCompileDesc* out);

// Builds the compile metadata for the PS4 full-screen fog pass (#29, 0x84adaaea).
bool u2_native_BuildPs4Fog84adaaeaDesc(Ps4PixelCompileDesc* out);

// Builds the compile metadata for the PS4 480x270 fog noise pass (#24, 0xe743d3d2).
bool u2_native_BuildPs4FogNoiseE743d3d2Desc(Ps4PixelCompileDesc* out);

// Builds the compile metadata for the PS4 #21 opaque material shader (0x55af766b, ADR-007 Palier 3).
bool u2_native_BuildPs4Opaque55af766bDesc(Ps4PixelCompileDesc* out);

struct Ps4BakedMaterialParams {
    std::array<float, 3> diffuse2_tint{1.f, 1.f, 1.f};
    std::array<float, 3> blend_color{1.f, 1.f, 1.f};
    std::array<float, 3> translucency_rgb{0.f, 0.f, 0.f};
    float blend_softness{0.23f};
    float blend_uv_scale{1.f};
};

// Builds compile metadata for the 6 baked menu-temple #21 shaders
// (0x55af766b, 0xf1ef5c58, 0x56f7ad4c, 0x6d84e189, 0x8bfd9667, 0xc215c20d).
bool u2_native_BuildPs4BakedOpaqueDesc(uint32_t pgm_hash,
                                       const Ps4BakedMaterialParams& mat,
                                       Ps4PixelCompileDesc* out);

// Builds compile metadata for SH-matrix actor #21 shaders (0x617ebf88 banners, 0xa3abc74e willow leaves).
bool u2_native_BuildPs4ActorShDesc(uint32_t pgm_hash,
                                   const std::array<std::array<float, 4>, 9>& sh_bands,
                                   Ps4PixelCompileDesc* out);

} // namespace u2::standalone
