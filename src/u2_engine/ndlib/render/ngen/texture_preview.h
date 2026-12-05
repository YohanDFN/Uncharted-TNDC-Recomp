#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct U2NativeTexturePixels {
    uint32_t width{0},height{0};
    bool srgb{false}; // Preserve encoded RGB values; no lighting/color-space conversion.
    std::vector<uint32_t> rgba; // R in low byte, A in high byte.
};

struct U2NativeTexturePreview {
    uint32_t uid{0},format{0},mip_count{0},width{0},height{0};
    uint32_t layers{0},layout_tag{0},flags{0};
    uint64_t vram_offset{0};
    std::string resource_name,cooked_name;
    std::vector<uint8_t> resident_blocks;
    U2NativeTexturePixels pixels; // Empty for formats/layouts not yet decoded.
    std::vector<U2NativeTexturePixels> mipmaps;
};

struct U2NativeDictionaryTextureDescriptor {
    U2NativeTexturePreview image;
    uint32_t stored_bytes{0};
};

// Decode owned Thin mip levels atomically; pixels remains a separate mip-0 snapshot.
bool u2_native_DecodeTextureMipChain(std::vector<U2NativeTexturePixels> *out,
    uint32_t format,uint32_t width,uint32_t height,uint32_t mip_count,const uint8_t *data,size_t bytes);

// Raw single-page dictionary snapshot: page-relative offsets, no relocations
// or guest pointers. Select one exact cooked filename; never load the VRAM bank.
bool u2_native_FindDictionaryTextureDescriptor(U2NativeDictionaryTextureDescriptor *out,
    const uint8_t *page,size_t page_size,size_t root,const char *cooked_name,uint64_t vram_bytes);

// Owned snapshots from relocated CPU page pointers and a bounded VRAM extent.
// Metadata name/type offsets remain page-relative, as in the package reader.
bool u2_native_ReadTextureTablePreview(std::vector<U2NativeTexturePreview> *out,
    const uint8_t *page,size_t page_size,size_t metadata,
    const uint8_t *vram,size_t vram_size);

// First mip only: BC1 RGBA, Thin1DThin, single 2D layer/sample, block pitch
// rounded up to 8. Does not parse packages, create GPU images or run PS4 code.
bool u2_native_DecodeThinBc1Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height,bool srgb);
bool u2_native_DecodeThinBc4Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height);
bool u2_native_DecodeThinBgra8Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                      size_t bytes,uint32_t width,uint32_t height,bool srgb);
bool u2_native_BuildTitleLogoPreview(U2NativeTexturePixels *out,
    const uint8_t *color,size_t color_bytes,const uint8_t *alpha,size_t alpha_bytes,
    uint32_t width,uint32_t height);
// Combines a Thin BC1 color map (either matching dimensions or tiled power-of-two,
// e.g. 2x2 white-color.tga) with a Thin BC1 (71) or BC4 (80) alpha map.
bool u2_native_BuildColorAlphaPreview(U2NativeTexturePixels *out,
    const uint8_t *color,size_t color_bytes,uint32_t color_w,uint32_t color_h,
    uint32_t alpha_format,const uint8_t *alpha,size_t alpha_bytes,
    uint32_t width,uint32_t height);

bool u2_native_DecodeThinBc5Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height);
bool u2_native_DecodeThinBc3Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height,bool srgb);
bool u2_native_UnswizzleThinToLinear(std::vector<uint8_t> *out,uint32_t format,
                                     uint32_t width,uint32_t height,const uint8_t *data,size_t bytes);
bool u2_native_DecodeResidentTextureForExport(U2NativeTexturePreview *tex);

// Compact 1024x512 Thin BC1 cell, gathered by the package reader. Atomic output;
// <=256 KiB BC1 input, exactly 2 MiB RGBA. Corrects bottom-up asset rows.
bool u2_native_DecodeMenuChapterCell(U2NativeTexturePixels *out,const uint8_t *blocks,size_t bytes);
void u2_native_FlipTexturePreviewRows(U2NativeTexturePixels &image);

// Decode an uncompressed 32-bit RGBA/BGRA DDS (e.g. u2data/data/post/textured-fog-alpha.dds)
// with all resident mip levels into U2NativeTexturePixels (R in low byte, A in high byte).
bool u2_native_DecodeUncompressedDds32(std::vector<U2NativeTexturePixels> *out,
                                       const uint8_t *data,size_t bytes);
bool u2_native_LoadUncompressedDds32FromFile(std::vector<U2NativeTexturePixels> *out,
                                             const char *path);
