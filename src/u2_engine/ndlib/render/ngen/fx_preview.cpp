#include "fx_preview.h"

#include "runtime.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <numeric>
#include <string_view>

namespace {

std::array<float, 4> normalize_quat(const std::array<float, 4> &q) {
    const float len2 = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];
    if (!std::isfinite(len2) || len2 <= 1e-12f) {
        return {0.f, 0.f, 0.f, 1.f};
    }
    const float inv = 1.f / std::sqrt(len2);
    return {q[0] * inv, q[1] * inv, q[2] * inv, q[3] * inv};
}

std::array<float, 3> quat_rotate(const std::array<float, 4> &q, const std::array<float, 3> &v) {
    const std::array<float, 3> t{
        2.f * (q[1] * v[2] - q[2] * v[1]),
        2.f * (q[2] * v[0] - q[0] * v[2]),
        2.f * (q[0] * v[1] - q[1] * v[0])};
    return {
        v[0] + q[3] * t[0] + q[1] * t[2] - q[2] * t[1],
        v[1] + q[3] * t[1] + q[2] * t[0] - q[0] * t[2],
        v[2] + q[3] * t[2] + q[0] * t[1] - q[1] * t[0]};
}

bool finite_vec3(const std::array<float, 3> &v) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}

bool finite_vec4(const std::array<float, 4> &v) {
    return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]) && std::isfinite(v[3]);
}

uint32_t read_u32(const uint8_t *p) {
    uint32_t v = 0;
    std::memcpy(&v, p, 4);
    return v;
}

uint64_t read_u64(const uint8_t *p) {
    uint64_t v = 0;
    std::memcpy(&v, p, 8);
    return v;
}

float read_f32(const uint8_t *p) {
    float v = 0.f;
    std::memcpy(&v, p, 4);
    return v;
}

bool read_cstr(const uint8_t *bytes, size_t size, uint64_t off, std::string_view &out) {
    if (off < 0x20 || off >= size) return false;
    const void *zero = std::memchr(bytes + off, 0, std::min<size_t>(256, size - size_t(off)));
    if (!zero) return false;
    out = std::string_view(reinterpret_cast<const char *>(bytes + off),
                           static_cast<const uint8_t *>(zero) - (bytes + off));
    return true;
}

} // namespace

bool u2_native_ParseMenuFxParamsFromPartModule(const uint8_t *bytes,
                                               size_t size,
                                               U2NativeGodrayPartParams *out) {
    if (!bytes || size < 0x30 || !out) return false;
    if (read_u32(bytes) != 0x44433030u) return false;
    const uint64_t fixup_off = read_u64(bytes + 0x08);
    const uint32_t count = read_u32(bytes + 0x14);
    const uint64_t table_off = read_u64(bytes + 0x18);
    if (fixup_off > size || table_off < 0x20 || table_off > size || count == 0 ||
        count > (size - table_off) / 16) {
        return false;
    }

    U2NativeGodrayPartParams parsed{};
    uint32_t barndoor_count = 0;
    float barndoor_depth = 0.f;
    bool found_skinny = false;
    const auto has_block = [size](uint64_t offset, size_t length) {
        return offset >= 0x20 && offset <= size && length <= size - offset;
    };

    for (uint32_t i = 0; i < count; ++i) {
        const uint64_t row = table_off + uint64_t(i) * 16;
        const uint32_t type_hash = read_u32(bytes + row + 4);
        const uint64_t em_off = read_u64(bytes + row + 8);
        if (type_hash != 0x4FEC6221u) continue;
        if (!has_block(em_off, 0xF8)) return false;

        const uint64_t name_off = read_u64(bytes + em_off + 0x18);
        std::string_view em_name;
        if (!read_cstr(bytes, size, name_off, em_name)) return false;

        const bool is_barndoor = em_name.starts_with("menu-godray-barndoor/");
        const bool is_skinny = em_name.starts_with("menu-godray-skinny-hres/");
        if (!is_barndoor && !is_skinny) continue;

        const uint64_t c0_off = read_u64(bytes + em_off + 0xC0);
        const uint64_t d0_off = read_u64(bytes + em_off + 0xD0);
        const size_t color_offset = is_barndoor ? 0 : 0x30;
        const size_t length_offset = is_barndoor ? 4 : 0x10;
        if (!has_block(c0_off, color_offset + 0x24) || !has_block(d0_off, length_offset + 8)) {
            return false;
        }
        const std::array<float, 3> tint{
            read_f32(bytes + c0_off + color_offset),
            read_f32(bytes + c0_off + color_offset + 0x10),
            read_f32(bytes + c0_off + color_offset + 0x20)};
        const float lmin = read_f32(bytes + d0_off + length_offset);
        const float lmax = read_f32(bytes + d0_off + length_offset + 4);
        if (!finite_vec3(tint) || !std::isfinite(lmin) || !std::isfinite(lmax) ||
            lmin <= 0.f || lmax < lmin) {
            return false;
        }

        const uint32_t emitter_flags = read_u32(bytes + em_off + 0x40);
        const bool has_angular_fade = (emitter_flags & 0x40000u) != 0u;
        float fade_hi = 0.22495216f;
        float fade_lo = 0.06975774f;
        if (has_angular_fade) {
            if (!has_block(em_off, 0x16C)) return false;
            fade_hi = read_f32(bytes + em_off + 0x164);
            fade_lo = read_f32(bytes + em_off + 0x168);
            if (!std::isfinite(fade_hi) || !std::isfinite(fade_lo)) return false;
        }

        if (is_barndoor) {
            const uint64_t e8_off = read_u64(bytes + em_off + 0xE8);
            if (!has_block(e8_off, 0x28)) return false;
            const float width = read_f32(bytes + d0_off);
            const float dx = read_f32(bytes + e8_off + 0x20);
            const float dy = read_f32(bytes + e8_off + 0x24);
            if (!std::isfinite(width) || width <= 0.f || !std::isfinite(dx) || !std::isfinite(dy)) {
                return false;
            }
            if (barndoor_count == parsed.barndoor_offsets.size()) continue;
            barndoor_depth = std::max({barndoor_depth, std::fabs(dx), std::fabs(dy)});
            parsed.barndoor_angular_fade[barndoor_count] = has_angular_fade;
            parsed.barndoor_fade_hi[barndoor_count] = fade_hi;
            parsed.barndoor_fade_lo[barndoor_count] = fade_lo;
            parsed.barndoor_offsets[barndoor_count++] = {dx, dy};
            parsed.barndoor_half_width = 0.5f * width;
            parsed.barndoor_length_min = lmin;
            parsed.barndoor_length_max = lmax;
            parsed.barndoor_length = std::midpoint(lmin, lmax);
            parsed.barndoor_color_tint = tint;
        } else {
            parsed.skinny_length_min = lmin;
            parsed.skinny_length_max = lmax;
            parsed.skinny_top = 0.0f;
            parsed.skinny_bottom = std::midpoint(lmin, lmax);
            // The viewer uses one tint for both planes, sourced from the first emitter.
            if (!found_skinny) {
                parsed.skinny_color_tint = tint;
                parsed.skinny_angular_fade = has_angular_fade;
                parsed.skinny_fade_hi = fade_hi;
                parsed.skinny_fade_lo = fade_lo;
                found_skinny = true;
            }
        }
    }

    if (barndoor_count == 0 && !found_skinny) return false;
    if (barndoor_count > 0) parsed.barndoor_offset_count = barndoor_count;
    if (barndoor_depth > 0.f) parsed.barndoor_half_depth = barndoor_depth;
    *out = parsed;
    return true;
}

bool u2_native_LoadMenuFxParamsFromPartModule(const char *virtual_path,
                                              U2NativeGodrayPartParams *out) {
    if (!virtual_path || !*virtual_path || !out) return false;
    const int fd = runtime_file_open(virtual_path, 0, 0);
    if (fd < 0) return false;
    struct Close {
        int fd;
        ~Close() { runtime_file_close(fd); }
    } closer{fd};
    const int64_t file_size = runtime_file_lseek(fd, 0, 2);
    if (file_size < 0x30 || file_size > 4 * 1024 * 1024) return false;
    std::vector<uint8_t> buf(static_cast<size_t>(file_size));
    if (runtime_file_pread(fd, buf.data(), static_cast<size_t>(file_size), 0) != file_size) return false;
    return u2_native_ParseMenuFxParamsFromPartModule(buf.data(), buf.size(), out);
}

float u2_native_EvalGodrayAngularFade(const std::array<float, 3> &top_center,
                                      const std::array<float, 3> &normal,
                                      const std::array<float, 3> &eye,
                                      float fade_lo,
                                      float fade_hi) {
    if (!finite_vec3(top_center) || !finite_vec3(normal) || !finite_vec3(eye) ||
        !std::isfinite(fade_lo) || !std::isfinite(fade_hi)) {
        return 1.f;
    }
    const float n2 = normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2];
    if (!std::isfinite(n2) || n2 <= 1e-30f) return 1.f;
    const float inv_n = 1.f / std::sqrt(n2);
    const float nx = normal[0] * inv_n, ny = normal[1] * inv_n, nz = normal[2] * inv_n;

    float vx = eye[0] - top_center[0];
    float vy = eye[1] - top_center[1];
    float vz = eye[2] - top_center[2];
    const float v2 = vx * vx + vy * vy + vz * vz;
    if (!std::isfinite(v2) || v2 <= 1e-30f) {
        // ELF 0xD27F6F degenerate view fallback: +Z
        vx = 0.f; vy = 0.f; vz = 1.f;
    } else {
        const float inv_v = 1.f / std::sqrt(v2);
        vx *= inv_v; vy *= inv_v; vz *= inv_v;
    }
    const float d = std::fabs(nx * vx + ny * vy + nz * vz);
    const float denom = (fade_hi > fade_lo) ? (fade_hi - fade_lo) : 1.f;
    const float t = std::clamp((d - fade_lo) / denom, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

bool u2_native_BuildGodrayQuads(const std::vector<U2NativeFxSpawnerPreview> &spawners,
                                std::vector<U2NativeGodrayVertex> *out_vertices,
                                std::vector<uint16_t> *out_indices,
                                const U2NativeGodrayPartParams *params,
                                const std::array<float, 3> *camera_eye) {
    if (!out_vertices || !out_indices) return false;
    out_vertices->clear();
    out_indices->clear();

    auto push_quad = [&](const std::array<float, 3> &tl, const std::array<float, 3> &bl,
                         const std::array<float, 3> &br, const std::array<float, 3> &tr,
                         const std::array<float, 4> &a1) {
        if (out_vertices->size() + 4 > std::numeric_limits<uint16_t>::max()) return;
        const uint16_t base = static_cast<uint16_t>(out_vertices->size());
        out_vertices->push_back({tl, {0.f, 1.f}, a1});
        out_vertices->push_back({bl, {0.f, 0.f}, a1});
        out_vertices->push_back({br, {1.f, 0.f}, a1});
        out_vertices->push_back({tr, {1.f, 1.f}, a1});
        out_indices->insert(out_indices->end(),
                            {base, uint16_t(base + 1), uint16_t(base + 2),
                             base, uint16_t(base + 2), uint16_t(base + 3)});
    };

    for (const auto &sp : spawners) {
        const bool is_barn = (sp.fx_name == "menu-godray-barndoor");
        const bool is_skinny = (sp.fx_name == "menu-godray-skinny-hres");
        if (!is_barn && !is_skinny) continue;
        if (!finite_vec3(sp.position) || !finite_vec4(sp.orientation) ||
            !finite_vec3(sp.color) || !std::isfinite(sp.scale) || !std::isfinite(sp.alpha) ||
            sp.scale <= 0.f) {
            continue;
        }

        const U2NativeGodrayPartParams default_params{};
        const U2NativeGodrayPartParams &p = params ? *params : default_params;
        const auto q = normalize_quat(sp.orientation);
        const auto ax = quat_rotate(q, {1.f, 0.f, 0.f});
        // C115: PS4 menu-temple godray spawners orient +Z along the downward light shaft (+0.087, -0.962, -0.258).
        const auto ray_dir = quat_rotate(q, {0.f, 0.f, 1.f});
        const auto ay = quat_rotate(q, {0.f, 1.f, 0.f});
        const auto &tint = is_barn ? p.barndoor_color_tint : p.skinny_color_tint;
        const std::array<float, 4> a1{sp.color[0] * tint[0], sp.color[1] * tint[1], sp.color[2] * tint[2], sp.alpha};

        auto add_p = [&](const std::array<float, 3> &o, float sx, float sy, float sz) {
            return std::array<float, 3>{
                o[0] + ax[0] * sx + ay[0] * sy + ray_dir[0] * sz,
                o[1] + ax[1] * sx + ay[1] * sy + ray_dir[1] * sz,
                o[2] + ax[2] * sx + ay[2] * sy + ray_dir[2] * sz};
        };

        if (is_barn) {
            const float hw = p.barndoor_half_width * sp.scale;
            const float len = p.barndoor_length * sp.scale;
            const uint32_t count = std::clamp(p.barndoor_offset_count, uint32_t{1},
                                              static_cast<uint32_t>(p.barndoor_offsets.size()));
            for (uint32_t i = 0; i < count; ++i) {
                const auto [dx, dy] = p.barndoor_offsets[i];
                const auto top_center = add_p(sp.position, dx * sp.scale, dy * sp.scale, 0.f);
                const bool across_x = std::fabs(dy) >= std::fabs(dx);
                const auto t0 = add_p(top_center, across_x ? -hw : 0.f, across_x ? 0.f : -hw, 0.f);
                const auto t1 = add_p(top_center, across_x ? hw : 0.f, across_x ? 0.f : hw, 0.f);
                const auto b0 = add_p(t0, 0.f, 0.f, len);
                const auto b1 = add_p(t1, 0.f, 0.f, len);
                auto a1_plane = a1;
                if (camera_eye && p.barndoor_angular_fade[i]) {
                    const auto &plane_normal = across_x ? ay : ax;
                    a1_plane[3] *= u2_native_EvalGodrayAngularFade(
                        top_center, plane_normal, *camera_eye, p.barndoor_fade_lo[i], p.barndoor_fade_hi[i]);
                }
                push_quad(t0, b0, b1, t1, a1_plane);
            }
        } else {
            const float hw = p.skinny_half_width * sp.scale;
            const float top = p.skinny_top * sp.scale;
            const float bot = p.skinny_bottom * sp.scale;
            const auto top_center = add_p(sp.position, 0.f, 0.f, top);
            auto a1_x = a1;
            auto a1_y = a1;
            if (camera_eye && p.skinny_angular_fade) {
                a1_x[3] *= u2_native_EvalGodrayAngularFade(
                    top_center, ay, *camera_eye, p.skinny_fade_lo, p.skinny_fade_hi);
                a1_y[3] *= u2_native_EvalGodrayAngularFade(
                    top_center, ax, *camera_eye, p.skinny_fade_lo, p.skinny_fade_hi);
            }
            push_quad(add_p(sp.position, -hw, 0.f, top), add_p(sp.position, -hw, 0.f, bot),
                      add_p(sp.position, +hw, 0.f, bot), add_p(sp.position, +hw, 0.f, top), a1_x);
            push_quad(add_p(sp.position, 0.f, -hw, top), add_p(sp.position, 0.f, -hw, bot),
                      add_p(sp.position, 0.f, +hw, bot), add_p(sp.position, 0.f, +hw, top), a1_y);
        }
    }
    return true;
}

bool u2_native_BuildDustParticleQuads(const std::vector<U2NativeFxSpawnerPreview> &spawners,
                                      std::vector<U2NativeParticleVertex> *out_vertices,
                                      std::vector<uint16_t> *out_indices) {
    if (!out_vertices || !out_indices) return false;
    out_vertices->clear();
    out_indices->clear();

    uint32_t dust_idx = 0;
    for (const auto &sp : spawners) {
        if (sp.fx_name != "menu-light-dust") continue;
        if (!finite_vec3(sp.position) || !finite_vec3(sp.color) ||
            !std::isfinite(sp.scale) || !std::isfinite(sp.alpha) || sp.scale <= 0.f) {
            continue;
        }
        for (int k = 0; k < 2; ++k) {
            if (out_vertices->size() + 4 > std::numeric_limits<uint16_t>::max()) return true;
            const float a = float(dust_idx * 7u + uint32_t(k) * 3u);
            const float r = 0.8f * sp.scale;
            const std::array<float, 3> c{
                sp.position[0] + r * std::sin(a * 1.31f),
                sp.position[1] + r * 0.6f * std::cos(a * 0.97f),
                sp.position[2] + r * std::sin(a * 1.73f + 1.0f)};
            const float hs = 0.009f * (0.8f + 0.4f * sp.scale);
            const uint32_t cell = (dust_idx + uint32_t(k) * 3u + 4u) % 8u;
            const float u0 = float(cell) * 0.125f;
            const float u1 = u0 + 0.125f;
            const std::array<float, 4> col{
                sp.color[0] * 12.0f, sp.color[1] * 12.0f, sp.color[2] * 12.0f,
                std::max(0.002f, sp.alpha * 0.01f)};
            const uint16_t base = static_cast<uint16_t>(out_vertices->size());
            out_vertices->push_back({{c[0] - hs, c[1] + hs, c[2]}, col, {u0, 1.0f}});
            out_vertices->push_back({{c[0] - hs, c[1] - hs, c[2]}, col, {u0, 0.0f}});
            out_vertices->push_back({{c[0] + hs, c[1] - hs, c[2]}, col, {u1, 0.0f}});
            out_vertices->push_back({{c[0] + hs, c[1] + hs, c[2]}, col, {u1, 1.0f}});
            out_indices->insert(out_indices->end(),
                                {base, uint16_t(base + 1), uint16_t(base + 2),
                                 base, uint16_t(base + 2), uint16_t(base + 3)});
        }
        ++dust_idx;
    }
    return true;
}
