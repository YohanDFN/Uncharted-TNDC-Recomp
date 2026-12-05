#include "material_preview.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string_view>

namespace {

bool valid_pixels(const U2NativeTexturePixels &px) {
    return px.width > 0 && px.height > 0 &&
           px.rgba.size() == size_t(px.width) * size_t(px.height);
}

void apply_alpha_level(U2NativeTexturePixels &color, const U2NativeTexturePixels &trans) {
    if (!valid_pixels(color) || !valid_pixels(trans)) return;
    for (uint32_t y = 0; y < color.height; ++y) {
        const uint32_t ty = y * trans.height / color.height;
        for (uint32_t x = 0; x < color.width; ++x) {
            const uint32_t tx = x * trans.width / color.width;
            const uint32_t tp = trans.rgba[size_t(ty) * trans.width + tx];
            const uint32_t a = std::max({tp & 255u, (tp >> 8) & 255u, (tp >> 16) & 255u});
            uint32_t &dst = color.rgba[size_t(y) * color.width + x];
            dst = (dst & 0x00FFFFFFu) | (a << 24);
        }
    }
}

bool contains_ci(std::string_view haystack, std::string_view needle) {
    if (needle.empty() || haystack.size() < needle.size()) return false;
    auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
                          [](unsigned char a, unsigned char b) {
                              return std::tolower(a) == std::tolower(b);
                          });
    return it != haystack.end();
}

float extract_translucency(const U2NativeMeshPreview &mesh, std::array<float, 3> *rgb = nullptr) {
    if (rgb) *rgb = {};
    for (const auto &param : mesh.material_parameters) {
        if (param.name == "g_cTranslucencyColor_fTranslucencyScale" && param.values.size() == 4) {
            for (float value : param.values) {
                if (!std::isfinite(value) || value < 0.f) return 0.f;
            }
            const float scale = param.values[3];
            if (scale <= 0.f || !(param.values[0] > 0.f || param.values[1] > 0.f || param.values[2] > 0.f)) return 0.f;
            const std::array<float, 3> scaled_rgb{
                param.values[0] * scale, param.values[1] * scale, param.values[2] * scale};
            const float avg = (param.values[0] + param.values[1] + param.values[2]) / 3.f;
            const float scaled = avg * scale;
            if (!std::isfinite(scaled) ||
                !std::all_of(scaled_rgb.begin(), scaled_rgb.end(), [](float value) { return std::isfinite(value); })) return 0.f;
            if (rgb) *rgb = scaled_rgb;
            return scaled;
        }
    }
    return 0.f;
}

} // namespace

bool u2_native_ApplyAlphaCutoutToTexture(U2NativeTexturePreview *base_image,
                                          const U2NativeTexturePreview &trans_image) {
    if (!base_image || !valid_pixels(base_image->pixels) || !valid_pixels(trans_image.pixels)) {
        return false;
    }
    apply_alpha_level(base_image->pixels, trans_image.pixels);
    for (auto &mip : base_image->mipmaps) {
        const auto trans = std::find_if(trans_image.mipmaps.begin(), trans_image.mipmaps.end(),
                                        [&](const auto &level) {
                                            return level.width == mip.width && level.height == mip.height;
                                        });
        apply_alpha_level(mip, trans == trans_image.mipmaps.end() ? trans_image.pixels : *trans);
    }
    return true;
}

bool u2_native_MaterialIsDoubleSided(const U2NativeMeshPreview &mesh, bool has_alpha_cutout) {
    if (has_alpha_cutout || extract_translucency(mesh) > 0.f) {
        return true;
    }
    for (std::string_view tag : {"cloth", "leaf", "foliage"}) {
        if (contains_ci(mesh.material_name, tag) || contains_ci(mesh.name, tag)) {
            return true;
        }
    }
    return false;
}

bool u2_native_ExtractMaterialScalars(const U2NativeMeshPreview &mesh,
                                      bool has_alpha_cutout,
                                      U2NativeMaterialScalars *out) {
    if (!out) return false;
    U2NativeMaterialScalars scalars{};
    scalars.translucency = extract_translucency(mesh, &scalars.translucency_rgb);
    scalars.double_sided = u2_native_MaterialIsDoubleSided(mesh, has_alpha_cutout);
    // C121c: PS4 617ebf88 banners have I = 0 (fd[134] = 0, #14 output = 0 on menu-temple).
    scalars.disable_env_spec = contains_ci(mesh.material_name, "tmp-ruffle") ||
                               contains_ci(mesh.name, "temple-cloth-banner-single");
    for (const auto &param : mesh.material_parameters) {
        if (param.name == "g_fBlendSoftness_fBlendOffset" && param.values.size() >= 2) {
            if (std::isfinite(param.values[0])) scalars.blend_softness = param.values[0];
            if (std::isfinite(param.values[1])) scalars.blend_offset = param.values[1];
        } else if (param.name == "g_fBlendUvScale" && !param.values.empty()) {
            if (std::isfinite(param.values[0])) scalars.blend_uv_scale = param.values[0];
        } else if (param.name == "g_cDiffuse2" && param.values.size() >= 3) {
            if (std::isfinite(param.values[0]) && std::isfinite(param.values[1]) && std::isfinite(param.values[2]) &&
                param.values[0] >= 0.f && param.values[1] >= 0.f && param.values[2] >= 0.f) {
                scalars.diffuse2_tint = {param.values[0], param.values[1], param.values[2]};
            }
        } else if (param.name == "g_cBlendColor" && param.values.size() >= 3) {
            if (std::isfinite(param.values[0]) && std::isfinite(param.values[1]) && std::isfinite(param.values[2]) &&
                param.values[0] >= 0.f && param.values[1] >= 0.f && param.values[2] >= 0.f) {
                scalars.blend_color = {param.values[0], param.values[1], param.values[2]};
            }
        }
    }
    *out = scalars;
    return true;
}
