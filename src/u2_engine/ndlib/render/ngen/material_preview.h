#pragma once

#include "geometry_preview.h"

struct U2NativeMaterialScalars {
    bool double_sided{false};
    float translucency{0.f};
    std::array<float, 3> translucency_rgb{0.f, 0.f, 0.f};
    float blend_softness{0.25f};
    float blend_offset{0.f};
    float blend_uv_scale{1.f};
    std::array<float, 3> diffuse2_tint{1.f, 1.f, 1.f};
    std::array<float, 3> blend_color{1.f, 1.f, 1.f};
    bool disable_env_spec{false};
};

// Injecte le canal alpha issu d'une texture de transparence (-trans) dans la
// texture de couleur de base et ses niveaux de mipmaps.
bool u2_native_ApplyAlphaCutoutToTexture(U2NativeTexturePreview *base_image,
                                          const U2NativeTexturePreview &trans_image);

// Détermine si un matériau doit être rendu en double-face d'après ses données
// réelles (.pak) : découpe alpha, translucidité foliaire, ou nom de matériau
// tissu/feuillage.
bool u2_native_MaterialIsDoubleSided(const U2NativeMeshPreview &mesh, bool has_alpha_cutout);

// Extrait les paramètres scalaires de matériau (translucidité, paramètres de
// blend multi-couches et double-face) depuis U2NativeMeshPreview.
bool u2_native_ExtractMaterialScalars(const U2NativeMeshPreview &mesh,
                                      bool has_alpha_cutout,
                                      U2NativeMaterialScalars *out);
