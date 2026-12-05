#pragma once
#include <cstddef>
#include <limits>
#include <memory>
#include <vulkan/vulkan.h>
#include "preview_depth.h"
#include "ndlib/io/package_manager.h"
#include "ndlib/render/ngen/geometry_preview.h"

namespace u2::standalone {
// Host-owned viewer inputs only. No guest pointers or executable mappings.
struct TempleVertex {
    std::array<float,3> position{},normal{};
    std::array<float,4> tangent{};
    std::array<float,2> uv{};
    // RGB holds SH. W holds blend (0), baked half4 (1..4), baked presence (5).
    std::array<std::array<float,4>,9> sh{};
};
static_assert(sizeof(TempleVertex)==192);
static_assert(offsetof(TempleVertex,sh)==48);
struct TempleGeometry {
    std::vector<TempleVertex> vertices;
    std::vector<uint32_t> indices;
};
// Column-major GLSL mat4. Y is flipped in the vertex shader for a positive
// Vulkan viewport; depth is already [0,w], just like preview_clip.h.
inline std::array<float,16> temple_view_projection(const std::array<float,16> &p,
    const std::array<std::array<float,3>,3> &basis,const std::array<float,3> &eye) {
    std::array<float,16> m{};
    for(size_t column=0;column<4;++column) {
        std::array<float,3> v{};
        for(size_t row=0;row<3;++row) {
            if(column<3) v[row]=basis[row][column];
            else for(size_t j=0;j<3;++j) v[row]-=basis[row][j]*eye[j];
        }
        m[column*4]=p[0]*v[0];m[column*4+1]=p[5]*v[1];
        m[column*4+2]=p[10]*v[2]+(column==3 ? p[14] : 0);
        m[column*4+3]=v[2];
    }
    return m;
}
// Expand corners deliberately: C4's UV-derived tangent is constant per
// triangle. Averaging across seams would change that established convention.
// Invalid input leaves the destination unchanged; empty geometry is rejected.
inline bool prepare_temple_geometry(const U2NativeMeshPreview &mesh,
    const U2NativeLightTable &lights,TempleGeometry *out,
    const PreviewDepthImage::Vec3 *uniform_sh_point=nullptr) {
    if(!out || mesh.positions.empty() || mesh.triangles.empty() ||
       mesh.normals.size()!=mesh.positions.size() ||
       (!mesh.texcoords.empty() && mesh.texcoords.size()!=mesh.positions.size()) ||
       (!mesh.vertex_colors.empty() && mesh.vertex_colors.size()!=mesh.positions.size()) ||
       (!mesh.baked_radiosity.empty() && mesh.baked_radiosity.size()!=mesh.positions.size()) ||
       mesh.triangles.size()>std::numeric_limits<uint32_t>::max()/3) return false;
    PreviewDepthImage::SH uniform_sh{};
    if(uniform_sh_point) {
        for(float x : *uniform_sh_point) if(!std::isfinite(x)) return false;
        uniform_sh=PreviewDepthImage::probe_coefficients(lights,*uniform_sh_point);
        for(float x : uniform_sh) if(!std::isfinite(x)) return false;
    }
    std::vector<PreviewDepthImage::SH> sh;
    sh.reserve(mesh.positions.size());
    for(size_t i=0;i<mesh.positions.size();++i) {
        for(float x : mesh.positions[i]) if(!std::isfinite(x)) return false;
        for(float x : mesh.normals[i]) if(!std::isfinite(x)) return false;
        if(!(std::hypot(mesh.normals[i][0],mesh.normals[i][1],mesh.normals[i][2])>1e-12f)) return false;
        if(!mesh.texcoords.empty()) for(float x : mesh.texcoords[i]) if(!std::isfinite(x)) return false;
        if(!mesh.vertex_colors.empty()) for(float x : mesh.vertex_colors[i]) if(!std::isfinite(x)) return false;
        if(!mesh.baked_radiosity.empty()) for(float x : mesh.baked_radiosity[i]) if(!std::isfinite(x)) return false;
        if(uniform_sh_point) {
            sh.push_back(uniform_sh);
        } else {
            auto coefficients=PreviewDepthImage::probe_coefficients(lights,mesh.positions[i]);
            for(float x : coefficients) if(!std::isfinite(x)) return false;
            sh.push_back(coefficients);
        }
    }
    TempleGeometry prepared;
    prepared.vertices.reserve(mesh.triangles.size()*3);prepared.indices.reserve(mesh.triangles.size()*3);
    for(const auto &triangle : mesh.triangles) {
        std::array<PreviewDepthImage::Vec3,3> positions{};
        std::array<std::array<float,2>,3> uv{};
        for(size_t c=0;c<3;++c) {
            const size_t i=triangle[c];
            if(i>=mesh.positions.size()) return false;
            positions[c]=mesh.positions[i];
            if(!mesh.texcoords.empty()) uv[c]=mesh.texcoords[i];
        }
        PreviewDepthImage::NormalLighting frame;
        const bool tangent_valid=PreviewDepthImage::tangent_frame(positions,uv,&frame);
        for(size_t c=0;c<3;++c) {
            const size_t i=triangle[c];
            TempleVertex v;v.position=positions[c];v.uv=uv[c];
            std::copy_n(mesh.normals[i].begin(),3,v.normal.begin());
            if(tangent_valid) {
                std::copy(frame.tangent.begin(),frame.tangent.end(),v.tangent.begin());
                const auto &n=v.normal;const auto &t=frame.tangent;const auto &b=frame.bitangent;
                const float sign=(n[1]*t[2]-n[2]*t[1])*b[0]+(n[2]*t[0]-n[0]*t[2])*b[1]+(n[0]*t[1]-n[1]*t[0])*b[2];
                v.tangent[3]=sign<0 ? -1.f : 1.f;
            }
            for(size_t j=0;j<9;++j) for(size_t channel=0;channel<3;++channel) v.sh[j][channel]=sh[i][j*3+channel];
            v.sh[0][3]=mesh.vertex_colors.empty() ? 0.f : (1.f+std::clamp(mesh.vertex_colors[i][0],0.f,1.f));
            if(!mesh.vertex_colors.empty()) {
                v.sh[6][3]=mesh.vertex_colors[i][0];
                v.sh[7][3]=mesh.vertex_colors[i][1];
                v.sh[8][3]=mesh.vertex_colors[i][2];
            }
            if(!mesh.baked_radiosity.empty()) {
                for(size_t j=0;j<4;++j) v.sh[1+j][3]=mesh.baked_radiosity[i][j];
                v.sh[5][3]=1.f;
            }
            prepared.indices.push_back(static_cast<uint32_t>(prepared.vertices.size()));
            prepared.vertices.push_back(v);
        }
    }
    *out=std::move(prepared);return true;
}
struct TempleMaterial {
    U2NativeTexturePixels color,normal,spec_mask;
    std::vector<U2NativeTexturePixels> color_mips,normal_mips,spec_mask_mips;
    U2NativeTexturePixels color2,spec_mask2,blend;
    std::vector<U2NativeTexturePixels> color2_mips,spec_mask2_mips,blend_mips;
    float blend_softness{0.25f},blend_offset{0.f},blend_uv_scale{1.f};
    std::array<float,3> diffuse2_tint{1.f,1.f,1.f},blend_color{1.f,1.f,1.f};
    std::array<float,4> tint{1,1,1,1};
    // Viewer convention for audited thin title actors, not recovered PS4 state.
    bool double_sided{false};
    bool disable_env_spec{false};
    float translucency{0.f};
    std::array<float, 3> translucency_rgb{0.f, 0.f, 0.f};
};
inline std::array<float,4> temple_material_flags(const TempleMaterial &material,
    const U2NativeLightTable &lights) {
    return {!material.normal_mips.empty() || preview_texture_valid(material.normal) ? 1.f : 0.f,
        lights.probes.empty() ? 0.f : 1.f,material.double_sided ? 1.f : 0.f,material.translucency};
}
// Borrowed SDL device; the caller keeps it alive until the session is destroyed.
struct VulkanExternalDevice {
    VkInstance instance{VK_NULL_HANDLE};
    VkPhysicalDevice physical_device{VK_NULL_HANDLE};
    VkDevice device{VK_NULL_HANDLE};
    uint32_t graphics_queue_family{0};
    bool fragment_shader_barycentric{};
};
// PS4 #40 04f81a8f parameters captured on menu-temple.
struct U2NativePs4ExposureParams {
    uint32_t flags{0x80000000u};
    float target_ev{0.0f};
    float adapt_rate{0.1f};
    float bias_ev{0.0f};
    float min_ev{-4.0f};
    float max_ev{4.0f};
    float manual_ev{0.0523400009f};
};

// io_ev holds the previous EV in mode 1 and receives the evaluated EV.
// Unsupported modes and a missing EV pointer return NaN.
inline float u2_native_EvaluatePs4Exposure(const U2NativePs4ExposureParams &params,
    float avg_linear_luma,float *io_ev) {
    if(!io_ev) return std::numeric_limits<float>::quiet_NaN();
    float ev=params.manual_ev;
    if((params.flags&0x80000000u)==0u) {
        if((params.flags&3u)!=1u) return std::numeric_limits<float>::quiet_NaN();
        const float ev_luma=6.0f+std::log2(std::max(avg_linear_luma,1e-5f));
        const float ev_target=params.target_ev-ev_luma;
        const float prev_ev=*io_ev;
        ev=std::clamp(prev_ev+params.adapt_rate*(ev_target-prev_ev),params.min_ev,params.max_ev);
    }
    *io_ev=ev;
    return std::exp2(params.bias_ev+ev);
}

// Computes log-average HDR luminance and smoothly adapts exposure toward a target key.
inline float temple_compute_adaptive_exposure(const float *hdr_rgba, size_t pixel_count,
    float prev_exposure, float dt, float *out_avg_luma = nullptr) {
    if(!hdr_rgba || pixel_count == 0) return prev_exposure;
    double log_sum = 0.0;
    size_t valid = 0;
    for(size_t i = 0; i < pixel_count; ++i) {
        const float r = hdr_rgba[i * 4 + 0];
        const float g = hdr_rgba[i * 4 + 1];
        const float b = hdr_rgba[i * 4 + 2];
        if(!std::isfinite(r) || !std::isfinite(g) || !std::isfinite(b)) continue;
        const float luma = std::max(1e-4f, 0.2126f * r + 0.7152f * g + 0.0722f * b);
        log_sum += std::log(double(luma));
        ++valid;
    }
    if(!valid) return prev_exposure;
    const float avg_luma = static_cast<float>(std::exp(log_sum / double(valid)));
    if(out_avg_luma) *out_avg_luma = avg_luma;
    // Key calibrated on actual menu-temple HDR log-avg luma (~0.187) to converge near C38 1.03694546.
    constexpr float kTargetKey = 0.194f;
    const float target = std::clamp(kTargetKey / std::max(avg_luma, 0.02f), 0.35f, 3.0f);
    if(!(dt > 0.f) || !std::isfinite(dt)) return target;
    const float alpha = 1.0f - std::exp(-std::clamp(dt, 0.001f, 0.25f) * 2.5f);
    return prev_exposure + (target - prev_exposure) * alpha;
}

class VulkanTempleSession {
public:
    VulkanTempleSession();
    ~VulkanTempleSession();
    VulkanTempleSession(const VulkanTempleSession &)=delete;
    VulkanTempleSession &operator=(const VulkanTempleSession &)=delete;
    bool create(const std::vector<U2NativeMeshPreview> &meshes,
        const std::vector<TempleMaterial> &materials,const U2NativeLightTable &lights,
        const VulkanExternalDevice *external_device=nullptr,
        const char *package_name="menu-temple",
        const std::vector<U2NativeAnimatedActorRig> *animated_rigs=nullptr);
    // Optional time: elapsed seconds from captured VS[36]; zero preserves reference.
    bool render(const std::array<float,16> &view_projection,
        const std::array<float,3> &toward_light,std::vector<uint32_t> &out_pixels,
        double *out_gpu_ms=nullptr,const std::array<float,3> &camera_position={},
        float sun_scale=0.f,float time=0.f);
    bool render_to_image(const std::array<float,16> &view_projection,
        const std::array<float,3> &toward_light,double *out_gpu_ms=nullptr,
        const std::array<float,3> &camera_position={},float sun_scale=0.f,float time=0.f);
    bool render_hdr(const std::array<float,16> &view_projection,
        const std::array<float,3> &toward_light,std::vector<float> &out_hdr_rgba,
        const std::array<float,3> &camera_position={},float sun_scale=1.f,float time=0.f);
    uint64_t color_image_handle() const;
    float current_exposure() const;
    // ADR-007 / C116h: compile, bind, draw and read back a 4x4 synthetic test of recompiled PS4 #48 (0x3371ae8d).
    bool probe_ps4_tonemap_3371ae8d(const std::vector<uint32_t> &spirv,
        std::array<float,4> hdr_rgba,float exposure,std::array<uint8_t,4> *out_rgba) const;
    void destroy();
private:
    bool render_frame(const std::array<float,16> &view_projection,
        const std::array<float,3> &toward_light,std::vector<uint32_t> *out_pixels,double *out_gpu_ms,
        const std::array<float,3> &camera_position,float sun_scale,float time,
        std::vector<float> *out_hdr_rgba=nullptr);
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
bool render_vulkan_temple(const std::vector<U2NativeMeshPreview> &meshes,
    const std::vector<TempleMaterial> &materials,const U2NativeLightTable &lights,
    const std::array<float,16> &view_projection,const std::array<float,3> &toward_light,
    std::vector<uint32_t> &out_pixels,const std::array<float,3> &camera_position={},
    float sun_scale=0.f);
} // namespace u2::standalone
