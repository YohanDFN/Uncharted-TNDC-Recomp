#pragma once

#include "../../io/package_manager.h"

#include <array>
#include <cstdint>
#include <vector>

struct U2NativeGodrayVertex {
    std::array<float, 3> position{};
    std::array<float, 2> uv{};
    std::array<float, 4> attr1{};
};

struct U2NativeParticleVertex {
    std::array<float, 3> position{};
    std::array<float, 4> color{};
    std::array<float, 2> uv{};
};

struct U2NativeGodrayPartParams {
    float barndoor_half_width{4.25f};
    float barndoor_half_depth{1.20f};
    float barndoor_length{16.0f};
    std::array<float, 3> barndoor_color_tint{1.f, 0.90f, 0.72f};
    float skinny_half_width{0.42f};
    float skinny_top{0.0f};
    float skinny_bottom{10.5f};
    std::array<float, 3> skinny_color_tint{1.f, 0.90f, 0.72f};
    std::array<std::array<float, 2>, 4> barndoor_offsets{{{0.0f, -1.2f}, {-1.2f, 0.0f}, {0.0f, 1.2f}, {1.2f, 0.0f}}};
    uint32_t barndoor_offset_count{4};
    float barndoor_length_min{15.0f};
    float barndoor_length_max{17.0f};
    float skinny_length_min{9.0f};
    float skinny_length_max{12.0f};
    // C120e: PS4 eboot.elf 0xD27F6F-0xD28095 angular fade (part-menu.bin +0x40 bit 0x40000, +0x164 hi, +0x168 lo).
    std::array<bool, 4> barndoor_angular_fade{true, true, true, true};
    std::array<float, 4> barndoor_fade_hi{0.22495216f, 0.22495216f, 0.22495216f, 0.22495216f};
    std::array<float, 4> barndoor_fade_lo{0.06975774f, 0.06975774f, 0.06975774f, 0.06975774f};
    bool skinny_angular_fade{true};
    float skinny_fade_hi{0.22495216f};
    float skinny_fade_lo{0.06975774f};
};

// Évalue le fondu angulaire exact de l'ELF PS4 (0xD27F6F-0xD28095) :
// d = |dot(N, normalize(eye - P))|, t = clamp((d - lo) / (hi - lo), 0, 1), fade = t^2 * (3 - 2t).
float u2_native_EvalGodrayAngularFade(const std::array<float, 3> &top_center,
                                      const std::array<float, 3> &normal,
                                      const std::array<float, 3> &eye,
                                      float fade_lo,
                                      float fade_hi);

// Décode les paramètres d'émetteurs godrays (barndoor / skinny-hres) depuis
// un fichier DC00 part-module (ex: dc2/part-module/part-menu.bin).
bool u2_native_LoadMenuFxParamsFromPartModule(const char *virtual_path,
                                              U2NativeGodrayPartParams *out);

// Parse un buffer DC00 part-module en mémoire.
bool u2_native_ParseMenuFxParamsFromPartModule(const uint8_t *bytes,
                                               size_t size,
                                               U2NativeGodrayPartParams *out);

// Construit les quads godrays (barndoor et skinny-hres) depuis les spawners
// extraits du .pak en utilisant l'orientation réelle de chaque spawner.
// Lorsque camera_eye est fourni, applique le fondu angulaire PS4 (0xD27F6F-0xD28095).
bool u2_native_BuildGodrayQuads(const std::vector<U2NativeFxSpawnerPreview> &spawners,
                                std::vector<U2NativeGodrayVertex> *out_vertices,
                                std::vector<uint16_t> *out_indices,
                                const U2NativeGodrayPartParams *params = nullptr,
                                const std::array<float, 3> *camera_eye = nullptr);

// Construit les quads de particules de poussière (menu-light-dust) depuis les
// spawners extraits du .pak.
bool u2_native_BuildDustParticleQuads(const std::vector<U2NativeFxSpawnerPreview> &spawners,
                                      std::vector<U2NativeParticleVertex> *out_vertices,
                                      std::vector<uint16_t> *out_indices);
