#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "texture_preview.h"

// Owned material references, not decoded images or shader/sampler bindings.
struct U2NativeTextureReferencePreview {
    std::string parameter_name;
    std::string source_path;
    std::string cooked_name;
    uint32_t cooked_name_hash{0};
    int32_t texture_index{-1}; // Geometry-local table, not a GPU texture index.
    int32_t image_index{-1}; // Owned TEXTURE_TABLE snapshot, independent of texture_index.
};

// Original named float32 values, owned independently of the relocated PAK page.
// The entry's +10 field is a component count, not a shader type or lighting rule.
// Only the observed scalar/float2/float3/float4 encodings are supported here.
struct U2NativeMaterialParameterPreview {
    std::string name;
    std::vector<float> values;
};

// Owned preview geometry; not a guest Mesh or a completed geometry login.
struct U2NativeMeshPreview {
    std::string name;
    // Original geometry-local material reference, resolved like PrepareBinary.
    // This is not a shader instance or a texture binding. Missing lookup = -1.
    std::string material_name;
    uint32_t material_name_hash{0};
    int32_t material_index{-1};
    std::vector<U2NativeTextureReferencePreview> material_textures;
    std::vector<U2NativeMaterialParameterPreview> material_parameters;
    std::vector<std::array<float, 3>> positions;
    // Optional attribute ID 2, R16G16B16A16Float. Preserve all four components;
    // no normalization or assumption about the original lighting model.
    std::vector<std::array<float, 4>> normals;
    // Optional attribute ID 1, R16G16Float. Preserve negative and tiled coordinates.
    // GPU texture binding and sampler addressing remain separate work.
    std::vector<std::array<float, 2>> texcoords;
    // Optional attribute ID 4 (0x0A080004), R16G16B16A16Float (stride 8): per-vertex blend/color stream.
    std::vector<std::array<float, 4>> vertex_colors;
    // Optional instance attribute ID 8 (0x0A080008): baked RGB and shadow W.
    std::vector<std::array<float, 4>> baked_radiosity;
    // Optional attribute ID 12 (0x0C), 4-byte skinning indices (0x2204000C, stride 4).
    std::vector<std::array<uint8_t, 4>> skin_indices;
    // Optional MeshDesc+0x60 global hierarchy joint indices and weights; unused lanes are zero.
    std::vector<std::array<uint8_t, 4>> global_skin_indices;
    std::vector<std::array<float, 4>> skin_weights;
    std::vector<std::array<uint16_t, 3>> triangles;
};

// Supports the established first position stream: one attribute, ID/offset 0,
// R32G32B32Float (format 6), stride 12. Optional normal attribute ID 2 supports
// only offset 0, size/stride 8, format 10. Optional UV attribute ID 1 supports
// offset 0, size/stride 4, format 34. Other encodings/cross-page pointers fail.
bool u2_native_ReadGeometryPreview(std::vector<U2NativeMeshPreview> *out,
                                   const uint8_t *page, size_t page_size,
                                   size_t metadata_offset);
bool u2_native_ReadGeometryPreviewMulti(std::vector<U2NativeMeshPreview> *out,
                                        const uint8_t *const *pages, const size_t *page_sizes,
                                        size_t page_count, size_t page_index,
                                        size_t metadata_offset);

// Observed descriptor filename = geometry cooked name + literal ".ndb".
bool u2_native_TextureImageMatchesReference(const U2NativeTextureReferencePreview &reference,
                                           const U2NativeTexturePreview &image);

// Host preview association by cooked resource filename, not an engine shader binding.
// Missing/ambiguous names fail without changing any prior image indices.
bool u2_native_BindGeometryTexturePreviews(std::vector<U2NativeMeshPreview> *meshes,
                                         const std::vector<U2NativeTexturePreview> &images);

struct U2NativeActorPlacementPreview {
    std::string name, asset;
    std::array<float,3> position{};
    std::array<float,4> orientation{};
    std::string spawn_anim_clip;
};

// Raw, unrelocated SPAWNER_GROUP page. Only SimpleActor records without a
// parent are supported. Other entity classes are not returned.
bool u2_native_ReadSimpleActorPlacements(std::vector<U2NativeActorPlacementPreview> *out,
    const uint8_t *page,size_t size,size_t metadata);

// Static stored geometry pose, no skeletal animation or cloth simulation.
bool u2_native_PlaceActorGeometry(std::vector<U2NativeMeshPreview> *meshes,
    const U2NativeActorPlacementPreview &placement);

struct U2NativeForegroundSectionPreview {
    std::string prototype_name;
    uint64_t section_hash{0};
    std::vector<uint64_t> joint_hashes;
};
bool u2_native_ReadForegroundSectionPreviewMulti(
    U2NativeForegroundSectionPreview *out,
    const uint8_t *const *pages,const size_t *sizes,size_t page_count,
    size_t page_index,size_t metadata);

struct U2NativeJointPreview {
    int32_t parent_index{-1};
    uint32_t hash{0};
    std::string name;
    std::array<float, 4> local_scale{1.0f, 1.0f, 1.0f, 0.0f};
    std::array<float, 4> local_rotation{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 4> local_translation{0.0f, 0.0f, 0.0f, 0.0f};
    std::array<std::array<float, 4>, 3> inv_bind_rows{};
};

struct U2NativeJointHierarchyPreview {
    uint32_t hierarchy_hash{0};
    uint16_t num_animated_joints{0};
    std::vector<U2NativeJointPreview> joints;
};

bool u2_native_ReadJointHierarchyPreviewMulti(
    U2NativeJointHierarchyPreview *out,
    const uint8_t *const *pages,const size_t *sizes,size_t page_count,
    size_t page_index,size_t metadata);

// Row-major world bind matrices for the animated joints; preserves *out_world on failure.
bool u2_native_ComputeJointWorldBindMatrices(
    const U2NativeJointHierarchyPreview &jh,
    std::vector<std::array<float, 16>> *out_world);

// Row-major world * inverse bind for animated joints; preserves *out_skin on failure.
bool u2_native_ComputeSkinMatrices(
    const U2NativeJointHierarchyPreview &jh,
    const std::vector<std::array<float, 16>> &world_matrices,
    std::vector<std::array<float, 16>> *out_skin);

// CPU linear blend skinning of positions; preserves *out_positions on failure.
bool u2_native_SkinPositionsLBS(
    const U2NativeMeshPreview &mesh,
    const std::vector<std::array<float, 16>> &skin_matrices,
    std::vector<std::array<float, 3>> *out_positions);

// CPU linear blend skinning of positions and optional normals; preserves outputs on failure.
bool u2_native_SkinMeshLBS(
    const U2NativeMeshPreview &mesh,
    const std::vector<std::array<float, 16>> &skin_matrices,
    std::vector<std::array<float, 3>> *out_positions,
    std::vector<std::array<float, 4>> *out_normals);

struct U2NativeAnimJointSamplePreview {
    uint16_t joint_index{0};
    uint8_t channel_mask{0x7}; // bit 0=scale, bit 1=rotation, bit 2=translation
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    std::array<float, 4> rotation{0.0f, 0.0f, 0.0f, 1.0f};
    std::array<float, 3> translation{0.0f, 0.0f, 0.0f};
};

struct U2NativeAnimClipPreview {
    std::string name;
    uint32_t hierarchy_hash{0};
    uint16_t frame_count{0};
    float fps{0.0f};
    std::vector<U2NativeAnimJointSamplePreview> samples;
};

// Decodes ANIM (0x41430104) metadata and static 0x0316/0x0318 channels; preserves *out on failure.
bool u2_native_ReadAnimPreviewMulti(
    U2NativeAnimClipPreview *out,
    const uint8_t *const *pages, const size_t *sizes, size_t page_count,
    size_t page_index, size_t metadata);

bool u2_native_ReadAnimFrameMulti(
    U2NativeAnimClipPreview *out,
    const uint8_t *const *pages, const size_t *sizes, size_t page_count,
    size_t page_index, size_t metadata,
    uint32_t frame_index, float frac);

// Evaluates row-major world matrices by overriding bind SRT with clip.samples; preserves *out_world on failure.
bool u2_native_EvaluateAnimPoseWorld(
    const U2NativeJointHierarchyPreview &jh,
    const U2NativeAnimClipPreview &clip,
    std::vector<std::array<float, 16>> *out_world);

bool u2_native_EvaluateAnimPoseBlended(
    const U2NativeJointHierarchyPreview &jh,
    const U2NativeAnimClipPreview &clip_a,
    const U2NativeAnimClipPreview &clip_b,
    float alpha,
    std::vector<std::array<float, 16>> *out_world);
