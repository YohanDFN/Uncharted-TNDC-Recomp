// Uncharted 2: Among Thieves — Native package request registry
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "game/loading/level_resources.h"
#include "ndlib/render/ngen/geometry_preview.h"
#include "ndlib/render/ngen/texture_preview.h"

struct U2NativeAnimatedActorRig {
    size_t mesh_index{0};
    std::string anim_package;
    std::string anim_clip; // empty => first/embedded clip in anim_package
    U2NativeJointHierarchyPreview hierarchy;
    U2NativeActorPlacementPreview placement;
    U2NativeMeshPreview bind_mesh; // unskinned, unplaced bind-pose mesh
};

struct U2NativeTitleActorsPreview {
    std::vector<U2NativeActorPlacementPreview> placements;
    std::vector<U2NativeMeshPreview> meshes;
    std::vector<U2NativeTexturePreview> textures;
    std::vector<U2NativeAnimatedActorRig> animated_rigs;
};

struct U2NativeFxSpawnerPreview {
    std::string name;
    std::string fx_name;
    std::array<float, 3> position{};
    std::array<float, 4> orientation{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 3> color{1.0f, 1.0f, 1.0f};
    float alpha{1.0f};
    float scale{1.0f};
};

// Reads FX spawners (CRC 0xA51C3C09) from <package_name>-ingame10.pak SPAWNER_GROUP.
bool u2_native_LoadLevelFxSpawners(const char *package_name, std::vector<U2NativeFxSpawnerPreview> *out);

struct U2NativeSpawnerCameraPreview {
    std::string name;
    std::array<float, 3> position{};
    std::array<float, 4> orientation_xyzw{0.0f, 0.0f, 0.0f, 1.0f};
    float fov_deg{0.0f};
    bool has_fov{false};
};

// Reads the first camera spawner (CRC 0x738BF818, e.g. menu-camera-1) from
// <package_name>-ingame10.pak SPAWNER_GROUP. Preserves *out on failure.
bool u2_native_LoadLevelSpawnerCamera(const char *package_name, U2NativeSpawnerCameraPreview *out);

// Reads SimpleActor resource references for any <package_name>-ingame10.pak; static stored pose.
bool u2_native_LoadLevelActorsPreview(const char *package_name, U2NativeTitleActorsPreview *out);
bool u2_native_LoadLevelStartCharacters(const char *package_name, U2NativeTitleActorsPreview *out);
// Reads the title's explicit SimpleActor resource references; static stored pose.
bool u2_native_LoadTitleActorsPreview(U2NativeTitleActorsPreview *out);

struct U2NativePakManifestLevel {
    std::string level_name;
    std::string level_id;
    std::vector<std::string> packages;
    std::vector<std::string> caches;
    std::vector<std::string> actors;
    std::vector<std::string> package_ts;
    std::vector<std::string> sound_banks;
};

struct U2NativePakManifest {
    std::vector<U2NativePakManifestLevel> levels;
    std::vector<std::string> unique_packages;
    std::vector<std::string> unique_actors;
    std::vector<std::string> unique_package_ts;
    std::vector<std::string> unique_sound_banks;
};

// Parses pak22_ps4.txt manifest text into host-owned level & asset dependency tables.
bool u2_native_ReadPakManifest(const char *data, size_t size, U2NativePakManifest *out);
bool u2_native_LoadPakManifest(U2NativePakManifest *out,
                               const char *virtual_path = "/app0/u2data/build/main/pak22_ps4.txt");
std::string u2_native_ResolveManifestPackageName(const std::string &manifest_name);

struct U2NativePakTextureDescSummary {
    uint32_t layers{0};
    uint32_t format{0};
    uint32_t flags{0};
    uint32_t layout_tag{0};
    uint32_t mip_count{0};
    uint32_t width{0};
    uint32_t height{0};
    uint32_t stored_bytes{0};
    std::string resource_name;
    std::string cooked_name;
};

struct U2NativePakSummary {
    uint32_t page_count{0};
    uint64_t vram_bytes{0};
    std::vector<std::string> resource_types;
    std::vector<std::string> login_types;
    std::vector<U2NativePakTextureDescSummary> texture_descs;
};

// Stateless PAK reader/auditor: relocates pages and reads resource/texture summaries
// without consuming slots in the 64-entry runtime s_requests registry.
bool u2_native_InspectPakStateless(const char *guest_path, U2NativePakSummary *out);
bool u2_native_RunGlobalPakTextureAudit(const char *host_u2data_main_dir);

#ifndef ABI
#if defined(_WIN32)
#define ABI __attribute__((sysv_abi))
#else
#define ABI
#endif
#endif

enum class U2NativePackageState : uint32_t {
    Missing = 0,
    Resolved = 1,
    Ready = 2,
};

struct U2NativePackageInfo {
    const char *name;
    const char *guest_path;
    uint32_t string_id;
    U2NativePackageState state;
    uint64_t file_size;
    bool header_inspected;
    uint32_t page_count;
    uint32_t page_table_offset;
    bool first_page_verified;
    uint32_t first_page_offset;
    uint32_t first_page_size;
    uint32_t local_fixups;
    uint32_t pending_fixups;
    uint32_t second_page_size;
    bool pointers_relocated;
    uint32_t catalog_resources;
    uint32_t login_resources;
    bool level_info_loaded;
    uint32_t level_info_value;
    bool camera_definitions_decoded;
    uint32_t camera_definitions;
    bool level_offset_decoded;
    bool texture_table_loaded;
    uint32_t texture_images,texture_images_decoded;
    uint64_t vram_file_offset,vram_bytes;
};

extern "C" {
// Owned collision snapshot, safe across request reset and page release.
bool u2_cpp_PackageMgr_GetHavokBackgroundCollision(const char *package,
                                                 U2NativeHavokBackgroundCollision *out);
// Owned snapshot, safe across request reset and page release.
bool u2_cpp_PackageMgr_GetLightTable(const char *package, U2NativeLightTable *out);
// Borrowed immutable table; invalidated by request reset. Do not race a reset.
const U2NativeEffectTable *u2_cpp_PackageMgr_GetEffectTable(const char *package_name);
bool u2_cpp_PackageMgr_InspectVramExtent(const uint8_t *header,size_t header_size,uint64_t file_size,
                                       uint64_t *offset,uint64_t *bytes);
bool u2_cpp_PackageMgr_GetNativeTexturePreview(const char *package,size_t index,U2NativeTexturePreview *out);
// On-demand owned preview only. One uncompressed dictionary page and one BC1
// chain, bounded reads; no streaming state, guest object or registry mutation.
bool u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview(const char *dictionary,const char *cooked_name,
                                                         U2NativeTexturePreview *out);
// Captured menu logo2 BC1 + BC4 mask pair, owned first-mip preview only.
bool u2_cpp_PackageMgr_LoadNativeTitleLogoPreview(U2NativeTexturePixels *out);
// Captured menu-edge (edge-shadow) BC1 + BC4 mask pair, owned first-mip preview only.
bool u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview(U2NativeTexturePixels *out);
bool u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(uint32_t atlas_index,U2NativeTexturePixels *out);
bool u2_cpp_PackageMgr_LoadNativeMenuEdgePreview(U2NativeTexturePixels *out);
// Captured hud.pak MenuDrawer textures: selector 3 (white-color + paper-grime)
// and selector 13 (paint-strip-thin color + transparency), owned first-mip RGBA32.
bool u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview(U2NativeTexturePixels *out);
bool u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview(U2NativeTexturePixels *out);
bool u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(const char *package,size_t mesh,size_t reference,
                                                      U2NativeTexturePreview *out);
bool u2_cpp_PackageMgr_GetNativeGeometryPreview(const char *package, std::vector<U2NativeMeshPreview> *out);
bool u2_cpp_PackageMgr_GetNativeForegroundSectionPreview(const char *package, U2NativeForegroundSectionPreview *out);
bool u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(const char *package, U2NativeJointHierarchyPreview *out);
bool u2_cpp_PackageMgr_GetNativeAnimPreview(const char *package, const char *anim_name, U2NativeAnimClipPreview *out);
bool u2_cpp_PackageMgr_GetFirstNativeAnimPreview(const char *package, U2NativeAnimClipPreview *out);
bool u2_cpp_PackageMgr_EvaluateNativeAnimAtTime(const char *package, const char *anim_name, float time_sec,
                                                U2NativeAnimClipPreview *out);
bool u2_cpp_PackageMgr_GetNativeLevelOffset(const char *package, U2NativeLevelOffset *out);
bool u2_cpp_PackageMgr_GetNativeCamera(const char *package, size_t index,
                                     U2NativeCameraDefinition *out);
bool u2_cpp_PackageMgr_ReadLoginTypes(const uint8_t *header, size_t header_size,
                                    const uint8_t *page0, size_t size0,
                                    const uint8_t *page1, size_t size1,
                                    std::vector<std::string> *types);
const char *u2_cpp_PackageMgr_GetLoginType(const char *package, size_t index);
bool u2_cpp_PackageMgr_ReadResourceTypes(const uint8_t *page, size_t size,
                                       std::vector<std::string> *types);
size_t u2_cpp_PackageMgr_CountResourceType(const char *package, const char *type);
bool u2_cpp_PackageMgr_RelocatePages(const uint8_t *header, size_t header_size,
                                   uint8_t *page0, size_t size0, uint8_t *page1, size_t size1,
                                   bool *relocated);
bool u2_cpp_PackageMgr_AuditFixups(const uint8_t *header, size_t header_size,
                                 const uint8_t *page, size_t page_size,
                                 uint32_t *local, uint32_t *pending);
bool u2_cpp_PackageMgr_CheckPage(const uint8_t *entry, size_t entry_size,
                               uint64_t file_size, const uint8_t *page, size_t page_size);
bool u2_cpp_PackageMgr_InspectHeader(const uint8_t *prefix, size_t prefix_size,
                                  uint64_t file_size, uint32_t *page_count,
                                  uint32_t *page_table_offset);
struct U2NativeLoginResourceEntry {
    std::string type_name;
    bool logged_in{false};
    uint32_t resource_count{0};
};

struct U2NativePackageLoginStatus {
    std::string package_name;
    uint32_t total_entries{0};
    uint32_t logged_entries{0};
    std::vector<U2NativeLoginResourceEntry> entries;
};

bool ABI u2_cpp_PackageMgr_RequestPackage(void *mgr, const char *name);
bool u2_cpp_PackageMgr_GetLoginStatus(const char *package_name, U2NativePackageLoginStatus *out);
const U2NativePackageInfo *u2_cpp_PackageMgr_FindNativeRequest(const char *name);
size_t u2_cpp_PackageMgr_GetNativeRequestCount(void);
void u2_cpp_PackageMgr_ResetNativeRequestsForTests(void);
}
