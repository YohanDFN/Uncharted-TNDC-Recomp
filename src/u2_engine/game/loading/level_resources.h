#pragma once
#include <cstddef>
#include <cstdint>
#include <array>
#include <string>
#include <vector>

// Owned inspection snapshot, not a Havok world or executable guest objects.
// Counter names below identify the wire fields; no collision simulation is applied.
struct U2NativeHavokBackgroundCollision {
    struct Instance {
        uint32_t count_20{0}; // Pointed-to +10 object: read at 4F763C.
        std::vector<std::array<uint32_t, 3>> records; // +08 entry +08, stride 12.
    };
    bool decoded{false};
    uint32_t version{0};
    uint32_t instance_count{0}; // Background +18: parallel +08/+10 tables.
    uint32_t shape_count{0}; // Background +30: number of uint16 entries at +28.
    uint32_t static_compound_flags{0}; // +1C, argument to 0xC8160.
    uint8_t mode_flag{0}; // +35.
    uint8_t flag_34{0};
    std::array<uint32_t, 4> metadata_20{}; // First 16 bytes of background +20 target.
    std::vector<uint8_t> metadata_bytes; // Target +10, byte count at +18.
    std::vector<Instance> instances;
    std::vector<uint16_t> shape_entries;
};
// BigPackageLoginResItem 48E3DA..48E3E3 passes metadata+20 inline,
// NOT a payload pointer. All pointers inside that payload must be relocated.
// Failure leaves *out unchanged; no page pointer escapes on success.
bool u2_native_ReadHavokBackgroundCollision(U2NativeHavokBackgroundCollision *out,
    const uint8_t *page, size_t page_size, size_t metadata_offset);

// Native representation of the one established Level property. This is not
// a guest Level layout or a substitute for its constructor.
struct U2NativeLevelInfo {
    uint32_t value{0};
    bool loaded{false};
};

bool u2_native_LoginLevelInfo(U2NativeLevelInfo *level, const uint8_t *page,
                             size_t page_size, size_t metadata_offset);

// Owned resource data, not a guest Level or an applied engine login.
struct U2NativeLevelOffset {
    std::array<float, 3> translation{};
    bool decoded{false};
};
bool u2_native_ReadLevelOffset(U2NativeLevelOffset *out, const uint8_t *page,
                              size_t page_size, size_t metadata_offset);

// Owned snapshot of established camera-definition fields, not a live engine
// Camera or a guest Level. No pointer into a PAK page survives decoding.
struct U2NativeCameraDefinition {
    std::string name;
    std::array<float, 3> position{};
    // Stored vectors at +20 and +14, before CameraManager normalization and
    // quaternion conversion. Axis handedness/view direction is not inferred.
    std::array<float, 3> orientation_axis_a{};
    std::array<float, 3> orientation_axis_b{};
    // Lens parameters at +2C, +30, +34, +38 in CAMERA_TABLE_1.
    float fov_x{0};
    float fov_y{0};
    float near_plane{0};
    float far_plane{0};
    // A non-null +40 selects an external transform instead of these vectors.
    // Keep only its presence: the native reader never follows this pointer.
    bool uses_external_transform{false};
    // Derived from the stored vectors only when the inline path is supported.
    std::array<float, 4> orientation_xyzw{};
    bool orientation_calculated{false};
    std::array<float, 3> translated_position{};
    bool position_translated{false};
    bool is_start{false};
};

// CAMERA_TABLE_1 metadata name/type offsets remain page-relative; its payload
// and record name pointers must already be relocated into this same page.
bool u2_native_ReadCameraDefinitions(std::vector<U2NativeCameraDefinition> *out,
                                     const uint8_t *page, size_t page_size,
                                     size_t metadata_offset);

// Owned LIGHT_TABLE_1 snapshot; no relocated page pointers escape the reader.
struct U2NativeLightProbe {
    float position[3]{};
    float sh_direct[27]{};
    float sh_indirect[27]{};
    float sky_visibility[3]{};
};
struct U2NativeLightTable {
    bool decoded{false};
    uint32_t dynamic_light_count{0};
    bool has_sun_params{false};
    float sun_params[6]{};
    bool has_sun_direction{false};
    float sun_direction[3]{};
    std::vector<U2NativeLightProbe> probes;
};
bool u2_native_ReadLightTable(U2NativeLightTable *out, const uint8_t *page,
                              size_t page_size, size_t metadata_offset);

struct U2NativeEffectEntry {
    uint64_t shader_offset{0};
    uint64_t key{0};
};
struct U2NativeEffectTable {
    bool decoded{false};
    uint32_t variant_count{0};
    std::vector<std::string> fx_names;
    std::vector<std::string> technique_names;
    std::vector<U2NativeEffectEntry> entries;
};
// Metadata type is page-relative; payload pointers must be relocated.
// Publishes an owned snapshot only after every extent and string is valid.
bool u2_native_ReadEffectTable(U2NativeEffectTable *out, const uint8_t *page,
                               size_t page_size, size_t metadata_offset);
bool u2_native_VerifyCatalogMetadataItem(const char *expected_type, const uint8_t *page,
                                         size_t page_size, size_t metadata_offset,
                                         std::string *name_out = nullptr);
