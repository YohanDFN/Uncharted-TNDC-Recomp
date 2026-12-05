#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <vector>
#include "preview_clip.h"
#include "preview_depth.h"
#include "preview_lighting.h"
#include "vulkan_temple_renderer.h"
#include "vulkan_sdl_presenter.h"
#include "ndlib/io/package_manager.h"
#include "ndlib/render/ngen/material_preview.h"
#include "game/rendercamera.h"

namespace u2::standalone {

// C112/C112b: menu-temple stays locked to its active static camera by default
// (menu-camera-1 spawner in menu-temple-ingame10.pak matching bb-probe RenderCamera,
// with CAMERA_TABLE_1 |_cam_start_1 fallback). Set BB_NATIVE_STATIC_CAMERA=0
// to explicitly opt into the legacy synthetic viewer breathing.
inline bool temple_resolve_static_camera(const char *env_value) {
    return !(env_value && std::strcmp(env_value, "0") == 0);
}

// Pure viewer convention: local yaw and bounded breathing around the asset camera.
// The caller samples BB_NATIVE_STATIC_CAMERA; no environment or clock reads here.
inline std::array<float,16> temple_animated_camera_view_projection(
    const std::array<float,16> &projection,
    const std::array<std::array<float,3>,3> &base_basis,
    const std::array<float,3> &base_eye,double seconds,bool static_camera=false,
    std::array<float,3> *out_eye=nullptr) {
    if(static_camera || !(seconds>0) || !std::isfinite(seconds)) {
        if(out_eye) *out_eye=base_eye;
        return temple_view_projection(projection,base_basis,base_eye);
    }
    const float phase=static_cast<float>(std::sin(seconds*0.7));
    const float yaw=0.015f*phase,c=std::cos(yaw),s=std::sin(yaw);
    auto basis=base_basis;
    auto eye=base_eye;
    for(size_t i=0;i<3;++i) {
        // Rotation of an orthonormal reference frame preserves orthonormality.
        basis[0][i]=c*base_basis[0][i]-s*base_basis[2][i];
        basis[2][i]=s*base_basis[0][i]+c*base_basis[2][i];
        eye[i]+=0.25f*phase*base_basis[0][i]+
            0.15f*static_cast<float>(std::sin(seconds*0.9))*base_basis[1][i];
    }
    if(out_eye) *out_eye=eye;
    return temple_view_projection(projection,basis,eye);
}

// Asset-geometry viewer, not the Level/instance/render pipeline. The captured
// reference lens is scoped to this preview, never used as an engine setting.
class TemplePreview {
    enum class Mode { Solid, Wireframe, Points };
    struct WireBatch { std::vector<SDL_Vertex> vertices;std::vector<int> indices; };
    static constexpr SDL_Color palette[]={{224,188,120,255},{120,189,235,255},{173,204,164,255},
        {236,154,121,255},{175,160,226,255},{117,209,196,255},{222,209,163,255}};
public:
    TemplePreview()=default;
    TemplePreview(const TemplePreview &)=delete;
    TemplePreview &operator=(const TemplePreview &)=delete;
    ~TemplePreview() { release_texture(); }

    void release_texture() {
        if(m_solid_texture) SDL_DestroyTexture(m_solid_texture);
        m_solid_texture=nullptr;
        m_vulkan_session.reset();
        m_zero_readback=false;
    }
    struct PreparedLevel {
        Uint64 started{0};
        std::string package_name;
        bool is_menu_temple{false};
        bool spawned_player{false};
        bool spawned_flynn{false};
        bool have_probes{false};
        size_t textured_meshes{0};
        std::vector<U2NativeMeshPreview> meshes;
        std::array<float,3> scene_center{};
        float scene_radius{10.0f};
        U2NativeCameraDefinition camera{};
        bool have_start_cam{false};
        std::array<std::array<float,3>,3> basis{};
        U2NativeLightTable lights;
        std::array<float,16> projection{};
        std::array<float,3> toward_light{};
        float sun_scale{0.0f};
        std::vector<bool> material_cutout;
        std::vector<TempleMaterial> materials;
        std::vector<U2NativeAnimatedActorRig> animated_rigs;
    };

    static bool prepare_level(const char *package_name, PreparedLevel *out) {
        if(!out) return false;
        PreparedLevel prep;
        prep.started=SDL_GetTicks();
        if(!package_name || !*package_name) package_name="menu-temple";
        prep.package_name=package_name;
        const bool is_menu_temple=std::strcmp(package_name,"menu-temple")==0;
        prep.is_menu_temple=is_menu_temple;
        if(!is_menu_temple) u2_cpp_PackageMgr_RequestPackage(nullptr,package_name);
        std::vector<U2NativeMeshPreview> meshes;
        if(!u2_cpp_PackageMgr_GetNativeGeometryPreview(package_name,&meshes) || meshes.empty()) return false;
        if(!is_menu_temple) {
            U2NativeJointHierarchyPreview jh;
            U2NativeAnimClipPreview clip;
            const char *anim_pkg = package_name;
            if(!u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(anim_pkg,&jh)) {
                u2_cpp_PackageMgr_RequestPackage(nullptr,"proto");
                anim_pkg="proto";
            }
            const char *req_anim=std::getenv("BB_NATIVE_ANIM");
            const char *anim_name=(req_anim && req_anim[0]) ? req_anim : "idle";
            const char *blend_env=std::getenv("BB_NATIVE_ANIM_BLEND");
            std::vector<std::array<float,16>> pose_world,skin_mats;
            if(u2_cpp_PackageMgr_GetNativeJointHierarchyPreview(anim_pkg,&jh) &&
               (u2_cpp_PackageMgr_GetNativeAnimPreview(anim_pkg,anim_name,&clip) ||
                u2_cpp_PackageMgr_GetFirstNativeAnimPreview(anim_pkg,&clip))) {
                bool pose_ok=false;
                if(blend_env && blend_env[0]) {
                    U2NativeAnimClipPreview bind_clip;
                    bind_clip.name="bind";
                    bind_clip.hierarchy_hash=jh.hierarchy_hash;
                    const float alpha=std::strtof(blend_env,nullptr);
                    pose_ok=u2_native_EvaluateAnimPoseBlended(jh,bind_clip,clip,alpha,&pose_world);
                } else {
                    pose_ok=u2_native_EvaluateAnimPoseWorld(jh,clip,&pose_world);
                }
                if(pose_ok && u2_native_ComputeSkinMatrices(jh,pose_world,&skin_mats)) {
                if(std::strcmp(anim_pkg,"proto")==0 && skin_mats.size()>201) {
                    for(size_t j=201;j<skin_mats.size();++j) {
                        skin_mats[j]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
                    }
                }
                while(skin_mats.size()<jh.joints.size()) {
                    skin_mats.push_back({1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1});
                }
                size_t skinned=0;
                for(auto &mesh : meshes) {
                    std::vector<std::array<float,3>> posed;
                    std::vector<std::array<float,4>> posed_n;
                    if(u2_native_SkinMeshLBS(mesh,skin_mats,&posed,mesh.normals.empty() ? nullptr : &posed_n)) {
                        mesh.positions=std::move(posed);
                        if(!posed_n.empty()) mesh.normals=std::move(posed_n);
                        ++skinned;
                    }
                }
                if(skinned) {
                    std::printf("[U2 Native Preview] skinned %zu/%zu meshes in %s with ANIM '%s' (from %s)\n",
                        skinned,meshes.size(),package_name,clip.name.c_str(),anim_pkg);
                }
                }
            }
        }
        std::array<float,3> smin{1e30f,1e30f,1e30f},smax{-1e30f,-1e30f,-1e30f};
        for(const auto &mesh : meshes) for(const auto &p : mesh.positions) for(size_t c=0;c<3;++c) {
            smin[c]=std::min(smin[c],p[c]);smax[c]=std::max(smax[c],p[c]);
        }
        const std::array<float,3> scene_center{0.5f*(smin[0]+smax[0]),0.5f*(smin[1]+smax[1]),0.5f*(smin[2]+smax[2])};
        const float raw_radius=0.5f*std::hypot(smax[0]-smin[0],std::hypot(smax[1]-smin[1],smax[2]-smin[2]));
        const float scene_radius=std::max(10.0f,raw_radius);
        const float cam_radius=std::max(1.5f,raw_radius*1.25f);
        U2NativeCameraDefinition camera{};
        U2NativeLevelOffset offset{};
        if (!u2_cpp_PackageMgr_GetNativeLevelOffset(package_name,&offset)) {
            offset.translation={};
        }
        U2NativeSpawnerCameraPreview spawner_cam{};
        const bool have_spawner_cam=is_menu_temple &&
                                    u2_native_LoadLevelSpawnerCamera(package_name,&spawner_cam);
        bool have_start_cam=false;
        if(have_spawner_cam) {
            camera.name=spawner_cam.name;
            camera.is_start=true;
            camera.position=spawner_cam.position;
            camera.translated_position=spawner_cam.position;
            camera.position_translated=true;
            camera.orientation_xyzw=spawner_cam.orientation_xyzw;
            camera.orientation_calculated=true;
            have_start_cam=true;
        } else {
            have_start_cam=u2_cpp_PackageMgr_GetNativeCamera(package_name,0,&camera) &&
                           camera.is_start && camera.orientation_calculated;
        }
        std::array<std::array<float,3>,3> basis{};
        if(have_start_cam) {
            if (!camera.position_translated) camera.translated_position=camera.position;
            const auto &q=camera.orientation_xyzw;
            const float x=q[0],y=q[1],z=q[2],w=q[3];
            basis={{{1-2*(y*y+z*z),2*(x*y+z*w),2*(x*z-y*w)},
                    {2*(x*y-z*w),1-2*(x*x+z*z),2*(y*z+x*w)},
                    {2*(x*z+y*w),2*(y*z-x*w),1-2*(x*x+y*y)}}};
        } else {
            camera.translated_position={
                scene_center[0]+cam_radius*0.85f,
                scene_center[1]+cam_radius*0.35f,
                scene_center[2]+cam_radius*1.05f};
            camera.name="fallback-scene-center";
            basis=aim_basis_toward(camera.translated_position,scene_center);
            std::printf("[U2 Native Preview] no start camera in %s; using fallback at (%.1f, %.1f, %.1f) -> scene_center (%.1f, %.1f, %.1f)\n",
                package_name,camera.translated_position[0],camera.translated_position[1],camera.translated_position[2],
                scene_center[0],scene_center[1],scene_center[2]);
        }
        U2NativeTitleActorsPreview actors;
        const size_t background_meshes=meshes.size();
        // C118b: load all SPAWNER_GROUP SimpleActors (including skinned pigeon-fma instances in menu-temple).
        const bool actors_ok=u2_native_LoadLevelActorsPreview(package_name,&actors);
        if(!actors_ok) {
            std::printf("[U2 Native Preview] actor resources unavailable for %s\n",package_name);
        }
        prep.spawned_player=false;
        prep.spawned_flynn=false;
        if(!is_menu_temple) {
            U2NativeTitleActorsPreview start_chars;
            if(u2_native_LoadLevelStartCharacters(package_name,&start_chars)) {
                const int32_t tex_base=int32_t(actors.textures.size());
                for(const auto &p : start_chars.placements) {
                    if(p.asset=="costume-hero-heist") prep.spawned_player=true;
                    if(p.asset=="costume-hero-flynn-heist") prep.spawned_flynn=true;
                }
                for(auto &m : start_chars.meshes) {
                    for(auto &ref : m.material_textures) {
                        if(ref.image_index>=0) ref.image_index+=tex_base;
                    }
                    actors.meshes.push_back(std::move(m));
                }
                for(auto &t : start_chars.textures) actors.textures.push_back(std::move(t));
            }
        }
        for(auto &rig:actors.animated_rigs) {
            rig.mesh_index+=background_meshes;
            prep.animated_rigs.push_back(std::move(rig));
        }
        for(auto &mesh:actors.meshes) meshes.push_back(std::move(mesh));
        for(auto &mesh:meshes) {
            for(auto &n:mesh.normals) {
                if(std::isfinite(n[0]) && std::isfinite(n[1]) && std::isfinite(n[2]) &&
                   !(std::hypot(n[0],n[1],n[2])>1e-12f)) {
                    n={0.f,1.f,0.f};
                }
            }
        }
        U2NativeLightTable lights;
        const bool have_probes=u2_cpp_PackageMgr_GetLightTable(package_name,&lights) && !lights.probes.empty();
        std::array<float,16> projection;
        if (have_spawner_cam && spawner_cam.has_fov) {
            const float fov_rad=spawner_cam.fov_deg*(3.14159265358979323846f/180.0f);
            if (!u2_native_PerspectiveFromHorizontalFov(fov_rad,1080.0f/1920.0f,0.24f,5000.0f,&projection)) return false;
        } else {
            if (!u2_native_BuildCenteredPerspective({1080.0f/1920.0f,1.3032253980636597f,0.24f,5000},&projection)) return false;
        }
        // Light toward the camera, offset upward and left in its reference view.
        // This is a viewer preset, not a recovered light from the original game.
        std::array<float,3> toward_light{};
        if(have_probes && lights.has_sun_direction) {
            for(size_t i=0;i<3;++i) toward_light[i]=-lights.sun_direction[i];
        } else {
            for(size_t i=0;i<3;++i) toward_light[i]=-0.35f*basis[0][i]+0.6f*basis[1][i]-basis[2][i];
        }
        const float sun_scale=(have_probes && lights.has_sun_direction) ? 1.f : 0.f;
        std::vector<bool> material_cutout;
        std::vector<TempleMaterial> materials;
        materials.reserve(meshes.size());
        size_t textured_meshes=0;
        for (size_t mesh_index=0;mesh_index<meshes.size();++mesh_index) {
            const auto &mesh=meshes[mesh_index];
            const auto material_image=[&](size_t reference,U2NativeTexturePreview *out) {
                if(mesh_index<background_meshes)
                    return u2_cpp_PackageMgr_GetNativeMaterialTexturePreview(package_name,mesh_index,reference,out);
                if(!out || reference>=mesh.material_textures.size()) return false;
                const auto index=mesh.material_textures[reference].image_index;
                if(index<0 || size_t(index)>=actors.textures.size()) return false;
                *out=actors.textures[size_t(index)];return true;
            };
            U2NativeTexturePreview base_image,normal_image,spec_image;
            const U2NativeTexturePixels *normal_map=nullptr;
            const U2NativeTexturePixels *color_map=nullptr;
            const U2NativeTexturePixels *spec_map=nullptr;
            bool has_alpha_cutout=false;
            auto try_upgrade=[](U2NativeTexturePreview &img) -> bool {
                if(img.cooked_name.empty()) return false;
                U2NativeTexturePreview detailed;
                bool found_dict=false;
                for(const char *dict : {"chunk-21-tstrm","chunk-22-tstrm","chunk-23-tstrm","common-tstrm"}) {
                    if(u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview(dict,img.cooked_name.c_str(),&detailed)) {
                        found_dict=true;break;
                    }
                }
                if(!found_dict ||
                   detailed.uid!=img.uid || detailed.format!=img.format ||
                   detailed.width<img.width || detailed.height<img.height ||
                   !preview_texture_valid(detailed.pixels)) return false;
                const bool bgra8=(img.format==87 || img.format==91);
                auto mip_bytes=[bgra8,bc5=img.format==83](uint32_t mw,uint32_t mh) -> size_t {
                    if(bgra8) return size_t((mw+7)&~7u)*((mh+7)&~7u)*4;
                    return size_t(((mw+3)/4+7)&~7u)*(((mh+3)/4+7)&~7u)*(bc5 ? 16 : 8);
                };
                size_t offset=0;uint32_t w=detailed.width,h=detailed.height;
                while(w>img.width || h>img.height) {
                    offset+=mip_bytes(w,h);
                    w=std::max(1u,w/2);h=std::max(1u,h/2);
                }
                const size_t bytes=mip_bytes(w,h);
                if(w==img.width && h==img.height && offset<=detailed.resident_blocks.size() &&
                   bytes<=detailed.resident_blocks.size()-offset && bytes<=img.resident_blocks.size() &&
                   std::equal(img.resident_blocks.begin(),img.resident_blocks.begin()+bytes,detailed.resident_blocks.begin()+offset)) {
                    img=std::move(detailed);
                    return true;
                }
                return false;
            };
            if(mesh.texcoords.size()==mesh.positions.size()) {
                size_t reference=mesh.material_textures.size();
                size_t trans_ref=mesh.material_textures.size();
                for(size_t r=0;r<mesh.material_textures.size();++r) {
                    if(mesh.material_textures[r].parameter_name=="g_tColorMap") {
                        reference=r;
                        break;
                    }
                    if(reference==mesh.material_textures.size() &&
                       (mesh.material_textures[r].parameter_name=="g_tNdFetchFurColorMap" ||
                        mesh.material_textures[r].parameter_name=="g_tColorMap0"))
                        reference=r;
                }
                for(size_t r=0;r<mesh.material_textures.size();++r) {
                    if(trans_ref==mesh.material_textures.size() &&
                       (mesh.material_textures[r].source_path.find("-trans.")!=std::string::npos ||
                        mesh.material_textures[r].parameter_name.find("Trans")!=std::string::npos ||
                        mesh.material_textures[r].parameter_name.find("Alpha")!=std::string::npos))
                        trans_ref=r;
                }
                if(reference<mesh.material_textures.size() &&
                   material_image(reference,&base_image) &&
                   u2_native_TextureImageMatchesReference(mesh.material_textures[reference],base_image) &&
                   preview_texture_valid(base_image.pixels)) {
                    const bool upgraded=try_upgrade(base_image);
                    if(trans_ref<mesh.material_textures.size()) {
                        U2NativeTexturePreview trans_img;
                        if(material_image(trans_ref,&trans_img) &&
                           u2_native_TextureImageMatchesReference(mesh.material_textures[trans_ref],trans_img) &&
                           preview_texture_valid(trans_img.pixels)) {
                            try_upgrade(trans_img);
                            if(u2_native_ApplyAlphaCutoutToTexture(&base_image,trans_img)) {
                                has_alpha_cutout=true;
                            }
                        }
                    }
                    color_map=&base_image.pixels;++textured_meshes;
                    std::printf("[U2 Native Preview] color-map mesh='%s' reference=%zu image=%d size=%ux%u%s\n",
                        mesh.name.c_str(),reference,mesh.material_textures[reference].image_index,
                        base_image.width,base_image.height,upgraded ? " (dictionary-upgraded)" : "");
                }
            }
            if(mesh.texcoords.size()==mesh.positions.size() && mesh.normals.size()==mesh.positions.size()) {
                for(size_t r=0;r<mesh.material_textures.size();++r) {
                    if(mesh.material_textures[r].parameter_name!="g_tNormalMap") continue;
                    if(material_image(r,&normal_image) &&
                       u2_native_TextureImageMatchesReference(mesh.material_textures[r],normal_image) &&
                       normal_image.format==83 && preview_texture_valid(normal_image.pixels)) {
                        const bool upgraded=try_upgrade(normal_image);
                        normal_map=&normal_image.pixels;
                        std::printf("[U2 Native Preview] normal-map mesh='%s' size=%ux%u%s\n",mesh.name.c_str(),
                            normal_image.width,normal_image.height,upgraded ? " (dictionary-upgraded)" : "");
                        break;
                    }
                }
            }
            if(mesh.texcoords.size()==mesh.positions.size()) {
                for(size_t r=0;r<mesh.material_textures.size();++r) {
                    if(mesh.material_textures[r].parameter_name!="g_tSpecMaskMap") continue;
                    if(material_image(r,&spec_image) &&
                       u2_native_TextureImageMatchesReference(mesh.material_textures[r],spec_image) &&
                       preview_texture_valid(spec_image.pixels)) {
                        const bool upgraded=try_upgrade(spec_image);
                        spec_map=&spec_image.pixels;
                        std::printf("[U2 Native Preview] spec-mask mesh='%s' size=%ux%u%s\n",mesh.name.c_str(),
                            spec_image.width,spec_image.height,upgraded ? " (dictionary-upgraded)" : "");
                        break;
                    }
                }
            }
            U2NativeTexturePreview color2_image,spec2_image,blend_image;
            bool has_color2=false,has_spec2=false,has_blend=false;
            if(mesh.texcoords.size()==mesh.positions.size()) {
                auto load_param_tex=[&](const char *param_name,U2NativeTexturePreview &out_img,const char *label) -> bool {
                    for(size_t r=0;r<mesh.material_textures.size();++r) {
                        if(mesh.material_textures[r].parameter_name!=param_name) continue;
                        if(material_image(r,&out_img) &&
                           u2_native_TextureImageMatchesReference(mesh.material_textures[r],out_img) &&
                           preview_texture_valid(out_img.pixels)) {
                            const bool upgraded=try_upgrade(out_img);
                            if(label) std::printf("[U2 Native Preview] %s mesh='%s' size=%ux%u%s\n",label,mesh.name.c_str(),
                                out_img.width,out_img.height,upgraded ? " (dictionary-upgraded)" : "");
                            return true;
                        }
                    }
                    return false;
                };
                has_color2=load_param_tex("g_tColorMap2",color2_image,"color2");
                has_spec2=load_param_tex("g_tSpecMaskMap2",spec2_image,nullptr);
                has_blend=load_param_tex("g_tBlendMap",blend_image,"blend");
            }
            TempleMaterial material;
            U2NativeMaterialScalars scalars{};
            if(u2_native_ExtractMaterialScalars(mesh,has_alpha_cutout,&scalars)) {
                material.double_sided=scalars.double_sided;
                material.translucency=scalars.translucency;
                material.translucency_rgb=scalars.translucency_rgb;
                material.blend_softness=scalars.blend_softness;
                material.blend_offset=scalars.blend_offset;
                material.blend_uv_scale=scalars.blend_uv_scale;
                material.diffuse2_tint=scalars.diffuse2_tint;
                material.blend_color=scalars.blend_color;
                material.disable_env_spec=scalars.disable_env_spec;
            }
            if(color_map) {
                material.color=std::move(base_image.pixels);
                material.color_mips=std::move(base_image.mipmaps);
            }
            else {
                const auto tint=palette[mesh_index%std::size(palette)];
                material.tint={tint.r/255.f,tint.g/255.f,tint.b/255.f,1};
            }
            if(normal_map) {
                material.normal=std::move(normal_image.pixels);
                material.normal_mips=std::move(normal_image.mipmaps);
            }
            if(spec_map) {
                material.spec_mask=std::move(spec_image.pixels);
                material.spec_mask_mips=std::move(spec_image.mipmaps);
            }
            if(has_color2) {
                material.color2=std::move(color2_image.pixels);
                material.color2_mips=std::move(color2_image.mipmaps);
            }
            if(has_spec2) {
                material.spec_mask2=std::move(spec2_image.pixels);
                material.spec_mask2_mips=std::move(spec2_image.mipmaps);
            }
            if(has_blend) {
                material.blend=std::move(blend_image.pixels);
                material.blend_mips=std::move(blend_image.mipmaps);
            }
            // Preserve the same alpha preparation for both renderers.
            // Every GPU material uses the requested alpha<0.5 cutout.
            material_cutout.push_back(has_alpha_cutout);
            materials.push_back(std::move(material));
        }
        prep.meshes=std::move(meshes);
        prep.scene_center=scene_center;
        prep.scene_radius=scene_radius;
        prep.camera=std::move(camera);
        prep.have_start_cam=have_start_cam;
        prep.have_probes=have_probes;
        prep.textured_meshes=textured_meshes;
        prep.basis=basis;
        prep.lights=std::move(lights);
        prep.projection=projection;
        prep.toward_light=toward_light;
        prep.sun_scale=sun_scale;
        prep.material_cutout=std::move(material_cutout);
        prep.materials=std::move(materials);
        *out=std::move(prep);
        return true;
    }

    bool commit_prepared_level(SDL_Renderer *renderer, PreparedLevel &&prep) {
        const Uint64 started=prep.started;
        const char *package_name=prep.package_name.c_str();
        const bool is_menu_temple=prep.is_menu_temple;
        auto meshes=std::move(prep.meshes);
        const auto scene_center=prep.scene_center;
        const float scene_radius=prep.scene_radius;
        auto camera=std::move(prep.camera);
        const bool have_start_cam=prep.have_start_cam;
        const auto basis=prep.basis;
        auto lights=std::move(prep.lights);
        const auto projection=prep.projection;
        const auto toward_light=prep.toward_light;
        const float sun_scale=prep.sun_scale;
        const auto material_cutout=std::move(prep.material_cutout);
        auto materials=std::move(prep.materials);

        std::vector<std::vector<SDL_FRect>> batches;
        std::vector<WireBatch> wire_batches;
        PreviewDepthImage solid;
        const bool solid_ready=solid.reset(1920,1080,0xFF130C08);
        size_t depth_writes=0,lit_vertices=0,textured_meshes=prep.textured_meshes,textured_writes=0;
        const bool have_probes=prep.have_probes;
        size_t visible=0,total=0,visible_edges=0,triangles=0;

        auto session=std::make_unique<VulkanTempleSession>();
        std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> direct_texture(nullptr,SDL_DestroyTexture);
        const auto initial_matrix=temple_view_projection(projection,basis,camera.translated_position);
        bool gpu_rendered=false;
        const char *presenter=renderer ? SDL_GetRendererName(renderer) : nullptr;
        if(solid_ready && presenter && std::strcmp(presenter,"vulkan")==0) {
            const auto props=SDL_GetRendererProperties(renderer);
            VulkanExternalDevice external;
            external.instance=static_cast<VkInstance>(SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_INSTANCE_POINTER,nullptr));
            external.physical_device=static_cast<VkPhysicalDevice>(SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_PHYSICAL_DEVICE_POINTER,nullptr));
            external.device=static_cast<VkDevice>(SDL_GetPointerProperty(props,SDL_PROP_RENDERER_VULKAN_DEVICE_POINTER,nullptr));
            external.fragment_shader_barycentric = SDL_GetBooleanProperty(props, kSdlBarycentricDeviceProperty, false);
            const Sint64 family=SDL_GetNumberProperty(props,SDL_PROP_RENDERER_VULKAN_GRAPHICS_QUEUE_FAMILY_INDEX_NUMBER,-1);
            if(family>=0 && Uint64(family)<=UINT32_MAX && external.instance && external.physical_device && external.device) {
                external.graphics_queue_family=static_cast<uint32_t>(family);
                if(SDL_FlushRenderer(renderer) && session->create(meshes,materials,lights,&external,package_name,&prep.animated_rigs) &&
                   session->render_to_image(initial_matrix,toward_light,nullptr,camera.translated_position,sun_scale)) {
                    const auto texture_props=SDL_CreateProperties();
                    const bool configured=texture_props &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER,SDL_PIXELFORMAT_RGBA32) &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER,SDL_TEXTUREACCESS_STATIC) &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER,1920) &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER,1080) &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_VULKAN_TEXTURE_NUMBER,static_cast<Sint64>(session->color_image_handle())) &&
                        SDL_SetNumberProperty(texture_props,SDL_PROP_TEXTURE_CREATE_VULKAN_LAYOUT_NUMBER,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                    if(configured) direct_texture.reset(SDL_CreateTextureWithProperties(renderer,texture_props));
                    SDL_DestroyProperties(texture_props);
                    gpu_rendered=bool(direct_texture);
                }
            }
            if(!gpu_rendered) std::printf("[U2 Native Vulkan] direct texture unavailable; trying readback fallback: %s\n",SDL_GetError());
        }
        if(!gpu_rendered) gpu_rendered=solid_ready && session->create(meshes,materials,lights,nullptr,package_name,&prep.animated_rigs) &&
            session->render(initial_matrix,toward_light,solid.pixels,nullptr,camera.translated_position,sun_scale);
        if(!gpu_rendered) session.reset();
        std::printf("[U2 Native Preview] active path=%s\n",gpu_rendered ? "Vulkan trilinear mipmaps" : "CPU fallback");
        for (size_t mesh_index=0;mesh_index<meshes.size();++mesh_index) {
            const auto &mesh=meshes[mesh_index];
            const auto &material=materials[mesh_index];
            const auto *color_map=preview_texture_valid(material.color) ? &material.color : nullptr;
            const auto *normal_map=preview_texture_valid(material.normal) ? &material.normal : nullptr;
            const bool has_alpha_cutout=material_cutout[mesh_index];
            auto &points=batches.emplace_back();
            auto &wire=wire_batches.emplace_back();
            const auto tint=palette[(batches.size()-1)%std::size(palette)];
            const SDL_FColor color{tint.r/255.0f,tint.g/255.0f,tint.b/255.0f,1};
            std::vector<float> brightness(mesh.positions.size(),1);
            bool normals_valid=mesh.normals.size()==mesh.positions.size();
            if(normals_valid) for(size_t v=0;v<mesh.normals.size();++v) {
                const auto &n=mesh.normals[v];
                if(!preview_light_intensity({n[0],n[1],n[2]},toward_light,&brightness[v])) { normals_valid=false;break; }
            }
            std::vector<PreviewDepthImage::SH> vertex_sh;
            if(!gpu_rendered && have_probes && normals_valid) {
                vertex_sh.reserve(mesh.positions.size());
                for(const auto &position : mesh.positions)
                    vertex_sh.push_back(PreviewDepthImage::probe_coefficients(lights,{position[0],position[1],position[2]}));
            }
            if(normals_valid) lit_vertices+=brightness.size();
            else {
                std::fill(brightness.begin(),brightness.end(),1);
                std::printf("[U2 Native Preview] lighting unavailable for '%s': keeping flat colors\n",mesh.name.c_str());
            }
            std::vector<std::array<float,4>> clip_vertices;
            clip_vertices.reserve(mesh.positions.size());
            points.reserve(mesh.positions.size());
            total+=mesh.positions.size();
            for (const auto &position : mesh.positions) {
                std::array<float,3> delta,view{};
                for(size_t i=0;i<3;++i) delta[i]=position[i]-camera.translated_position[i];
                for(size_t i=0;i<3;++i)
                    for(size_t j=0;j<3;++j) view[i]+=basis[i][j]*delta[j];
                clip_vertices.push_back({projection[0]*view[0],projection[5]*view[1],
                    projection[10]*view[2]+projection[14],view[2]});
                if (!(view[2]>=0.24f && view[2]<=5000)) continue;
                const float nx=projection[0]*view[0]/view[2],ny=projection[5]*view[1]/view[2];
                if (!std::isfinite(nx) || !std::isfinite(ny) || nx < -1 || nx > 1 || ny < -1 || ny > 1) continue;
                points.push_back({(nx+1)*960-1.25f,(1-ny)*540-1.25f,2.5f,2.5f});
            }
            visible+=points.size();
            triangles+=mesh.triangles.size();
            if(solid_ready && !gpu_rendered) {
                const uint32_t rgba=uint32_t(tint.r)|(uint32_t(tint.g)<<8)|(uint32_t(tint.b)<<16)|0xFF000000u;
                for(const auto &triangle : mesh.triangles) {
                    std::array<std::array<float,2>,3> uv{};
                    if(color_map || normal_map) for(size_t c=0;c<3;++c) uv[c]=mesh.texcoords[triangle[c]];
                    PreviewDepthImage::NormalLighting lighting;
                    lighting.toward_light=toward_light;
                    lighting.probes_available=!vertex_sh.empty();
                    if(normals_valid) for(size_t c=0;c<3;++c) {
                        for(size_t axis=0;axis<3;++axis) lighting.normals[c][axis]=mesh.normals[triangle[c]][axis];
                        if(lighting.probes_available) lighting.sh[c]=vertex_sh[triangle[c]];
                    }
                    const U2NativeTexturePixels *triangle_normal=nullptr;
                    if(normal_map && normals_valid) {
                        std::array<PreviewDepthImage::Vec3,3> positions{};
                        for(size_t c=0;c<3;++c) for(size_t axis=0;axis<3;++axis) {
                            positions[c][axis]=mesh.positions[triangle[c]][axis];
                            lighting.normals[c][axis]=mesh.normals[triangle[c]][axis];
                        }
                        if(PreviewDepthImage::tangent_frame(positions,uv,&lighting)) triangle_normal=normal_map;
                    }
                    const size_t writes=solid.triangle({clip_vertices[triangle[0]],clip_vertices[triangle[1]],clip_vertices[triangle[2]]},rgba,
                        {brightness[triangle[0]],brightness[triangle[1]],brightness[triangle[2]]},color_map,uv,has_alpha_cutout,triangle_normal,lighting);
                    depth_writes+=writes;if(color_map) textured_writes+=writes;
                }
            }
            std::set<uint32_t> edges;
            for(const auto &triangle : mesh.triangles) for(size_t corner=0;corner<3;++corner) {
                uint16_t lo=triangle[corner],hi=triangle[(corner+1)%3];
                if(lo>hi) std::swap(lo,hi);
                if(lo==hi || !edges.insert((uint32_t(lo)<<16)|hi).second) continue;
                auto a=clip_vertices[lo],b=clip_vertices[hi];
                if(!clip_preview_line(a,b)) continue;
                const float ax=(a[0]/a[3]+1)*960,ay=(1-a[1]/a[3])*540;
                const float bx=(b[0]/b[3]+1)*960,by=(1-b[1]/b[3])*540;
                const float dx=bx-ax,dy=by-ay,length=std::hypot(dx,dy);
                if(!(length>0.0001f) || !std::isfinite(length)) continue;
                const float nx=-dy/length*0.55f,ny=dx/length*0.55f;
                const int base=static_cast<int>(wire.vertices.size());
                wire.vertices.push_back({{ax+nx,ay+ny},color,{0,0}});
                wire.vertices.push_back({{ax-nx,ay-ny},color,{0,0}});
                wire.vertices.push_back({{bx-nx,by-ny},color,{0,0}});
                wire.vertices.push_back({{bx+nx,by+ny},color,{0,0}});
                wire.indices.insert(wire.indices.end(),{base,base+1,base+2,base,base+2,base+3});
                ++visible_edges;
            }
        }
        if (!visible && !gpu_rendered) return false;
        m_batches=std::move(batches);m_visible=visible;m_total=total;
        m_wire_batches=std::move(wire_batches);m_visible_edges=visible_edges;m_triangles=triangles;
        m_textured_meshes=(gpu_rendered || textured_writes) ? textured_meshes : 0;
        m_covered_pixels=0;
        if(gpu_rendered && !direct_texture) {
            for(uint32_t value : solid.pixels) if(value!=0xFF130C08u) ++m_covered_pixels;
        } else for(float value : solid.depth) if(std::isfinite(value)) ++m_covered_pixels;
        release_texture();m_solid_image=std::move(solid);
        m_vulkan_session=std::move(session);
        m_zero_readback=bool(direct_texture);
        m_solid_texture=direct_texture.release();
        if(m_zero_readback) {
            SDL_SetTextureBlendMode(m_solid_texture,SDL_BLENDMODE_NONE);
            std::printf("[U2 Native Vulkan] zero-readback direct texture active (Presenter: vulkan)\n");
        }
        m_projection=projection;m_base_basis=basis;m_base_eye=camera.translated_position;m_toward_light=toward_light;m_sun_scale=sun_scale;
        m_package_name=package_name;m_scene_radius=scene_radius;m_free_camera=false;
        m_spawned_player=prep.spawned_player;m_spawned_flynn=prep.spawned_flynn;
        if(have_start_cam && !is_menu_temple && visible==0 && total>0) {
            m_base_basis=aim_basis_toward(m_base_eye,scene_center);
            std::printf("[U2 Native Preview] start camera had 0 vertices in frustum; aimed at scene_center (%.1f, %.1f, %.1f)\n",
                scene_center[0],scene_center[1],scene_center[2]);
        }
        m_frame=0;m_animation_started=0;m_last_frame_log=0;
        m_static_camera=temple_resolve_static_camera(std::getenv("BB_NATIVE_STATIC_CAMERA"));
        m_mode=(m_zero_readback || m_covered_pixels) ? Mode::Solid : Mode::Wireframe;
        std::printf("[U2 Native Preview] temple meshes=%zu positions=%zu visible=%zu triangles=%zu visible-edges=%zu camera='%s' reference-view zoom=1.303225398 near=0.24 far=5000\n",
            meshes.size(),total,visible,triangles,visible_edges,camera.name.c_str());
        if(m_zero_readback)
            std::printf("[U2 Native Preview] solid GPU image ready (coverage not read back)\n");
        else if(gpu_rendered)
            std::printf("[U2 Native Preview] solid non-background-pixels=%zu cache-ms=%llu (Vulkan image; static reference view)\n",
                m_covered_pixels,static_cast<unsigned long long>(SDL_GetTicks()-started));
        else
            std::printf("[U2 Native Preview] solid covered-pixels=%zu depth-passing-samples=%zu cache-ms=%llu (CPU depth image; static reference view)\n",
                m_covered_pixels,depth_writes,static_cast<unsigned long long>(SDL_GetTicks()-started));
        std::printf("[U2 Native Preview] SH probes=%zu K=4 inverse-distance per vertex; RGB L2 per pixel; Reinhard (viewer convention)\n",lights.probes.size());
        std::printf("[U2 Native Preview] fallback lighting normals=%zu/%zu ambient=0.22 diffuse=0.78 (viewer preset; per-pixel normal maps with Gouraud fallback)\n",lit_vertices,total);
        if(gpu_rendered)
            std::printf("[U2 Native Preview] textured meshes=%zu (Vulkan trilinear mipmaps; viewer material convention)\n",textured_meshes);
        else
            std::printf("[U2 Native Preview] textured meshes=%zu depth-passing-samples=%zu (column base color only; no original material, mip selection or anisotropy)\n",textured_meshes,textured_writes);
        return true;
    }

    bool load(SDL_Renderer *renderer=nullptr,const char *package_name="menu-temple") {
        PreparedLevel prep;
        return prepare_level(package_name,&prep) && commit_prepared_level(renderer,std::move(prep));
    }
    bool ready() const { return m_visible!=0 || m_zero_readback || m_covered_pixels!=0; }
    bool free_camera() const { return m_free_camera; }
    void set_free_camera(bool enabled) {
        if(m_free_camera==enabled) return;
        toggle_free_camera();
    }
    void toggle_free_camera() {
        m_free_camera=!m_free_camera;
        if(m_free_camera) {
            m_free_eye=m_base_eye;
            const auto &fwd=m_base_basis[2];
            m_free_yaw=std::atan2(fwd[0],fwd[2]);
            m_free_pitch=std::asin(std::clamp(fwd[1],-0.99f,0.99f));
        }
        std::printf("[U2 Native Preview] free_camera=%s\n",m_free_camera ? "on" : "off");
        std::fflush(stdout);
    }
    void rotate_free_camera(float dx,float dy) {
        if(!m_free_camera) return;
        constexpr float kSensitivity=0.003f;
        m_free_yaw+=dx*kSensitivity;
        m_free_pitch=std::clamp(m_free_pitch-dy*kSensitivity,-1.50f,1.50f);
    }
    void update_free_camera(float dt,float move_fwd,float move_right,float move_up,bool fast) {
        if(!m_free_camera || !(dt>0.0f) || !std::isfinite(dt)) return;
        const auto basis=free_camera_basis(m_free_yaw,m_free_pitch);
        const float speed=std::max(8.0f,m_scene_radius*0.35f)*(fast ? 3.0f : 1.0f)*dt;
        for(size_t i=0;i<3;++i) {
            m_free_eye[i]+=speed*(move_fwd*basis[2][i]+move_right*basis[0][i]);
        }
        m_free_eye[1]+=speed*move_up;
    }
    void toggle_mode() {
        if(m_mode==Mode::Solid) m_mode=Mode::Wireframe;
        else if(m_mode==Mode::Wireframe) m_mode=Mode::Points;
        else m_mode=(m_zero_readback || m_covered_pixels) ? Mode::Solid : Mode::Wireframe;
        std::printf("[U2 Native Preview] mode=%s\n",m_mode==Mode::Solid ? "solid" : m_mode==Mode::Wireframe ? "wireframe" : "points");
        std::fflush(stdout);
    }
    void draw(SDL_Renderer *renderer,bool show_caption=true) {
        if (!ready()) return;
        SDL_SetRenderDrawColor(renderer,8,12,19,255);SDL_RenderClear(renderer);
        if(m_mode==Mode::Solid && !m_solid_texture) {
            m_solid_texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STREAMING,1920,1080);
            if(!m_solid_texture || !SDL_UpdateTexture(m_solid_texture,nullptr,m_solid_image.pixels.data(),1920*int(sizeof(uint32_t)))) {
                std::printf("[U2 Native Preview] solid texture upload failed: %s\n",SDL_GetError());
                release_texture();m_mode=Mode::Wireframe;
            } else {
                SDL_SetTextureBlendMode(m_solid_texture,SDL_BLENDMODE_NONE);
                std::printf("[U2 Native Preview] solid image uploaded to SDL texture\n");
            }
        }
        const char *static_scene_env=std::getenv("BB_NATIVE_STATIC_SCENE");
        const bool animate_noise=!(static_scene_env && std::strcmp(static_scene_env,"1")==0);
        if(m_mode==Mode::Solid && m_vulkan_session && (!m_zero_readback || !m_static_camera || m_free_camera || !m_frame || animate_noise)) {
            const Uint64 now=SDL_GetTicks();
            if(!m_frame) m_animation_started=now;
            const double anim_t=m_frame ? double(now-m_animation_started)/1000.0 : 0.0;
            std::array<float,3> anim_eye=m_base_eye;
            std::array<float,16> matrix{};
            if(m_free_camera) {
                anim_eye=m_free_eye;
                matrix=temple_view_projection(m_projection,free_camera_basis(m_free_yaw,m_free_pitch),m_free_eye);
            } else {
                matrix=temple_animated_camera_view_projection(m_projection,m_base_basis,m_base_eye,
                    anim_t,m_static_camera,&anim_eye);
            }
            float noise_time=animate_noise ? float(anim_t) : 0.f;
            if(const char *cap_t=std::getenv("BB_NATIVE_CAPTURE_TIME"); cap_t && cap_t[0]) {
                char *end=nullptr;
                const float forced=std::strtof(cap_t,&end);
                if(end && end!=cap_t && std::isfinite(forced) && forced>=0.f) noise_time=forced;
            }
            double gpu_ms=0;
            const bool rendered=m_zero_readback ?
                (SDL_FlushRenderer(renderer) && m_vulkan_session->render_to_image(matrix,m_toward_light,&gpu_ms,anim_eye,m_sun_scale,noise_time)) :
                m_vulkan_session->render(matrix,m_toward_light,m_solid_image.pixels,&gpu_ms,anim_eye,m_sun_scale,noise_time);
            if(rendered) {
                if(!m_zero_readback && !SDL_UpdateTexture(m_solid_texture,nullptr,m_solid_image.pixels.data(),1920*int(sizeof(uint32_t)))) {
                    std::printf("[U2 Native Preview] realtime texture upload failed: %s\n",SDL_GetError());
                    m_vulkan_session.reset();
                }
                ++m_frame;
                if(m_frame==1 || now-m_last_frame_log>=1000) {
                    std::printf("[U2 Native Vulkan] realtime frame=%llu gpu-ms=%.2f exposure=%.4f\n",
                        static_cast<unsigned long long>(m_frame),gpu_ms,m_vulkan_session->current_exposure());
                    m_last_frame_log=now;
                }
            } else {
                if(m_zero_readback) { release_texture();m_mode=Mode::Wireframe; }
                else m_vulkan_session.reset(); // Keep the last successful static image.
            }
        }
        if(m_mode==Mode::Solid) SDL_RenderTexture(renderer,m_solid_texture,nullptr,nullptr);
        else for(size_t i=0;i<m_batches.size();++i) {
            if(m_mode==Mode::Wireframe) {
                const auto &wire=m_wire_batches[i];
                if(!wire.indices.empty()) SDL_RenderGeometry(renderer,nullptr,wire.vertices.data(),static_cast<int>(wire.vertices.size()),
                    wire.indices.data(),static_cast<int>(wire.indices.size()));
                continue;
            }
            const auto color=palette[i%std::size(palette)];
            SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);
            if (!m_batches[i].empty()) SDL_RenderFillRects(renderer,m_batches[i].data(),static_cast<int>(m_batches[i].size()));
        }
        if(!show_caption) return;
        SDL_SetRenderDrawColor(renderer,8,12,19,230);
        const SDL_FRect bar{0,0,1920,56};SDL_RenderFillRect(renderer,&bar);
        SDL_SetRenderDrawColor(renderer,240,235,220,255);
        char caption[200];
        const char *label=(m_package_name.empty() || m_package_name=="menu-temple") ? "TEMPLE" : m_package_name.c_str();
        const char *cam_label=m_free_camera ? "CAM LIBRE (ZQSD+SOURIS)" : "F2: CAM LIBRE";
        if(m_mode==Mode::Solid) std::snprintf(caption,sizeof(caption),"%s - %sECLAIRAGE DE PREVISUALISATION   |   %zu triangles   |   %s   |   ESPACE : fil de fer   |   ECHAP : quitter",
            label,m_textured_meshes ? "PIERRE TEXTUREE / " : "",m_triangles,cam_label);
        else if(m_mode==Mode::Wireframe) std::snprintf(caption,sizeof(caption),"%s - FIL DE FER NATIF   |   %zu triangles / %zu aretes visibles   |   ESPACE : sommets   |   ECHAP : quitter",label,m_triangles,m_visible_edges);
        else std::snprintf(caption,sizeof(caption),"%s - SOMMETS   |   %zu / %zu points   |   ESPACE : surfaces   |   ECHAP : quitter",label,m_visible,m_total);
        SDL_RenderDebugText(renderer,24,24,caption);
    }
private:
    static std::array<std::array<float,3>,3> aim_basis_toward(const std::array<float,3> &eye,const std::array<float,3> &target) {
        std::array<float,3> fwd{target[0]-eye[0],target[1]-eye[1],target[2]-eye[2]};
        const float flen=std::hypot(fwd[0],fwd[1],fwd[2]);
        if(!(flen>1e-4f)) return {{{1,0,0},{0,1,0},{0,0,1}}};
        for(float &c : fwd) c/=flen;
        const std::array<float,3> up_ref=(std::abs(fwd[1])<0.99f) ? std::array<float,3>{0.f,1.f,0.f} : std::array<float,3>{0.f,0.f,1.f};
        std::array<float,3> right{up_ref[1]*fwd[2]-up_ref[2]*fwd[1],up_ref[2]*fwd[0]-up_ref[0]*fwd[2],up_ref[0]*fwd[1]-up_ref[1]*fwd[0]};
        const float rlen=std::hypot(right[0],right[1],right[2]);
        if(!(rlen>1e-4f)) return {{{1,0,0},{0,1,0},{0,0,1}}};
        for(float &c : right) c/=rlen;
        std::array<float,3> up{fwd[1]*right[2]-fwd[2]*right[1],fwd[2]*right[0]-fwd[0]*right[2],fwd[0]*right[1]-fwd[1]*right[0]};
        return {right,up,fwd};
    }
    static std::array<std::array<float,3>,3> free_camera_basis(float yaw,float pitch) {
        const float cp=std::cos(pitch),sp=std::sin(pitch),sy=std::sin(yaw),cy=std::cos(yaw);
        const std::array<float,3> fwd{cp*sy,sp,cp*cy};
        const std::array<float,3> right{cy,0.0f,-sy};
        const std::array<float,3> up{fwd[1]*right[2]-fwd[2]*right[1],fwd[2]*right[0]-fwd[0]*right[2],fwd[0]*right[1]-fwd[1]*right[0]};
        return {right,up,fwd};
    }
    std::string m_package_name;
    std::vector<std::vector<SDL_FRect>> m_batches;
    std::vector<WireBatch> m_wire_batches;
    size_t m_visible{0},m_total{0};
    size_t m_visible_edges{0},m_triangles{0};
    std::unique_ptr<VulkanTempleSession> m_vulkan_session;
    std::array<float,16> m_projection{};
    std::array<std::array<float,3>,3> m_base_basis{};
    std::array<float,3> m_base_eye{},m_toward_light{};
    float m_sun_scale{},m_scene_radius{50.0f};
    std::array<float,3> m_free_eye{};
    float m_free_yaw{0.0f},m_free_pitch{0.0f};
    bool m_free_camera{false};
    bool m_spawned_player{false},m_spawned_flynn{false};
public:
    bool spawned_player() const { return m_spawned_player; }
    bool spawned_flynn() const { return m_spawned_flynn; }
private:
    Uint64 m_frame{},m_animation_started{},m_last_frame_log{};
    bool m_static_camera{true};
    bool m_zero_readback{};
    PreviewDepthImage m_solid_image;
    SDL_Texture *m_solid_texture{nullptr};
    size_t m_covered_pixels{0};
    size_t m_textured_meshes{0};
    Mode m_mode{Mode::Wireframe};
};
} // namespace u2::standalone
