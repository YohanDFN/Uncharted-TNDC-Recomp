#pragma once

#include "game/loading/level_resources.h"
#include "ndlib/render/ngen/geometry_preview.h"
#include "ndlib/render/ngen/texture_preview.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

struct U2AssetGlbExportStats {
    size_t paks_scanned{0};
    size_t paks_failed{0};
    size_t glb_written{0};
    size_t json_written{0};
    size_t skipped_no_geometry{0};
    size_t meshes_exported{0};
    size_t skins_exported{0};
    size_t anims_exported{0};
};

// Writes a self-contained glTF 2.0 binary (.glb) with meshes, UVs, normals,
// optional embedded PNG materials, optional skinning (JOINTS_0/WEIGHTS_0 + skeleton),
// and optional ANIM pose track.
bool u2_export_WriteGlb(const std::filesystem::path &out_path,
                        const std::vector<U2NativeMeshPreview> &meshes,
                        const U2NativeJointHierarchyPreview *skeleton = nullptr,
                        const U2NativeAnimClipPreview *anim = nullptr,
                        const std::vector<U2NativeTexturePreview> *textures = nullptr);

// Writes level metadata (offset, cameras, lights, effects, actor placements) as JSON.
bool u2_export_WriteLevelJson(const std::filesystem::path &out_path,
                              const char *package_name,
                              const U2NativeLevelOffset &offset,
                              const std::vector<U2NativeCameraDefinition> &cameras,
                              const U2NativeLightTable &lights,
                              const U2NativeEffectTable *effects = nullptr,
                              const std::vector<U2NativeActorPlacementPreview> *actors = nullptr);

// Exports a single .pak (actor or level) to .glb (+ .json for levels).
bool u2_export_ExtractPakGlb(const char *pak_guest_path,
                             const char *out_dir,
                             bool is_level_pak,
                             U2AssetGlbExportStats *stats = nullptr);

// Exports all actors (actor27/ps4) and levels (pak22/ps4) to out_dir/{actors,levels}/.
bool u2_export_ExtractAllGlb(const char *host_u2data_main_dir,
                             const char *out_dir,
                             U2AssetGlbExportStats *out_stats = nullptr);
