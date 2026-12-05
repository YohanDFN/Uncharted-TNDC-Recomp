#pragma once

#include "ndlib/render/ngen/texture_preview.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>

struct U2AssetTextureExportStats {
    size_t paks_scanned{0};
    size_t paks_failed{0};
    size_t textures_seen{0};
    size_t png_written{0};
    size_t dds_written{0};
    size_t dictionary_upgraded{0};
    size_t skipped_unsupported{0};
};

// Encodes an RGBA8 image into an in-memory PNG buffer using miniz.
bool u2_export_EncodePngRgba(const U2NativeTexturePixels &pixels,
                             std::vector<uint8_t> *out_png);

// Writes a zlib-compressed RGBA8 PNG file using miniz.
bool u2_export_WritePngRgba(const std::filesystem::path &out_path,
                            const U2NativeTexturePixels &pixels);

// Writes a standard DDS + DX10 file with linear un-swizzled mip-0 data.
bool u2_export_WriteDds(const std::filesystem::path &out_path,
                        const U2NativeTexturePreview &tex);

// Statelessly extracts PNG + DDS textures from a single .pak into out_dir/<pak_stem>/.
bool u2_export_ExtractPakTextures(const char *pak_guest_path,
                                  const char *out_dir,
                                  U2AssetTextureExportStats *stats,
                                  bool only_if_missing = false);

// Extracts all textures across pak22/ps4 and actor27/ps4 into out_dir.
bool u2_export_ExtractAllTextures(const char *host_u2data_main_dir,
                                  const char *out_dir,
                                  U2AssetTextureExportStats *out_stats = nullptr);

// Extracts menu.pak UI textures + remaining resident layout_tag=3 / layers=2 textures
// without re-writing already extracted files.
bool u2_export_ExtractMissingTextures(const char *host_u2data_main_dir,
                                      const char *out_dir,
                                      U2AssetTextureExportStats *out_stats = nullptr);
