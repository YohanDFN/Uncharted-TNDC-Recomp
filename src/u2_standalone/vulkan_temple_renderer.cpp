#include "vulkan_temple_renderer.h"
#include "godrays_data.h"
#include "particles_data.h"
#include "ps4_shader_bridge.h"
#include "ndlib/io/package_manager.h"
#include "ndlib/render/ngen/fx_preview.h"
#include "../runtime.h"
#include <vulkan/vulkan.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <bit>
#include <filesystem>
#include <fstream>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace u2::standalone {
namespace {
constexpr uint32_t width=1920,height=1080,shadow_size=2048;
constexpr VkExtent2D bloom_lod0{width/4,height/4};
constexpr VkExtent2D bloom_lod1{bloom_lod0.width/2,bloom_lod0.height/2};
constexpr VkExtent2D bloom_lod2{bloom_lod1.width/2,bloom_lod1.height/2};
constexpr uint32_t half_w=std::max(1u,width/2),half_h=std::max(1u,height/2);
constexpr float kGodraysReferencePhase=12.5066671f;

float captured_menu_exposure() {
    static const float exposure=[] {
        float ev=0.f;
        return u2_native_EvaluatePs4Exposure({},0.f,&ev);
    }();
    return exposure;
}
inline float godrays_noise_phase(float time=0.f) { return kGodraysReferencePhase+time; }
constexpr uint32_t vertex_spv[]=
#include "temple_vert.inc"
;
constexpr uint32_t fragment_spv[]=
#include "temple_frag.inc"
;
constexpr uint32_t godrays_vertex_spv[]=
#include "shaders/godrays_vert.inc"
;
constexpr uint32_t godrays_fragment_spv[]=
#include "shaders/godrays_frag.inc"
;
constexpr uint32_t godrays_resolve_fragment_spv[]=
#include "shaders/godrays_resolve_frag.inc"
;
constexpr uint32_t particles_vertex_spv[]=
#include "shaders/particles_vert.inc"
;
constexpr uint32_t particles_fragment_spv[]=
#include "shaders/particles_frag.inc"
;
struct GodraysPush { std::array<float,16> matrix; std::array<float,4> weights; std::array<float,4> phase; };
static_assert(sizeof(GodraysPush)==96);
constexpr uint32_t shadow_vertex_spv[]=
#include "shadow_vert.inc"
;
constexpr uint32_t shadow_fragment_spv[]=
#include "shadow_frag.inc"
;
constexpr uint32_t gbuffer_fragment_spv[]=
#include "gbuffer_frag.inc"
;
constexpr uint32_t ps4_opaque_55af766b_vertex_spv[]=
#include "ps4_opaque_55af766b_vert.inc"
;
constexpr uint32_t ps4_flags_8bfd9667_vertex_spv[]=
#include "ps4_flags_8bfd9667_vert.inc"
;
constexpr uint32_t ps4_actor_a3abc74e_vertex_spv[]=
#include "ps4_actor_a3abc74e_vert.inc"
;
constexpr uint32_t ps4_actor_617ebf88_vertex_spv[]=
#include "ps4_actor_617ebf88_vert.inc"
;
constexpr uint32_t post_vertex_spv[]=
#include "post_vert.inc"
;
#include "bloom_frag.inc"
constexpr uint32_t post_fragment_spv[]=
#include "post_frag.inc"
;
constexpr uint32_t barycentric_probe_spv[]=
#include "barycentric_probe_frag.inc"
;
constexpr uint32_t ps4_fullscreen_vert_spv[]=
#include "shaders/ps4_fullscreen_vert.inc"
;
constexpr uint32_t ssao_fragment_spv[]=
#include "shaders/ssao_frag.inc"
;
constexpr uint32_t ssao_blur_fragment_spv[]=
#include "shaders/ssao_blur_frag.inc"
;
constexpr uint32_t dof_fragment_spv[]=
#include "shaders/dof_frag.inc"
;
struct Push {
    std::array<float,16> matrix;
    std::array<float,4> tint,light,flags,camera_pos;
};
struct PostPush {
    std::array<float,4> params;
};
struct SsaoPush {
    std::array<float,16> view_proj;
    std::array<float,16> inv_view_proj;
    std::array<float,4> eye_and_params;
};
struct BlurPush {
    std::array<float,4> texel_and_params;
};
struct EnvCubeUbo {
    std::array<float,4> proxy_min;
    std::array<float,4> proxy_max;
    std::array<float,4> probe_pos;
    std::array<float,4> inv_row0;
    std::array<float,4> inv_row1;
    std::array<float,4> inv_row2;
    std::array<float,4> proxy_trans;
    std::array<float,4> params; // intensity, maxLod, active, padding
};
static_assert(sizeof(Push)==128 && offsetof(Push,tint)==64 && offsetof(Push,flags)==96 && offsetof(Push,camera_pos)==112);
static_assert(sizeof(SsaoPush)==144 && sizeof(BlurPush)==16 && sizeof(EnvCubeUbo)==128);
bool resolve_app0_path(const char *guest_path,std::string &out) {
    char buf[1024]{};
    if(runtime_file_translate(guest_path,buf,sizeof(buf))==0 && buf[0]) { out=buf; return true; }
    const char *env_game=std::getenv("BB_GAME_DIR");
    if(env_game && *env_game && std::strncmp(guest_path,"/app0/",6)==0) {
        out=std::string(env_game)+"/"+(guest_path+6);
        return true;
    }
    return false;
}
void load_bpdata1_cubemap(const char *package_name,EnvCubeUbo &ubo,std::vector<uint8_t> &dds_bytes) {
    const bool is_menu_temple=package_name && std::strcmp(package_name,"menu-temple")==0;
    if(is_menu_temple) {
        ubo.proxy_min={-13.03148365f,-7.03237343f,-9.18978310f,0.f};
        ubo.proxy_max={13.35341167f,14.43364716f,15.58005047f,0.f};
        ubo.probe_pos={-82.38055009f,23.26197105f,-24.09392521f,0.f};
        ubo.inv_row0={1.f,0.f,0.f,0.f};
        ubo.inv_row1={0.f,1.f,0.f,0.f};
        ubo.inv_row2={0.f,0.f,1.f,0.f};
        ubo.proxy_trans={-82.38055009f,24.31361175f,-25.15962079f,0.f};
        ubo.params={0.25f,6.f,0.f,0.f}; // #14 43b8ee5e #300, fd[105]
    } else {
        ubo={};
        ubo.inv_row0={1.f,0.f,0.f,0.f};
        ubo.inv_row1={0.f,1.f,0.f,0.f};
        ubo.inv_row2={0.f,0.f,1.f,0.f};
    }
    std::string json_path;
    std::string tex_rel=is_menu_temple ? "/cubemap/war-temple-1-entrance-sunny//interior_01" : "";
    const std::string pkg=package_name && *package_name ? package_name : "menu-temple";
    if(resolve_app0_path(("/app0/u2data/build/main/bpdata1/"+pkg+".json").c_str(),json_path)) {
        std::ifstream jf(json_path,std::ios::binary);
        if(jf) {
            const std::string text((std::istreambuf_iterator<char>(jf)),std::istreambuf_iterator<char>());
            const auto parse_floats=[&](const char *key,float *dst,size_t count) {
                const size_t k=text.find(key);
                if(k==std::string::npos) return;
                size_t p=text.find(':',k);
                if(p==std::string::npos) return;
                ++p;
                for(size_t i=0;i<count;++i) {
                    while(p<text.size() && (text[p]==' ' || text[p]=='\t' || text[p]=='\r' || text[p]=='\n' || text[p]=='[' || text[p]==',')) ++p;
                    char *end=nullptr;
                    const float val=std::strtof(text.c_str()+p,&end);
                    if(end==text.c_str()+p) break;
                    dst[i]=val;
                    p=static_cast<size_t>(end-text.c_str());
                }
            };
            parse_floats("\"ReflectionProxyBBoxMin\"",ubo.proxy_min.data(),3);
            parse_floats("\"ReflectionProxyBBoxMax\"",ubo.proxy_max.data(),3);
            parse_floats("\"Position\"",ubo.probe_pos.data(),3);
            parse_floats("\"Intensity\"",&ubo.params[0],1);
            std::array<float,12> m{};
            m[0]=1.f;m[5]=1.f;m[10]=1.f;
            parse_floats("\"ReflectionProxyMatrix\"",m.data(),12);
            ubo.proxy_trans={m[3],m[7],m[11],0.f};
            const float det=m[0]*(m[5]*m[10]-m[6]*m[9])-m[1]*(m[4]*m[10]-m[6]*m[8])+m[2]*(m[4]*m[9]-m[5]*m[8]);
            if(std::abs(det)>1e-8f) {
                const float id=1.f/det;
                ubo.inv_row0={(m[5]*m[10]-m[6]*m[9])*id,(m[2]*m[9]-m[1]*m[10])*id,(m[1]*m[6]-m[2]*m[5])*id,0.f};
                ubo.inv_row1={(m[6]*m[8]-m[4]*m[10])*id,(m[0]*m[10]-m[2]*m[8])*id,(m[2]*m[4]-m[0]*m[6])*id,0.f};
                ubo.inv_row2={(m[4]*m[9]-m[5]*m[8])*id,(m[1]*m[8]-m[0]*m[9])*id,(m[0]*m[5]-m[1]*m[4])*id,0.f};
            }
            const size_t tk=text.find("\"Texture\"");
            if(tk!=std::string::npos) {
                const size_t q1=text.find('"',text.find(':',tk)+1);
                const size_t q2=(q1!=std::string::npos) ? text.find('"',q1+1) : std::string::npos;
                if(q1!=std::string::npos && q2!=std::string::npos && q2>q1+1) tex_rel=text.substr(q1+1,q2-q1-1);
            }
        }
    }
    std::string clean_rel;
    for(char c : tex_rel) if(!(c=='/' && !clean_rel.empty() && clean_rel.back()=='/')) clean_rel.push_back(c);
    if(!clean_rel.empty() && clean_rel.front()!='/') clean_rel="/"+clean_rel;
    const std::string guest_dds="/app0/u2data"+clean_rel+".dds";
    std::string dds_path;
    if(resolve_app0_path(guest_dds.c_str(),dds_path)) {
        std::ifstream df(dds_path,std::ios::binary|std::ios::ate);
        if(df) {
            const auto sz=df.tellg();
            if(sz>128) {
                dds_bytes.resize(static_cast<size_t>(sz));
                df.seekg(0);
                df.read(reinterpret_cast<char *>(dds_bytes.data()),sz);
            }
        }
    }
}
std::array<float,16> invert_mat4(const std::array<float,16> &m) {
    std::array<float,16> inv{};
    inv[0]=m[5]*m[10]*m[15]-m[5]*m[11]*m[14]-m[9]*m[6]*m[15]+m[9]*m[7]*m[14]+m[13]*m[6]*m[11]-m[13]*m[7]*m[10];
    inv[4]=-m[4]*m[10]*m[15]+m[4]*m[11]*m[14]+m[8]*m[6]*m[15]-m[8]*m[7]*m[14]-m[12]*m[6]*m[11]+m[12]*m[7]*m[10];
    inv[8]=m[4]*m[9]*m[15]-m[4]*m[11]*m[13]-m[8]*m[5]*m[15]+m[8]*m[7]*m[13]+m[12]*m[5]*m[11]-m[12]*m[7]*m[9];
    inv[12]=-m[4]*m[9]*m[14]+m[4]*m[10]*m[13]+m[8]*m[5]*m[14]-m[8]*m[6]*m[13]-m[12]*m[5]*m[10]+m[12]*m[6]*m[9];
    inv[1]=-m[1]*m[10]*m[15]+m[1]*m[11]*m[14]+m[9]*m[2]*m[15]-m[9]*m[3]*m[14]-m[13]*m[2]*m[11]+m[13]*m[3]*m[10];
    inv[5]=m[0]*m[10]*m[15]-m[0]*m[11]*m[14]-m[8]*m[2]*m[15]+m[8]*m[3]*m[14]+m[12]*m[2]*m[11]-m[12]*m[3]*m[10];
    inv[9]=-m[0]*m[9]*m[15]+m[0]*m[11]*m[13]+m[8]*m[1]*m[15]-m[8]*m[3]*m[13]-m[12]*m[1]*m[11]+m[12]*m[3]*m[9];
    inv[13]=m[0]*m[9]*m[14]-m[0]*m[10]*m[13]-m[8]*m[1]*m[14]+m[8]*m[2]*m[13]+m[12]*m[1]*m[10]-m[12]*m[2]*m[9];
    inv[2]=m[1]*m[6]*m[15]-m[1]*m[7]*m[14]-m[5]*m[2]*m[15]+m[5]*m[3]*m[14]+m[13]*m[2]*m[7]-m[13]*m[3]*m[6];
    inv[6]=-m[0]*m[6]*m[15]+m[0]*m[7]*m[14]+m[4]*m[2]*m[15]-m[4]*m[3]*m[14]-m[12]*m[2]*m[7]+m[12]*m[3]*m[6];
    inv[10]=m[0]*m[5]*m[15]-m[0]*m[7]*m[13]-m[4]*m[1]*m[15]+m[4]*m[3]*m[13]+m[12]*m[1]*m[7]-m[12]*m[3]*m[5];
    inv[14]=-m[0]*m[5]*m[14]+m[0]*m[6]*m[13]+m[4]*m[1]*m[14]-m[4]*m[2]*m[13]-m[12]*m[1]*m[6]+m[12]*m[2]*m[5];
    inv[3]=-m[1]*m[6]*m[11]+m[1]*m[7]*m[10]+m[5]*m[2]*m[11]-m[5]*m[3]*m[10]-m[9]*m[2]*m[7]+m[9]*m[3]*m[6];
    inv[7]=m[0]*m[6]*m[11]-m[0]*m[7]*m[10]-m[4]*m[2]*m[11]+m[4]*m[3]*m[10]+m[8]*m[2]*m[7]-m[8]*m[3]*m[6];
    inv[11]=-m[0]*m[5]*m[11]+m[0]*m[7]*m[9]+m[4]*m[1]*m[11]-m[4]*m[3]*m[9]-m[8]*m[1]*m[7]+m[8]*m[3]*m[5];
    inv[15]=m[0]*m[5]*m[10]-m[0]*m[6]*m[9]-m[4]*m[1]*m[10]+m[4]*m[2]*m[9]+m[8]*m[1]*m[6]-m[8]*m[2]*m[5];
    const float det=m[0]*inv[0]+m[1]*inv[4]+m[2]*inv[8]+m[3]*inv[12];
    if(std::abs(det)<1e-12f) return {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
    const float inv_det=1.f/det;
    for(float &v : inv) v*=inv_det;
    return inv;
}
void check(VkResult result,const char *operation) {
    if(result!=VK_SUCCESS) throw std::runtime_error(std::string(operation)+" VkResult="+std::to_string(result));
}
// Value-initialize the entire Vulkan structure, including extension pointers.
template<class T> T info(VkStructureType type) { T value{};value.sType=type;return value; }
struct Buffer { VkBuffer handle{};VkDeviceMemory memory{};VkDeviceSize size{};void *mapped{nullptr}; };
struct TempleDynamicVertex { std::array<float,3> position;std::array<float,3> normal; };
struct TempleStaticVertex { std::array<float,4> tangent;std::array<float,2> uv;std::array<std::array<float,4>,9> sh; };
static_assert(sizeof(TempleDynamicVertex)==24 && sizeof(TempleStaticVertex)==168);
struct Image { VkImage handle{};VkDeviceMemory memory{};VkImageView view{}; };
constexpr uint32_t fxaa_fragment_spv[]=
#include "shaders/fxaa_frag.inc"
;
struct Ps4PostStage {
    VkFramebuffer framebuffer{};
    VkDescriptorSetLayout descriptors{};
    VkDescriptorPool pool{};
    VkDescriptorSet set{};
    VkPipelineLayout layout{};
    VkPipeline pipeline{};
};

class Renderer {
public:
    VkInstance instance{};
    VkPhysicalDevice physical{};
    VkPhysicalDeviceProperties properties{};
    VkDevice device{};
    VkQueue queue{};
    bool m_owns_device{true};
    bool barycentric_probe_enabled{};
    bool ps4_spirv15_ready{};
    uint32_t family{},timestamp_bits{};
    VkCommandPool pool{};
    VkCommandBuffer command{};
    VkRenderPass pass{},shadow_pass{},bloom_clear_pass{},post_pass{};
    VkFramebuffer framebuffer{},shadow_framebuffer{},shadow_near_framebuffer{},bloom_fb_a{},bloom_fb_b{},bloom_fb_c{},post_framebuffer{};
    Image shadow_near_img{}; // Owned by images, appended after fixed indices 0..6.
    VkDescriptorSetLayout descriptors{},bloom_descriptors{},post_descriptors{},ps4_post_descriptors{};
    VkDescriptorPool descriptor_pool{},ps4_post_pool{};
    VkPipelineLayout layout{},bloom_layout{},post_layout{},ps4_post_layout{};
    VkPipeline pipeline{},shadow_pipeline{},bloom_pipeline{},post_pipeline{},ps4_post_pipeline{};
    VkImageView ps4_dof_coc_view{};
    VkRenderPass ps4_gamma_pass{}, ps4_fxaa_pass{};
    VkImageView ps4_gamma_sample_view{};
    Ps4PostStage ps4_gamma{}, ps4_luma{}, ps4_fxaa{}, ps4_fog_noise{}, ps4_fog{};
    VkSampler sampler{},shadow_sampler{},clamp_sampler{},ps4_fog_depth_sampler{};
    Image tonemap_target{}; // Owned by images, appended after the existing fixed indices.
    VkRenderPass fxaa_pass{};
    VkFramebuffer fxaa_framebuffer{};
    VkPipeline fxaa_pipeline{};
    VkQueryPool queries{};
    VkFence fence{};
    VkRenderPass particles_pass{};
    VkFramebuffer particles_framebuffer{};
    VkDescriptorSetLayout particles_descriptors{};
    VkPipelineLayout particles_layout{};
    VkPipeline particles_pipeline{};
    VkRenderPass godrays_pass{};
    VkFramebuffer godrays_framebuffer{};
    VkDescriptorSetLayout godrays_descriptors{};
    VkPipelineLayout godrays_layout{};
    VkPipeline godrays_pipeline{};
    Image godrays_half{}; // Owned by images.
    VkRenderPass godrays_resolve_pass{};
    VkFramebuffer godrays_resolve_framebuffer{};
    VkDescriptorSetLayout godrays_resolve_descriptors{};
    VkPipelineLayout godrays_resolve_layout{};
    VkPipeline godrays_resolve_pipeline{};
    Image ssao_target{},ssao_blur_target{};
    Image gbuffer_normal{},gbuffer_diff_shadow{};
    VkImageView ssao_blur_view_rrrr{};
    VkDescriptorSetLayout ps4_opaque_vs_ds_layout{};
    VkDescriptorPool ps4_opaque_pool{};
    std::vector<VkDescriptorSetLayout> ps4_opaque_ds_layouts;
    std::vector<VkPipelineLayout> ps4_opaque_layouts;
    std::vector<VkPipeline> ps4_opaque_pipelines;
    VkRenderPass zprepass_pass{},ssao_pass{};
    VkFramebuffer zprepass_framebuffer{},ssao_framebuffer{},ssao_blur_framebuffer{};
    VkDescriptorSetLayout ssao_descriptors{},ssao_blur_descriptors{};
    VkPipelineLayout ssao_layout{},ssao_blur_layout{};
    VkPipeline zprepass_pipeline{},ssao_pipeline{},ssao_blur_pipeline{};
    Image dof_a{},dof_b{};
    VkFramebuffer dof_fb_a{},dof_fb_b{};
    VkDescriptorSetLayout dof_descriptors{};
    VkPipelineLayout dof_layout{};
    VkPipeline dof_pipeline{};
    std::vector<Buffer> buffers;
    std::vector<Image> images;
    std::vector<VkShaderModule> modules;
    size_t uploaded_mips{0};
    ~Renderer() {
        if(device) {
            vkDeviceWaitIdle(device);
            for(auto p : ps4_opaque_pipelines) if(p) vkDestroyPipeline(device,p,nullptr);
            for(auto pl : ps4_opaque_layouts) if(pl) vkDestroyPipelineLayout(device,pl,nullptr);
            if(ps4_opaque_pool) vkDestroyDescriptorPool(device,ps4_opaque_pool,nullptr);
            if(ps4_opaque_vs_ds_layout) vkDestroyDescriptorSetLayout(device,ps4_opaque_vs_ds_layout,nullptr);
            for(auto dl : ps4_opaque_ds_layouts) if(dl) vkDestroyDescriptorSetLayout(device,dl,nullptr);
            if(ssao_blur_view_rrrr) vkDestroyImageView(device,ssao_blur_view_rrrr,nullptr);
            if(dof_pipeline) vkDestroyPipeline(device,dof_pipeline,nullptr);
            if(dof_layout) vkDestroyPipelineLayout(device,dof_layout,nullptr);
            if(dof_fb_b) vkDestroyFramebuffer(device,dof_fb_b,nullptr);
            if(dof_fb_a) vkDestroyFramebuffer(device,dof_fb_a,nullptr);
            if(dof_descriptors) vkDestroyDescriptorSetLayout(device,dof_descriptors,nullptr);
            if(ssao_blur_pipeline) vkDestroyPipeline(device,ssao_blur_pipeline,nullptr);
            if(ssao_pipeline) vkDestroyPipeline(device,ssao_pipeline,nullptr);
            if(zprepass_pipeline) vkDestroyPipeline(device,zprepass_pipeline,nullptr);
            if(ssao_blur_layout) vkDestroyPipelineLayout(device,ssao_blur_layout,nullptr);
            if(ssao_layout) vkDestroyPipelineLayout(device,ssao_layout,nullptr);
            if(ssao_blur_framebuffer) vkDestroyFramebuffer(device,ssao_blur_framebuffer,nullptr);
            if(ssao_framebuffer) vkDestroyFramebuffer(device,ssao_framebuffer,nullptr);
            if(zprepass_framebuffer) vkDestroyFramebuffer(device,zprepass_framebuffer,nullptr);
            if(ssao_pass) vkDestroyRenderPass(device,ssao_pass,nullptr);
            if(zprepass_pass) vkDestroyRenderPass(device,zprepass_pass,nullptr);
            if(ssao_blur_descriptors) vkDestroyDescriptorSetLayout(device,ssao_blur_descriptors,nullptr);
            if(ssao_descriptors) vkDestroyDescriptorSetLayout(device,ssao_descriptors,nullptr);
            if(particles_pipeline) vkDestroyPipeline(device,particles_pipeline,nullptr);
            if(particles_layout) vkDestroyPipelineLayout(device,particles_layout,nullptr);
            if(particles_framebuffer) vkDestroyFramebuffer(device,particles_framebuffer,nullptr);
            if(particles_pass) vkDestroyRenderPass(device,particles_pass,nullptr);
            if(particles_descriptors) vkDestroyDescriptorSetLayout(device,particles_descriptors,nullptr);
            if(godrays_resolve_pipeline) vkDestroyPipeline(device,godrays_resolve_pipeline,nullptr);
            if(godrays_resolve_layout) vkDestroyPipelineLayout(device,godrays_resolve_layout,nullptr);
            if(godrays_resolve_framebuffer) vkDestroyFramebuffer(device,godrays_resolve_framebuffer,nullptr);
            if(godrays_pipeline) vkDestroyPipeline(device,godrays_pipeline,nullptr);
            if(godrays_layout) vkDestroyPipelineLayout(device,godrays_layout,nullptr);
            if(godrays_framebuffer) vkDestroyFramebuffer(device,godrays_framebuffer,nullptr);
            if(godrays_pass) vkDestroyRenderPass(device,godrays_pass,nullptr);
            if(fence) vkDestroyFence(device,fence,nullptr);
            if(pool) vkDestroyCommandPool(device,pool,nullptr);
            if(queries) vkDestroyQueryPool(device,queries,nullptr);
            if(fxaa_pipeline) vkDestroyPipeline(device,fxaa_pipeline,nullptr);
            if(fxaa_framebuffer) vkDestroyFramebuffer(device,fxaa_framebuffer,nullptr);
            if(fxaa_pass) vkDestroyRenderPass(device,fxaa_pass,nullptr);
            for (const auto* stage : {&ps4_gamma, &ps4_luma, &ps4_fxaa, &ps4_fog_noise, &ps4_fog}) {
                if (stage->pipeline) vkDestroyPipeline(device, stage->pipeline, nullptr);
                if (stage->layout) vkDestroyPipelineLayout(device, stage->layout, nullptr);
                if (stage->pool) vkDestroyDescriptorPool(device, stage->pool, nullptr);
                if (stage->descriptors) vkDestroyDescriptorSetLayout(device, stage->descriptors, nullptr);
                if (stage->framebuffer) vkDestroyFramebuffer(device, stage->framebuffer, nullptr);
            }
            if(godrays_resolve_pass) vkDestroyRenderPass(device,godrays_resolve_pass,nullptr);
            if(ps4_fog_depth_sampler) vkDestroySampler(device,ps4_fog_depth_sampler,nullptr);
            if (ps4_fxaa_pass) vkDestroyRenderPass(device, ps4_fxaa_pass, nullptr);
            if (ps4_gamma_pass) vkDestroyRenderPass(device, ps4_gamma_pass, nullptr);
            if (ps4_gamma_sample_view) vkDestroyImageView(device, ps4_gamma_sample_view, nullptr);
            if(ps4_post_pipeline) vkDestroyPipeline(device,ps4_post_pipeline,nullptr);
            if(post_pipeline) vkDestroyPipeline(device,post_pipeline,nullptr);
            if(bloom_pipeline) vkDestroyPipeline(device,bloom_pipeline,nullptr);
            if(shadow_pipeline) vkDestroyPipeline(device,shadow_pipeline,nullptr);
            if(pipeline) vkDestroyPipeline(device,pipeline,nullptr);
            if(ps4_post_layout) vkDestroyPipelineLayout(device,ps4_post_layout,nullptr);
            if(post_layout) vkDestroyPipelineLayout(device,post_layout,nullptr);
            if(bloom_layout) vkDestroyPipelineLayout(device,bloom_layout,nullptr);
            if(layout) vkDestroyPipelineLayout(device,layout,nullptr);
            if(post_framebuffer) vkDestroyFramebuffer(device,post_framebuffer,nullptr);
            if(bloom_fb_c) vkDestroyFramebuffer(device,bloom_fb_c,nullptr);
            if(bloom_fb_b) vkDestroyFramebuffer(device,bloom_fb_b,nullptr);
            if(bloom_fb_a) vkDestroyFramebuffer(device,bloom_fb_a,nullptr);
            if(shadow_near_framebuffer) vkDestroyFramebuffer(device,shadow_near_framebuffer,nullptr);
            if(shadow_framebuffer) vkDestroyFramebuffer(device,shadow_framebuffer,nullptr);
            if(framebuffer) vkDestroyFramebuffer(device,framebuffer,nullptr);
            if(post_pass) vkDestroyRenderPass(device,post_pass,nullptr);
            if(bloom_clear_pass) vkDestroyRenderPass(device,bloom_clear_pass,nullptr);
            if(shadow_pass) vkDestroyRenderPass(device,shadow_pass,nullptr);
            if(pass) vkDestroyRenderPass(device,pass,nullptr);
            if(ps4_post_pool) vkDestroyDescriptorPool(device,ps4_post_pool,nullptr);
            if(ps4_dof_coc_view) vkDestroyImageView(device,ps4_dof_coc_view,nullptr);
            if(descriptor_pool) vkDestroyDescriptorPool(device,descriptor_pool,nullptr);
            if(godrays_resolve_descriptors) vkDestroyDescriptorSetLayout(device,godrays_resolve_descriptors,nullptr);
            if(godrays_descriptors) vkDestroyDescriptorSetLayout(device,godrays_descriptors,nullptr);
            if(ps4_post_descriptors) vkDestroyDescriptorSetLayout(device,ps4_post_descriptors,nullptr);
            if(post_descriptors) vkDestroyDescriptorSetLayout(device,post_descriptors,nullptr);
            if(bloom_descriptors) vkDestroyDescriptorSetLayout(device,bloom_descriptors,nullptr);
            if(descriptors) vkDestroyDescriptorSetLayout(device,descriptors,nullptr);
            if(clamp_sampler) vkDestroySampler(device,clamp_sampler,nullptr);
            if(shadow_sampler) vkDestroySampler(device,shadow_sampler,nullptr);
            if(sampler) vkDestroySampler(device,sampler,nullptr);
            for(auto m : modules) vkDestroyShaderModule(device,m,nullptr);
            for(auto i : images) {
                if(i.view) vkDestroyImageView(device,i.view,nullptr);
                if(i.handle) vkDestroyImage(device,i.handle,nullptr);
                if(i.memory) vkFreeMemory(device,i.memory,nullptr);
            }
            for(auto b : buffers) {
                if(b.mapped && b.memory) vkUnmapMemory(device,b.memory);
                if(b.handle) vkDestroyBuffer(device,b.handle,nullptr);
                if(b.memory) vkFreeMemory(device,b.memory,nullptr);
            }
            if(m_owns_device) vkDestroyDevice(device,nullptr);
        }
        if(instance && m_owns_device) vkDestroyInstance(instance,nullptr);
    }
    uint32_t memory_type(uint32_t mask,VkMemoryPropertyFlags flags) {
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(physical,&memory);
        for(uint32_t i=0;i<memory.memoryTypeCount;++i)
            if((mask&(1u<<i)) && (memory.memoryTypes[i].propertyFlags&flags)==flags) return i;
        throw std::runtime_error("no compatible memory type");
    }
    Buffer buffer(VkDeviceSize size,VkBufferUsageFlags usage,const void *data=nullptr) {
        // Register ownership before any fallible operation, including allocation.
        auto &b=buffers.emplace_back();b.size=size;
        auto ci=info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
        ci.size=size;ci.usage=usage;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device,&ci,nullptr,&b.handle),"create buffer");
        VkMemoryRequirements requirements{};vkGetBufferMemoryRequirements(device,b.handle,&requirements);
        auto ai=info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        ai.allocationSize=requirements.size;
        ai.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check(vkAllocateMemory(device,&ai,nullptr,&b.memory),"allocate buffer");
        check(vkBindBufferMemory(device,b.handle,b.memory,0),"bind buffer");
        if(data) {
            void *mapped=nullptr;check(vkMapMemory(device,b.memory,0,size,0,&mapped),"map upload");
            std::memcpy(mapped,data,static_cast<size_t>(size));vkUnmapMemory(device,b.memory);
        }
        return b;
    }
    Buffer mapped_buffer(VkDeviceSize size,VkBufferUsageFlags usage,const void *data=nullptr) {
        auto &b=buffers.emplace_back();b.size=size;
        auto ci=info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
        ci.size=size;ci.usage=usage;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device,&ci,nullptr,&b.handle),"create mapped buffer");
        VkMemoryRequirements requirements{};vkGetBufferMemoryRequirements(device,b.handle,&requirements);
        auto ai=info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        ai.allocationSize=requirements.size;
        ai.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check(vkAllocateMemory(device,&ai,nullptr,&b.memory),"allocate mapped buffer");
        check(vkBindBufferMemory(device,b.handle,b.memory,0),"bind mapped buffer");
        check(vkMapMemory(device,b.memory,0,size,0,&b.mapped),"map persistent buffer");
        if(data) std::memcpy(b.mapped,data,static_cast<size_t>(size));
        return b;
    }
    Buffer device_buffer(VkDeviceSize size,VkBufferUsageFlags usage,const void *data) {
        const auto staging=buffer(size,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,data);
        auto &b=buffers.emplace_back();b.size=size;
        auto ci=info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
        ci.size=size;ci.usage=usage|VK_BUFFER_USAGE_TRANSFER_DST_BIT;ci.sharingMode=VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device,&ci,nullptr,&b.handle),"create device buffer");
        VkMemoryRequirements requirements{};vkGetBufferMemoryRequirements(device,b.handle,&requirements);
        auto ai=info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        ai.allocationSize=requirements.size;
        ai.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&ai,nullptr,&b.memory),"allocate device buffer");
        check(vkBindBufferMemory(device,b.handle,b.memory,0),"bind device buffer");
        const VkBufferCopy region{0,0,size};
        vkCmdCopyBuffer(command,staging.handle,b.handle,1,&region);
        return b;
    }
    Image image(uint32_t w,uint32_t h,VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect,
        uint32_t mip_levels=1,VkImageCreateFlags flags=0) {
        auto &i=images.emplace_back();
        auto ci=info<VkImageCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
        ci.imageType=VK_IMAGE_TYPE_2D;ci.format=format;ci.extent={w,h,1};ci.mipLevels=mip_levels;ci.arrayLayers=1;
        ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;ci.usage=usage;ci.flags=flags;
        check(vkCreateImage(device,&ci,nullptr,&i.handle),"create image");
        VkMemoryRequirements requirements{};vkGetImageMemoryRequirements(device,i.handle,&requirements);
        auto ai=info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        ai.allocationSize=requirements.size;ai.memoryTypeIndex=memory_type(requirements.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&ai,nullptr,&i.memory),"allocate image");
        check(vkBindImageMemory(device,i.handle,i.memory,0),"bind image");
        const VkImageUsageFlags view_usage=
            VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|
            VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT|VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
        if(usage & view_usage) {
            auto vi=info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
            vi.image=i.handle;vi.viewType=VK_IMAGE_VIEW_TYPE_2D;vi.format=format;vi.subresourceRange={aspect,0,mip_levels,0,1};
            check(vkCreateImageView(device,&vi,nullptr,&i.view),"create image view");
        }
        return i;
    }
    VkShaderModule ps4_post_module(std::span<const uint32_t> words) {
        auto sm = info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
        sm.codeSize = words.size_bytes();
        sm.pCode = words.data();
        modules.push_back(VK_NULL_HANDLE);
        check(vkCreateShaderModule(device, &sm, nullptr, &modules.back()), "create PS4 post module");
        return modules.back();
    }

    void create_ps4_post_pipeline(VkShaderModule ps4_vs, VkShaderModule ps4_fs,
        VkPipelineLayout pipeline_layout, VkRenderPass render_pass, VkPipeline& result,
        VkColorComponentFlags write_mask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                           VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
        bool premultiplied_blend = false, VkExtent2D extent = {width, height}) {
        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = ps4_vs; stages[0].pName = "main";
        stages[1] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = ps4_fs; stages[1].pName = "main";
        auto empty_vi = info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
        auto ia = info<VkPipelineInputAssemblyStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        const VkViewport vp_rect{0, 0, float(extent.width), float(extent.height), 0.f, 1.f};
        const VkRect2D sc_rect{{0, 0}, extent};
        auto vp = info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        vp.viewportCount = 1; vp.pViewports = &vp_rect; vp.scissorCount = 1; vp.pScissors = &sc_rect;
        auto rs = info<VkPipelineRasterizationStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
        rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.f;
        auto ms = info<VkPipelineMultisampleStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        auto ds = info<VkPipelineDepthStencilStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = write_mask;
        if (premultiplied_blend) {
            cba.blendEnable = VK_TRUE;
            cba.srcColorBlendFactor = cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            cba.dstColorBlendFactor = cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            cba.colorBlendOp = cba.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        auto cb = info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
        cb.attachmentCount = 1; cb.pAttachments = &cba;
        auto gp = info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        gp.stageCount = 2; gp.pStages = stages.data(); gp.pVertexInputState = &empty_vi; gp.pInputAssemblyState = &ia;
        gp.pViewportState = &vp; gp.pRasterizationState = &rs; gp.pMultisampleState = &ms;
        gp.pDepthStencilState = &ds; gp.pColorBlendState = &cb; gp.layout = pipeline_layout; gp.renderPass = render_pass;
        check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &gp, nullptr, &result), "create PS4 post pipeline");
    }

    void create_ps4_post_stage(Ps4PostStage& stage, VkRenderPass render_pass, VkImageView target_view,
        VkShaderModule vertex, const Ps4RecompiledShader& pixel,
        std::span<const VkImageView> inputs, const Buffer* constants = nullptr,
        VkColorComponentFlags write_mask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                           VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
        VkSampler first_sampler = VK_NULL_HANDLE, bool premultiplied_blend = false,
        VkExtent2D extent = {width, height}, VkSampler second_sampler = VK_NULL_HANDLE) {
        auto fb = info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        fb.renderPass = render_pass;
        fb.attachmentCount = 1;
        fb.pAttachments = &target_view;
        fb.width = extent.width;
        fb.height = extent.height;
        fb.layers = 1;
        check(vkCreateFramebuffer(device, &fb, nullptr, &stage.framebuffer), "create PS4 post framebuffer");

        std::array<VkDescriptorPoolSize, 3> sizes{{
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, static_cast<uint32_t>(inputs.size())},
            {VK_DESCRIPTOR_TYPE_SAMPLER, pixel.num_samplers},
            {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1},
        }};
        auto pool_info = info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
        pool_info.maxSets = 1;
        pool_info.poolSizeCount = constants ? 3 : 2;
        pool_info.pPoolSizes = sizes.data();
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &stage.pool), "create PS4 post pool");

        std::array<VkDescriptorSetLayoutBinding, 5> bindings{};
        std::array<VkWriteDescriptorSet, 5> writes{};
        std::array<VkDescriptorImageInfo, 4> images_info{};
        VkDescriptorBufferInfo buffer_info{};
        uint32_t count = 0;
        auto add_binding = [&](VkDescriptorType type) -> VkWriteDescriptorSet& {
            const uint32_t binding = count++;
            bindings[binding] = {binding, type, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
            auto& write = writes[binding];
            write = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            write.dstBinding = binding;
            write.descriptorCount = 1;
            write.descriptorType = type;
            return write;
        };
        if (constants) {
            buffer_info = {constants->handle, 0, constants->size};
            add_binding(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER).pBufferInfo = &buffer_info;
        }
        for (size_t i = 0; i < inputs.size(); ++i) {
            images_info[i] = {VK_NULL_HANDLE, inputs[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            add_binding(VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE).pImageInfo = &images_info[i];
        }
        const VkDescriptorImageInfo first_sampler_info{first_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        if (first_sampler) add_binding(VK_DESCRIPTOR_TYPE_SAMPLER).pImageInfo = &first_sampler_info;
        const VkDescriptorImageInfo sampler_info{second_sampler ? second_sampler : clamp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        add_binding(VK_DESCRIPTOR_TYPE_SAMPLER).pImageInfo = &sampler_info;

        auto dsl = info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        dsl.bindingCount = count;
        dsl.pBindings = bindings.data();
        check(vkCreateDescriptorSetLayout(device, &dsl, nullptr, &stage.descriptors), "create PS4 post descriptors");
        auto allocate = info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
        allocate.descriptorPool = stage.pool;
        allocate.descriptorSetCount = 1;
        allocate.pSetLayouts = &stage.descriptors;
        check(vkAllocateDescriptorSets(device, &allocate, &stage.set), "allocate PS4 post descriptors");
        for (uint32_t i = 0; i < count; ++i) writes[i].dstSet = stage.set;
        vkUpdateDescriptorSets(device, count, writes.data(), 0, nullptr);

        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
        auto pl = info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        pl.setLayoutCount = 1;
        pl.pSetLayouts = &stage.descriptors;
        pl.pushConstantRangeCount = 1;
        pl.pPushConstantRanges = &push;
        check(vkCreatePipelineLayout(device, &pl, nullptr, &stage.layout), "create PS4 post layout");
        create_ps4_post_pipeline(vertex, ps4_post_module(pixel.spirv), stage.layout, render_pass, stage.pipeline,
            write_mask, premultiplied_blend, extent);
    }

    void transition(VkImage image,VkImageLayout before,VkImageLayout after,
        VkAccessFlags src,VkAccessFlags dst,VkPipelineStageFlags src_stage,VkPipelineStageFlags dst_stage,uint32_t mip_levels=1,
        VkImageAspectFlags aspect=VK_IMAGE_ASPECT_COLOR_BIT,uint32_t layer_count=1) {
        auto barrier=info<VkImageMemoryBarrier>(VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER);
        barrier.srcAccessMask=src;barrier.dstAccessMask=dst;barrier.oldLayout=before;barrier.newLayout=after;
        barrier.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;barrier.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
        barrier.image=image;barrier.subresourceRange={aspect,0,mip_levels,0,layer_count};
        vkCmdPipelineBarrier(command,src_stage,dst_stage,0,0,nullptr,0,nullptr,1,&barrier);
    }
    Image texture(const U2NativeTexturePixels &pixels,const std::vector<U2NativeTexturePixels> &mips,uint32_t fallback,bool color) {
        U2NativeTexturePixels single;
        const U2NativeTexturePixels *levels=mips.data();
        const uint32_t mip_levels=mips.empty() ? 1 : static_cast<uint32_t>(mips.size());
        if(mips.empty()) {
            if(preview_texture_valid(pixels)) levels=&pixels;
            else { single.width=single.height=1;single.srgb=true;single.rgba={fallback};levels=&single; }
        }
        const uint32_t w=levels[0].width,h=levels[0].height;
        const bool srgb=color && levels[0].srgb;
        auto result=image(w,h,srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,mip_levels);
        std::vector<uint32_t> upload;
        std::vector<VkBufferImageCopy> copies;
        for(uint32_t mip=0;mip<mip_levels;++mip) {
            const auto &level=levels[mip];
            VkBufferImageCopy copy{};copy.bufferOffset=upload.size()*sizeof(uint32_t);
            copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,mip,0,1};copy.imageExtent={level.width,level.height,1};
            copies.push_back(copy);
            upload.insert(upload.end(),level.rgba.begin(),level.rgba.end());
        }
        const auto staging=buffer(upload.size()*sizeof(uint32_t),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,upload.data());
        transition(result.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,0,VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,mip_levels);
        vkCmdCopyBufferToImage(command,staging.handle,result.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,mip_levels,copies.data());
        transition(result.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,mip_levels);
        uploaded_mips+=mip_levels;
        return result;
    }
    Image cubemap(const std::vector<uint8_t> &dds_bytes,uint32_t &out_max_lod,bool &out_loaded) {
        out_loaded=false;
        out_max_lod=0.f ? 0 : 0;
        uint32_t w=1,h=1,mips=1;
        std::vector<uint8_t> upload;
        std::vector<VkBufferImageCopy> copies;
        const auto read_u32=[&](size_t off) {
            uint32_t v=0;std::memcpy(&v,dds_bytes.data()+off,4);return v;
        };
        if(dds_bytes.size()>=128 && std::memcmp(dds_bytes.data(),"DDS ",4)==0 &&
           read_u32(4)==124 && read_u32(88)==32 && (read_u32(112)&0xfe00u)==0xfe00u) {
            const uint32_t dh=read_u32(12),dw=read_u32(16),dm=std::max(1u,read_u32(28));
            size_t face_bytes=0;
            for(uint32_t m=0;m<dm;++m) face_bytes+=size_t(std::max(1u,dw>>m))*size_t(std::max(1u,dh>>m))*4u;
            if(dw>=1 && dh>=1 && dds_bytes.size()>=128+6*face_bytes) {
                w=dw;h=dh;mips=dm;out_loaded=true;
                upload.assign(dds_bytes.begin()+128,dds_bytes.begin()+128+6*face_bytes);
                for(uint32_t f=0;f<6;++f) {
                    size_t foff=f*face_bytes;
                    for(uint32_t m=0;m<mips;++m) {
                        const uint32_t mw=std::max(1u,w>>m),mh=std::max(1u,h>>m);
                        VkBufferImageCopy c{};c.bufferOffset=foff;
                        c.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,m,f,1};
                        c.imageExtent={mw,mh,1};
                        copies.push_back(c);
                        foff+=size_t(mw)*size_t(mh)*4u;
                    }
                }
            }
        }
        if(!out_loaded) {
            upload.assign(6*4,0);
            for(uint32_t f=0;f<6;++f) {
                VkBufferImageCopy c{};c.bufferOffset=f*4;
                c.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,f,1};c.imageExtent={1,1,1};
                copies.push_back(c);
            }
        }
        out_max_lod=mips>1 ? mips-1 : 0;
        auto &i=images.emplace_back();
        auto ci=info<VkImageCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
        ci.flags=VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        ci.imageType=VK_IMAGE_TYPE_2D;ci.format=VK_FORMAT_B8G8R8A8_UNORM;
        ci.extent={w,h,1};ci.mipLevels=mips;ci.arrayLayers=6;
        ci.samples=VK_SAMPLE_COUNT_1_BIT;ci.tiling=VK_IMAGE_TILING_OPTIMAL;
        ci.usage=VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT;
        check(vkCreateImage(device,&ci,nullptr,&i.handle),"create cubemap image");
        VkMemoryRequirements req{};vkGetImageMemoryRequirements(device,i.handle,&req);
        auto ai=info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
        ai.allocationSize=req.size;ai.memoryTypeIndex=memory_type(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device,&ai,nullptr,&i.memory),"allocate cubemap image");
        check(vkBindImageMemory(device,i.handle,i.memory,0),"bind cubemap image");
        auto vi=info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
        vi.image=i.handle;vi.viewType=VK_IMAGE_VIEW_TYPE_CUBE;vi.format=VK_FORMAT_B8G8R8A8_UNORM;
        vi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,mips,0,6};
        check(vkCreateImageView(device,&vi,nullptr,&i.view),"create cubemap view");
        const auto staging=buffer(upload.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,upload.data());
        transition(i.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,mips,VK_IMAGE_ASPECT_COLOR_BIT,6);
        vkCmdCopyBufferToImage(command,staging.handle,i.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            static_cast<uint32_t>(copies.size()),copies.data());
        transition(i.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,mips,VK_IMAGE_ASPECT_COLOR_BIT,6);
        return i;
    }
    void init(const VulkanExternalDevice *external) {
        const char* probe_env = std::getenv("BB_NATIVE_VULKAN_BARYCENTRIC_PROBE");
        const char* adr7_env = std::getenv("BB_ADR007_RECOMPILE");
        const char* adr7_tm_env = std::getenv("BB_ADR007_TONEMAP");
        const bool run_barycentric_probe = !external && probe_env && std::strcmp(probe_env, "1") == 0;
        const bool want_ps4_spirv15 = !external && (run_barycentric_probe ||
            (adr7_env && std::strcmp(adr7_env, "1") == 0) ||
            (adr7_tm_env && std::strcmp(adr7_tm_env, "1") == 0));
        uint32_t api_version = VK_API_VERSION_1_0;
        if (want_ps4_spirv15) {
            const auto enumerate_version = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
                vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
            uint32_t loader_version = VK_API_VERSION_1_0;
            if (enumerate_version && enumerate_version(&loader_version) == VK_SUCCESS) {
                if (loader_version >= VK_API_VERSION_1_2) api_version = VK_API_VERSION_1_2;
                else if (loader_version >= VK_API_VERSION_1_1) api_version = VK_API_VERSION_1_1;
            }
        }
        if(external) {
            m_owns_device=false;
            barycentric_probe_enabled=external->fragment_shader_barycentric;
            ps4_spirv15_ready=external->fragment_shader_barycentric;
            instance=external->instance;physical=external->physical_device;device=external->device;
            family=external->graphics_queue_family;
            uint32_t count=0;vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,nullptr);
            std::vector<VkQueueFamilyProperties> families(count);
            vkGetPhysicalDeviceQueueFamilyProperties(physical,&count,families.data());
            if(family>=count || !families[family].queueCount || !(families[family].queueFlags&VK_QUEUE_GRAPHICS_BIT))
                throw std::runtime_error("invalid external graphics queue family");
            timestamp_bits=families[family].timestampValidBits;
            VkFormatProperties depth{};vkGetPhysicalDeviceFormatProperties(physical,VK_FORMAT_D32_SFLOAT,&depth);
            if(!(depth.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))
                throw std::runtime_error("external device lacks D32 depth");
        } else {
        auto app=info<VkApplicationInfo>(VK_STRUCTURE_TYPE_APPLICATION_INFO);
        app.pApplicationName="Uncharted native temple viewer";app.apiVersion=api_version;
        auto ic=info<VkInstanceCreateInfo>(VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO);ic.pApplicationInfo=&app;
        check(vkCreateInstance(&ic,nullptr,&instance),"create instance");
        uint32_t count=0;check(vkEnumeratePhysicalDevices(instance,&count,nullptr),"enumerate devices");
        std::vector<VkPhysicalDevice> devices(count);check(vkEnumeratePhysicalDevices(instance,&count,devices.data()),"enumerate devices");
        for(auto candidate : devices) {
            uint32_t n=0;vkGetPhysicalDeviceQueueFamilyProperties(candidate,&n,nullptr);
            std::vector<VkQueueFamilyProperties> families(n);vkGetPhysicalDeviceQueueFamilyProperties(candidate,&n,families.data());
            VkFormatProperties depth{};vkGetPhysicalDeviceFormatProperties(candidate,VK_FORMAT_D32_SFLOAT,&depth);
            if(!(depth.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT)) continue;
            for(uint32_t i=0;i<n;++i) if(families[i].queueCount && (families[i].queueFlags&VK_QUEUE_GRAPHICS_BIT)) {
                physical=candidate;family=i;timestamp_bits=families[i].timestampValidBits;break;
            }
            if(physical) break;
        }
        if(!physical) throw std::runtime_error("no graphics device with D32 depth");
        }
        vkGetPhysicalDeviceProperties(physical,&properties);
        if(properties.limits.maxVertexInputAttributes<13 || properties.limits.maxPushConstantsSize<sizeof(Push))
            throw std::runtime_error("insufficient vertex/push limits");
        if(m_owns_device) {
        const float priority=1;
        auto qc=info<VkDeviceQueueCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO);
        qc.queueFamilyIndex=family;qc.queueCount=1;qc.pQueuePriorities=&priority;
        auto dc=info<VkDeviceCreateInfo>(VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO);dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&qc;
        auto barycentric = info<VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR>(
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR);
        auto v11 = info<VkPhysicalDeviceVulkan11Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
        auto v12 = info<VkPhysicalDeviceVulkan12Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        auto features2 = info<VkPhysicalDeviceFeatures2>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
        auto enable_v11 = info<VkPhysicalDeviceVulkan11Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES);
        auto enable_v12 = info<VkPhysicalDeviceVulkan12Features>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES);
        auto enable_barycentric = info<VkPhysicalDeviceFragmentShaderBarycentricFeaturesKHR>(
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADER_BARYCENTRIC_FEATURES_KHR);
        auto enable_features2 = info<VkPhysicalDeviceFeatures2>(VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2);
        const char* extension_name = VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME;
        if (want_ps4_spirv15 && api_version >= VK_API_VERSION_1_1 &&
            properties.apiVersion >= VK_API_VERSION_1_1) {
            uint32_t extension_count = 0;
            check(vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, nullptr),
                  "enumerate device extensions");
            std::vector<VkExtensionProperties> extensions(extension_count);
            check(vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, extensions.data()),
                  "read device extensions");
            const auto get_features = reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(
                vkGetInstanceProcAddr(instance, "vkGetPhysicalDeviceFeatures2"));
            for (const auto& extension : extensions) {
                if (get_features && std::strcmp(extension.extensionName, extension_name) == 0) {
                    features2.pNext = &barycentric;
                    if (api_version >= VK_API_VERSION_1_2 && properties.apiVersion >= VK_API_VERSION_1_2) {
                        barycentric.pNext = &v12;
                        v12.pNext = &v11;
                    }
                    get_features(physical, &features2);
                    break;
                }
            }
        }
        const bool spirv15_ok = api_version >= VK_API_VERSION_1_2 && properties.apiVersion >= VK_API_VERSION_1_2 &&
            barycentric.fragmentShaderBarycentric &&
            features2.features.sampleRateShading && features2.features.shaderImageGatherExtended &&
            features2.features.shaderInt64 && features2.features.shaderInt16 &&
            v11.storageBuffer16BitAccess && v12.storageBuffer8BitAccess && v12.shaderInt8;
        if (spirv15_ok) {
            enable_v11.storageBuffer16BitAccess = VK_TRUE;
            enable_v12.storageBuffer8BitAccess = VK_TRUE;
            enable_v12.shaderInt8 = VK_TRUE;
            enable_v12.pNext = &enable_v11;
            enable_barycentric.fragmentShaderBarycentric = VK_TRUE;
            enable_barycentric.pNext = &enable_v12;
            enable_features2.features.sampleRateShading = VK_TRUE;
            enable_features2.features.shaderImageGatherExtended = VK_TRUE;
            enable_features2.features.shaderInt64 = VK_TRUE;
            enable_features2.features.shaderInt16 = VK_TRUE;
            enable_features2.pNext = &enable_barycentric;
            dc.pNext = &enable_features2;
            dc.enabledExtensionCount = 1;
            dc.ppEnabledExtensionNames = &extension_name;
            barycentric_probe_enabled = run_barycentric_probe;
            ps4_spirv15_ready = true;
        } else if (barycentric.fragmentShaderBarycentric && run_barycentric_probe) {
            enable_barycentric.fragmentShaderBarycentric = VK_TRUE;
            dc.pNext = &enable_barycentric;
            dc.enabledExtensionCount = 1;
            dc.ppEnabledExtensionNames = &extension_name;
            barycentric_probe_enabled = true;
        } else if (run_barycentric_probe) {
            std::printf("[U2 Native Vulkan] barycentric probe unavailable on selected device\n");
        }
        check(vkCreateDevice(physical,&dc,nullptr,&device),"create device");
        }
        vkGetDeviceQueue(device,family,0,&queue);
        auto pc=info<VkCommandPoolCreateInfo>(VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO);pc.queueFamilyIndex=family;pc.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        check(vkCreateCommandPool(device,&pc,nullptr,&pool),"create command pool");
        auto ca=info<VkCommandBufferAllocateInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO);
        ca.commandPool=pool;ca.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ca.commandBufferCount=1;
        check(vkAllocateCommandBuffers(device,&ca,&command),"allocate commands");
        auto begin=info<VkCommandBufferBeginInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO);begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(command,&begin),"begin commands");
        if(timestamp_bits) {
            auto q=info<VkQueryPoolCreateInfo>(VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO);q.queryType=VK_QUERY_TYPE_TIMESTAMP;q.queryCount=2;
            check(vkCreateQueryPool(device,&q,nullptr,&queries),"create timestamps");vkCmdResetQueryPool(command,queries,0,2);
        }
    }
    void create_pipeline() {
        std::array<VkDescriptorSetLayoutBinding,14> bindings{};
        for(uint32_t i=0;i<4;++i) bindings[i]={i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[4]={4,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        for(uint32_t i=5;i<8;++i) bindings[i]={i,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[8]={8,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[9]={9,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[10]={10,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[11]={11,VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[12]={12,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        bindings[13]={13,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        auto ds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        ds.bindingCount=14;ds.pBindings=bindings.data();check(vkCreateDescriptorSetLayout(device,&ds,nullptr,&descriptors),"descriptor layout");
        VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Push)};
        auto pl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        pl.setLayoutCount=1;pl.pSetLayouts=&descriptors;pl.pushConstantRangeCount=1;pl.pPushConstantRanges=&push;
        check(vkCreatePipelineLayout(device,&pl,nullptr,&layout),"pipeline layout");
        auto sc=info<VkSamplerCreateInfo>(VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
        sc.magFilter=VK_FILTER_LINEAR;sc.minFilter=VK_FILTER_LINEAR;sc.mipmapMode=VK_SAMPLER_MIPMAP_MODE_LINEAR;
        sc.addressModeU=sc.addressModeV=sc.addressModeW=VK_SAMPLER_ADDRESS_MODE_REPEAT;sc.minLod=0.0f;sc.maxLod=16.0f;
        check(vkCreateSampler(device,&sc,nullptr,&sampler),"create sampler");
        auto ssc=info<VkSamplerCreateInfo>(VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
        ssc.magFilter=VK_FILTER_LINEAR;ssc.minFilter=VK_FILTER_LINEAR;ssc.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
        ssc.addressModeU=ssc.addressModeV=ssc.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        ssc.borderColor=VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
        check(vkCreateSampler(device,&ssc,nullptr,&shadow_sampler),"create shadow sampler");
        auto csc=info<VkSamplerCreateInfo>(VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
        csc.magFilter=VK_FILTER_LINEAR;csc.minFilter=VK_FILTER_LINEAR;csc.mipmapMode=VK_SAMPLER_MIPMAP_MODE_NEAREST;
        csc.addressModeU=csc.addressModeV=csc.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device,&csc,nullptr,&clamp_sampler),"create clamp sampler");
        std::array<VkAttachmentDescription,2> attachments{};
        attachments[0].format=VK_FORMAT_R16G16B16A16_SFLOAT;attachments[1].format=VK_FORMAT_D32_SFLOAT;
        for(auto &a : attachments) {
            a.samples=VK_SAMPLE_COUNT_1_BIT;a.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;a.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
            a.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;a.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            a.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        }
        attachments[0].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        attachments[1].loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        attachments[1].initialLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        attachments[1].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        VkAttachmentReference color{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription subpass{};subpass.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        subpass.colorAttachmentCount=1;subpass.pColorAttachments=&color;subpass.pDepthStencilAttachment=&depth;
        VkSubpassDependency dependency{};dependency.srcSubpass=0;dependency.dstSubpass=VK_SUBPASS_EXTERNAL;
        dependency.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;dependency.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        dependency.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;dependency.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        auto rp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        rp.attachmentCount=2;rp.pAttachments=attachments.data();rp.subpassCount=1;rp.pSubpasses=&subpass;rp.dependencyCount=1;rp.pDependencies=&dependency;
        check(vkCreateRenderPass(device,&rp,nullptr,&pass),"create render pass");
        // SDL imports the image with sampled + transfer src/dst view usage.
        const auto target=image(width,height,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        const auto z=image(width,height,attachments[1].format,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
        std::array<VkPipelineShaderStageCreateInfo,2> stages{};
        for(size_t i=0;i<2;++i) {
            auto ci=info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
            ci.codeSize=i==0 ? sizeof(vertex_spv) : sizeof(fragment_spv);ci.pCode=i==0 ? vertex_spv : fragment_spv;
            modules.push_back(VK_NULL_HANDLE);check(vkCreateShaderModule(device,&ci,nullptr,&modules.back()),"create shader");
            stages[i]=info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
            stages[i].stage=i==0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;stages[i].module=modules.back();stages[i].pName="main";
        }
        const std::array<VkVertexInputBindingDescription,2> vertex_bindings{{
            {0,sizeof(TempleDynamicVertex),VK_VERTEX_INPUT_RATE_VERTEX},
            {1,sizeof(TempleStaticVertex),VK_VERTEX_INPUT_RATE_VERTEX},
        }};
        std::array<VkVertexInputAttributeDescription,13> attributes{};
        attributes[0]={0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(TempleDynamicVertex,position)};
        attributes[1]={1,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(TempleDynamicVertex,normal)};
        attributes[2]={2,1,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(TempleStaticVertex,tangent)};
        attributes[3]={3,1,VK_FORMAT_R32G32_SFLOAT,offsetof(TempleStaticVertex,uv)};
        for(uint32_t i=0;i<9;++i) attributes[4+i]={4+i,1,VK_FORMAT_R32G32B32A32_SFLOAT,uint32_t(offsetof(TempleStaticVertex,sh)+i*16)};
        auto vertex=info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
        vertex.vertexBindingDescriptionCount=2;vertex.pVertexBindingDescriptions=vertex_bindings.data();vertex.vertexAttributeDescriptionCount=13;vertex.pVertexAttributeDescriptions=attributes.data();
        auto assembly=info<VkPipelineInputAssemblyStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);assembly.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        const VkViewport viewport{0,0,float(width),float(height),0,1};const VkRect2D scissor{{0,0},{width,height}};
        auto vp=info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        vp.viewportCount=1;vp.pViewports=&viewport;vp.scissorCount=1;vp.pScissors=&scissor;
        auto raster=info<VkPipelineRasterizationStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
        raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_COUNTER_CLOCKWISE;raster.lineWidth=1;
        auto ms=info<VkPipelineMultisampleStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
        auto depth_test=info<VkPipelineDepthStencilStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
        depth_test.depthTestEnable=VK_TRUE;depth_test.depthWriteEnable=VK_TRUE;depth_test.depthCompareOp=VK_COMPARE_OP_LESS_OR_EQUAL;
        VkPipelineColorBlendAttachmentState blend{};blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;
        auto cb=info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);cb.attachmentCount=1;cb.pAttachments=&blend;
        auto graphics=info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        graphics.stageCount=2;graphics.pStages=stages.data();graphics.pVertexInputState=&vertex;graphics.pInputAssemblyState=&assembly;
        graphics.pViewportState=&vp;graphics.pRasterizationState=&raster;graphics.pMultisampleState=&ms;graphics.pDepthStencilState=&depth_test;
        graphics.pColorBlendState=&cb;graphics.layout=layout;graphics.renderPass=pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&graphics,nullptr,&pipeline),"create graphics pipeline");
        depth_test.depthCompareOp=VK_COMPARE_OP_LESS;

        VkAttachmentDescription shadow_att{};
        shadow_att.format=VK_FORMAT_D32_SFLOAT;shadow_att.samples=VK_SAMPLE_COUNT_1_BIT;
        shadow_att.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;shadow_att.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        shadow_att.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;shadow_att.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        shadow_att.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;shadow_att.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkAttachmentReference shadow_ref{0,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription shadow_sub{};shadow_sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        shadow_sub.pDepthStencilAttachment=&shadow_ref;
        VkSubpassDependency shadow_dep{};shadow_dep.srcSubpass=0;shadow_dep.dstSubpass=VK_SUBPASS_EXTERNAL;
        shadow_dep.srcStageMask=VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        shadow_dep.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        shadow_dep.srcAccessMask=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        shadow_dep.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        auto srp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        srp.attachmentCount=1;srp.pAttachments=&shadow_att;srp.subpassCount=1;srp.pSubpasses=&shadow_sub;
        srp.dependencyCount=1;srp.pDependencies=&shadow_dep;
        check(vkCreateRenderPass(device,&srp,nullptr,&shadow_pass),"create shadow render pass");
        const auto shadow_img=image(shadow_size,shadow_size,VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
        const auto hdr_target=image(width,height,VK_FORMAT_R16G16B16A16_SFLOAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            VK_IMAGE_ASPECT_COLOR_BIT);
        std::array<VkImageView,2> hdr_views{hdr_target.view,z.view};
        auto hfc=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        hfc.renderPass=pass;hfc.attachmentCount=2;hfc.pAttachments=hdr_views.data();hfc.width=width;hfc.height=height;hfc.layers=1;
        check(vkCreateFramebuffer(device,&hfc,nullptr,&framebuffer),"create hdr framebuffer");
        const auto bloom_a=image(bloom_lod0.width,bloom_lod0.height,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        const auto bloom_b=image(bloom_lod1.width,bloom_lod1.height,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        const auto bloom_c=image(bloom_lod2.width,bloom_lod2.height,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        transition(bloom_c.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            0,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        auto sfc=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        sfc.renderPass=shadow_pass;sfc.attachmentCount=1;sfc.pAttachments=&shadow_img.view;
        sfc.width=shadow_size;sfc.height=shadow_size;sfc.layers=1;
        check(vkCreateFramebuffer(device,&sfc,nullptr,&shadow_framebuffer),"create shadow framebuffer");
        shadow_near_img=image(shadow_size,shadow_size,VK_FORMAT_D32_SFLOAT,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
        auto snfc=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        snfc.renderPass=shadow_pass;snfc.attachmentCount=1;snfc.pAttachments=&shadow_near_img.view;
        snfc.width=shadow_size;snfc.height=shadow_size;snfc.layers=1;
        check(vkCreateFramebuffer(device,&snfc,nullptr,&shadow_near_framebuffer),"create near shadow framebuffer");
        std::array<VkPipelineShaderStageCreateInfo,2> shadow_stages{};
        for(size_t i=0;i<2;++i) {
            auto ci=info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
            ci.codeSize=i==0 ? sizeof(shadow_vertex_spv) : sizeof(shadow_fragment_spv);
            ci.pCode=i==0 ? shadow_vertex_spv : shadow_fragment_spv;
            modules.push_back(VK_NULL_HANDLE);check(vkCreateShaderModule(device,&ci,nullptr,&modules.back()),"create shadow shader");
            shadow_stages[i]=info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
            shadow_stages[i].stage=i==0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
            shadow_stages[i].module=modules.back();shadow_stages[i].pName="main";
        }
        const VkViewport svp_rect{0,0,float(shadow_size),float(shadow_size),0,1};
        const VkRect2D sscissor{{0,0},{shadow_size,shadow_size}};
        auto svp=info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        svp.viewportCount=1;svp.pViewports=&svp_rect;svp.scissorCount=1;svp.pScissors=&sscissor;
        // C113: bb-probe pass #11 renders shadow cascades with back-face culling and no hardware depth bias;
        // temple.frag already applies receiver-side slope bias.
        auto sraster=raster;sraster.cullMode=VK_CULL_MODE_BACK_BIT;sraster.depthBiasEnable=VK_FALSE;
        auto scb=info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
        auto sgraphics=info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        sgraphics.stageCount=2;sgraphics.pStages=shadow_stages.data();sgraphics.pVertexInputState=&vertex;
        sgraphics.pInputAssemblyState=&assembly;sgraphics.pViewportState=&svp;sgraphics.pRasterizationState=&sraster;
        sgraphics.pMultisampleState=&ms;sgraphics.pDepthStencilState=&depth_test;sgraphics.pColorBlendState=&scb;
        sgraphics.layout=layout;sgraphics.renderPass=shadow_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&sgraphics,nullptr,&shadow_pipeline),"create shadow pipeline");

        // ADR-007 Palier 3 (#8 G-buffer world normal + screen-space dynamic shadow MRT in Z-prepass).
        gbuffer_normal=image(width,height,VK_FORMAT_R16G16B16A16_SFLOAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        gbuffer_diff_shadow=image(width,height,VK_FORMAT_R16G16B16A16_SFLOAT,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        std::array<VkAttachmentDescription,3> z_atts{};
        for(size_t i=0;i<2;++i) {
            z_atts[i].format=VK_FORMAT_R16G16B16A16_SFLOAT;z_atts[i].samples=VK_SAMPLE_COUNT_1_BIT;
            z_atts[i].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;z_atts[i].storeOp=VK_ATTACHMENT_STORE_OP_STORE;
            z_atts[i].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;z_atts[i].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
            z_atts[i].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;z_atts[i].finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        }
        z_atts[2]=shadow_att;
        std::array<VkAttachmentReference,2> z_col_refs{{
            {0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
            {1,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}}};
        VkAttachmentReference z_depth_ref{2,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        VkSubpassDescription z_sub{};z_sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        z_sub.colorAttachmentCount=2;z_sub.pColorAttachments=z_col_refs.data();
        z_sub.pDepthStencilAttachment=&z_depth_ref;
        VkSubpassDependency z_dep{};z_dep.srcSubpass=0;z_dep.dstSubpass=VK_SUBPASS_EXTERNAL;
        z_dep.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        z_dep.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        z_dep.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        z_dep.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        auto zrp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        zrp.attachmentCount=3;zrp.pAttachments=z_atts.data();zrp.subpassCount=1;zrp.pSubpasses=&z_sub;
        zrp.dependencyCount=1;zrp.pDependencies=&z_dep;
        check(vkCreateRenderPass(device,&zrp,nullptr,&zprepass_pass),"create zprepass render pass");
        std::array<VkImageView,3> z_views{gbuffer_normal.view,gbuffer_diff_shadow.view,z.view};
        auto zfc=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        zfc.renderPass=zprepass_pass;zfc.attachmentCount=3;zfc.pAttachments=z_views.data();
        zfc.width=width;zfc.height=height;zfc.layers=1;
        check(vkCreateFramebuffer(device,&zfc,nullptr,&zprepass_framebuffer),"create zprepass framebuffer");
        std::array<VkPipelineShaderStageCreateInfo,2> gbuf_stages{};
        gbuf_stages[0]=stages[0]; // temple.vert
        {
            auto gci=info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
            gci.codeSize=sizeof(gbuffer_fragment_spv);gci.pCode=gbuffer_fragment_spv;
            modules.push_back(VK_NULL_HANDLE);check(vkCreateShaderModule(device,&gci,nullptr,&modules.back()),"create gbuffer frag");
            gbuf_stages[1]=info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
            gbuf_stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;gbuf_stages[1].module=modules.back();gbuf_stages[1].pName="main";
        }
        std::array<VkPipelineColorBlendAttachmentState,2> z_blends{blend,blend};
        auto zcb=info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
        zcb.attachmentCount=2;zcb.pAttachments=z_blends.data();
        auto zgraphics=graphics;
        zgraphics.pStages=gbuf_stages.data();
        zgraphics.pColorBlendState=&zcb;
        zgraphics.layout=layout;zgraphics.renderPass=zprepass_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&zgraphics,nullptr,&zprepass_pipeline),"create zprepass pipeline");

        // Post-process & multi-level HDR bloom pipelines
        VkDescriptorSetLayoutBinding b_bind{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr};
        auto bds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        bds.bindingCount=1;bds.pBindings=&b_bind;check(vkCreateDescriptorSetLayout(device,&bds,nullptr,&bloom_descriptors),"bloom descriptor layout");
        VkPushConstantRange pp_range{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PostPush)};
        auto bpl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        bpl.setLayoutCount=1;bpl.pSetLayouts=&bloom_descriptors;bpl.pushConstantRangeCount=1;bpl.pPushConstantRanges=&pp_range;
        check(vkCreatePipelineLayout(device,&bpl,nullptr,&bloom_layout),"bloom pipeline layout");

        std::array<VkDescriptorSetLayoutBinding,4> p_binds{{
            {0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {3,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}}};
        auto pds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        pds.bindingCount=4;pds.pBindings=p_binds.data();check(vkCreateDescriptorSetLayout(device,&pds,nullptr,&post_descriptors),"post descriptor layout");
        auto ppl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        ppl.setLayoutCount=1;ppl.pSetLayouts=&post_descriptors;ppl.pushConstantRangeCount=1;ppl.pPushConstantRanges=&pp_range;
        check(vkCreatePipelineLayout(device,&ppl,nullptr,&post_layout),"post pipeline layout");
        auto dds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        dds.bindingCount=2;dds.pBindings=p_binds.data();check(vkCreateDescriptorSetLayout(device,&dds,nullptr,&dof_descriptors),"dof descriptor layout");
        auto dpl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        dpl.setLayoutCount=1;dpl.pSetLayouts=&dof_descriptors;dpl.pushConstantRangeCount=1;dpl.pPushConstantRanges=&pp_range;
        check(vkCreatePipelineLayout(device,&dpl,nullptr,&dof_layout),"dof pipeline layout");

        VkAttachmentDescription batt{};
        batt.format=VK_FORMAT_R16G16B16A16_SFLOAT;batt.samples=VK_SAMPLE_COUNT_1_BIT;
        batt.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;batt.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        batt.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;batt.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        batt.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;batt.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkAttachmentReference bref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription bsub{};bsub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;bsub.colorAttachmentCount=1;bsub.pColorAttachments=&bref;
        VkSubpassDependency bdep{};bdep.srcSubpass=0;bdep.dstSubpass=VK_SUBPASS_EXTERNAL;
        bdep.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;bdep.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        bdep.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;bdep.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        auto brp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        brp.attachmentCount=1;brp.pAttachments=&batt;brp.subpassCount=1;brp.pSubpasses=&bsub;brp.dependencyCount=1;brp.pDependencies=&bdep;
        check(vkCreateRenderPass(device,&brp,nullptr,&bloom_clear_pass),"create bloom clear pass");

        VkAttachmentDescription patt{};
        patt.format=VK_FORMAT_R8G8B8A8_UNORM;patt.samples=VK_SAMPLE_COUNT_1_BIT;
        patt.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;patt.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        patt.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;patt.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        patt.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;patt.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkSubpassDependency pdep{};pdep.srcSubpass=0;pdep.dstSubpass=VK_SUBPASS_EXTERNAL;
        pdep.srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;pdep.dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        pdep.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;pdep.dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        auto prp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        prp.attachmentCount=1;prp.pAttachments=&patt;prp.subpassCount=1;prp.pSubpasses=&bsub;prp.dependencyCount=1;prp.pDependencies=&pdep;
        check(vkCreateRenderPass(device,&prp,nullptr,&post_pass),"create post pass");
        patt.finalLayout=VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        pdep.dstStageMask=VK_PIPELINE_STAGE_TRANSFER_BIT;
        pdep.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
        check(vkCreateRenderPass(device,&prp,nullptr,&fxaa_pass),"create fxaa pass");
        tonemap_target=image(width,height,VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);

        const auto make_fb=[&](VkRenderPass rp_h,VkImageView view,uint32_t w,uint32_t h,VkFramebuffer &out_fb) {
            auto f=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
            f.renderPass=rp_h;f.attachmentCount=1;f.pAttachments=&view;f.width=w;f.height=h;f.layers=1;
            check(vkCreateFramebuffer(device,&f,nullptr,&out_fb),"create post framebuffer");
        };
        make_fb(bloom_clear_pass,bloom_a.view,bloom_lod0.width,bloom_lod0.height,bloom_fb_a);
        make_fb(bloom_clear_pass,bloom_b.view,bloom_lod1.width,bloom_lod1.height,bloom_fb_b);
        make_fb(bloom_clear_pass,bloom_c.view,bloom_lod2.width,bloom_lod2.height,bloom_fb_c);
        make_fb(post_pass,tonemap_target.view,width,height,post_framebuffer);
        make_fb(fxaa_pass,target.view,width,height,fxaa_framebuffer);
        // C115b: PS4 480x270 DoF premultiplied downsample + blur targets (appended after fixed indices 0..6).
        dof_a=image(width/4,height/4,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        dof_b=image(width/4,height/4,VK_FORMAT_R16G16B16A16_SFLOAT,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        transition(dof_a.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            0,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        transition(dof_b.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            0,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        make_fb(bloom_clear_pass,dof_a.view,width/4,height/4,dof_fb_a);
        make_fb(bloom_clear_pass,dof_b.view,width/4,height/4,dof_fb_b);

        auto load_stage=[&](VkShaderStageFlagBits stage,const uint32_t *code,size_t bytes) {
            auto ci=info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
            ci.codeSize=bytes;ci.pCode=code;modules.push_back(VK_NULL_HANDLE);
            check(vkCreateShaderModule(device,&ci,nullptr,&modules.back()),"create post shader");
            auto st=info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
            st.stage=stage;st.module=modules.back();st.pName="main";return st;
        };
        const auto post_vs=load_stage(VK_SHADER_STAGE_VERTEX_BIT,post_vertex_spv,sizeof(post_vertex_spv));
        const auto bloom_fs=load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,bloom_fragment_spv,sizeof(bloom_fragment_spv));
        const auto post_fs=load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,post_fragment_spv,sizeof(post_fragment_spv));
        auto empty_vtx=info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
        auto no_depth=info<VkPipelineDepthStencilStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
        const std::array<VkDynamicState,2> dyn_states{VK_DYNAMIC_STATE_VIEWPORT,VK_DYNAMIC_STATE_SCISSOR};
        auto dyn=info<VkPipelineDynamicStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO);
        dyn.dynamicStateCount=2;dyn.pDynamicStates=dyn_states.data();
        auto dyn_vp=info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        dyn_vp.viewportCount=1;dyn_vp.scissorCount=1;
        std::array<VkPipelineShaderStageCreateInfo,2> b_stages{post_vs,bloom_fs};
        auto b_pipe=info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        b_pipe.stageCount=2;b_pipe.pStages=b_stages.data();b_pipe.pVertexInputState=&empty_vtx;b_pipe.pInputAssemblyState=&assembly;
        b_pipe.pViewportState=&dyn_vp;b_pipe.pRasterizationState=&raster;b_pipe.pMultisampleState=&ms;b_pipe.pDepthStencilState=&no_depth;
        b_pipe.pColorBlendState=&cb;b_pipe.pDynamicState=&dyn;b_pipe.layout=bloom_layout;b_pipe.renderPass=bloom_clear_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&b_pipe,nullptr,&bloom_pipeline),"create bloom pipeline");

        auto add_blend=blend;add_blend.blendEnable=VK_TRUE;
        add_blend.srcColorBlendFactor=VK_BLEND_FACTOR_ONE;add_blend.dstColorBlendFactor=VK_BLEND_FACTOR_ONE;add_blend.colorBlendOp=VK_BLEND_OP_ADD;
        add_blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_ONE;add_blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ZERO;add_blend.alphaBlendOp=VK_BLEND_OP_ADD;
        auto add_cb=info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
        add_cb.attachmentCount=1;add_cb.pAttachments=&add_blend;
        std::array<VkPipelineShaderStageCreateInfo,2> d_stages{post_vs,load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,dof_fragment_spv,sizeof(dof_fragment_spv))};
        auto d_pipe=b_pipe;d_pipe.pStages=d_stages.data();d_pipe.pColorBlendState=&cb;d_pipe.layout=dof_layout;d_pipe.renderPass=bloom_clear_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&d_pipe,nullptr,&dof_pipeline),"create dof pipeline");

        std::array<VkPipelineShaderStageCreateInfo,2> p_stages{post_vs,post_fs};
        auto p_pipe=info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        p_pipe.stageCount=2;p_pipe.pStages=p_stages.data();p_pipe.pVertexInputState=&empty_vtx;p_pipe.pInputAssemblyState=&assembly;
        p_pipe.pViewportState=&vp;p_pipe.pRasterizationState=&raster;p_pipe.pMultisampleState=&ms;p_pipe.pDepthStencilState=&no_depth;
        p_pipe.pColorBlendState=&cb;p_pipe.layout=post_layout;p_pipe.renderPass=post_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&p_pipe,nullptr,&post_pipeline),"create post pipeline");
        if (barycentric_probe_enabled) {
            auto probe_stages = p_stages;
            probe_stages[1] = load_stage(VK_SHADER_STAGE_FRAGMENT_BIT, barycentric_probe_spv,
                                         sizeof(barycentric_probe_spv));
            auto probe_info = p_pipe;
            probe_info.pStages = probe_stages.data();
            VkPipeline probe_pipeline = VK_NULL_HANDLE;
            check(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &probe_info, nullptr, &probe_pipeline),
                  "create barycentric probe pipeline");
            vkDestroyPipeline(device, probe_pipeline, nullptr);
            if (m_owns_device) {
                std::printf("[U2 Native Vulkan] barycentric probe pipeline created\n");
            } else {
                std::printf("[U2 Native Vulkan] barycentric probe pipeline created on SDL presentation device: device=%p\n",
                            static_cast<void*>(device));
            }
        }
        p_stages[1]=load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,fxaa_fragment_spv,sizeof(fxaa_fragment_spv));
        p_pipe.layout=bloom_layout;p_pipe.renderPass=fxaa_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&p_pipe,nullptr,&fxaa_pipeline),"create fxaa pipeline");

        // C41: Half-resolution (960x540) SSAO + 3x3 bilateral depth-aware blur.
        ssao_target=image(width/2,height/2,VK_FORMAT_R8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        ssao_blur_target=image(width/2,height/2,VK_FORMAT_R8_UNORM,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        {
            auto svi=info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
            svi.image=ssao_blur_target.handle;svi.viewType=VK_IMAGE_VIEW_TYPE_2D;svi.format=VK_FORMAT_R8_UNORM;
            svi.components={VK_COMPONENT_SWIZZLE_R,VK_COMPONENT_SWIZZLE_R,VK_COMPONENT_SWIZZLE_R,VK_COMPONENT_SWIZZLE_R};
            svi.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
            check(vkCreateImageView(device,&svi,nullptr,&ssao_blur_view_rrrr),"create ssao rrrr view");
        }
        transition(ssao_blur_target.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            0,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        VkAttachmentDescription satt{};
        satt.format=VK_FORMAT_R8_UNORM;satt.samples=VK_SAMPLE_COUNT_1_BIT;
        satt.loadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;satt.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        satt.stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;satt.stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;
        satt.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;satt.finalLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        VkAttachmentReference sref{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription ssub{};ssub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;
        ssub.colorAttachmentCount=1;ssub.pColorAttachments=&sref;
        auto ssao_dep=bdep;
        ssao_dep.srcStageMask|=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        ssao_dep.dstStageMask|=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        ssao_dep.dstAccessMask|=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        auto ssrp=info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        ssrp.attachmentCount=1;ssrp.pAttachments=&satt;ssrp.subpassCount=1;ssrp.pSubpasses=&ssub;
        ssrp.dependencyCount=1;ssrp.pDependencies=&ssao_dep;
        check(vkCreateRenderPass(device,&ssrp,nullptr,&ssao_pass),"create ssao pass");
        make_fb(ssao_pass,ssao_target.view,width/2,height/2,ssao_framebuffer);
        make_fb(ssao_pass,ssao_blur_target.view,width/2,height/2,ssao_blur_framebuffer);
        check(vkCreateDescriptorSetLayout(device,&bds,nullptr,&ssao_descriptors),"ssao descriptor layout");
        const std::array<VkDescriptorSetLayoutBinding,2> sb_binds{{
            {0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},
            {1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}}};
        auto sbds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        sbds.bindingCount=2;sbds.pBindings=sb_binds.data();
        check(vkCreateDescriptorSetLayout(device,&sbds,nullptr,&ssao_blur_descriptors),"ssao blur descriptor layout");
        VkPushConstantRange ssao_range{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(SsaoPush)};
        auto spl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        spl.setLayoutCount=1;spl.pSetLayouts=&ssao_descriptors;spl.pushConstantRangeCount=1;spl.pPushConstantRanges=&ssao_range;
        check(vkCreatePipelineLayout(device,&spl,nullptr,&ssao_layout),"ssao layout");
        VkPushConstantRange blur_range{VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(BlurPush)};
        auto sbpl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        sbpl.setLayoutCount=1;sbpl.pSetLayouts=&ssao_blur_descriptors;sbpl.pushConstantRangeCount=1;sbpl.pPushConstantRanges=&blur_range;
        check(vkCreatePipelineLayout(device,&sbpl,nullptr,&ssao_blur_layout),"ssao blur layout");
        const VkViewport half_vp_rect{0,0,float(half_w),float(half_h),0,1};
        const VkRect2D half_scissor{{0,0},{half_w,half_h}};
        auto half_vp=info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        half_vp.viewportCount=1;half_vp.pViewports=&half_vp_rect;half_vp.scissorCount=1;half_vp.pScissors=&half_scissor;
        std::array<VkPipelineShaderStageCreateInfo,2> ssao_stages{
            post_vs,load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,ssao_fragment_spv,sizeof(ssao_fragment_spv))};
        auto spipe=p_pipe;spipe.pStages=ssao_stages.data();spipe.pViewportState=&half_vp;
        spipe.layout=ssao_layout;spipe.renderPass=ssao_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&spipe,nullptr,&ssao_pipeline),"create ssao pipeline");
        ssao_stages[1]=load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,ssao_blur_fragment_spv,sizeof(ssao_blur_fragment_spv));
        spipe.layout=ssao_blur_layout;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&spipe,nullptr,&ssao_blur_pipeline),"create ssao blur pipeline");

        // #27 accumulates into a cleared half-resolution target.
        auto half_att=batt;
        half_att.loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;
        half_att.initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;
        auto half_rp=brp;
        half_rp.pAttachments=&half_att;
        half_rp.pDependencies=&dependency;
        check(vkCreateRenderPass(device,&half_rp,nullptr,&godrays_pass),"create godrays half pass");
        godrays_half=image(half_w,half_h,half_att.format,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
        make_fb(godrays_pass,godrays_half.view,half_w,half_h,godrays_framebuffer);

        // #28 loads the opaque HDR target and leaves it readable for the following passes.
        std::array<VkSubpassDependency,2> gdeps{};
        gdeps[0].srcSubpass=VK_SUBPASS_EXTERNAL;gdeps[0].dstSubpass=0;
        gdeps[0].srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        gdeps[0].dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        gdeps[0].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_SHADER_READ_BIT;
        gdeps[0].dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        gdeps[1]=bdep;
        gdeps[1].srcStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        gdeps[1].dstStageMask=VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
        gdeps[1].srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        gdeps[1].dstAccessMask=VK_ACCESS_SHADER_READ_BIT;
        brp.dependencyCount=2;brp.pDependencies=gdeps.data();
        auto resolve_rp=brp;
        auto hdr_load_att=batt;
        hdr_load_att.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        hdr_load_att.initialLayout=VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        resolve_rp.pAttachments=&hdr_load_att;
        auto resolve_deps=gdeps;
        resolve_deps[1].dstStageMask|=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        resolve_deps[1].dstAccessMask|=VK_ACCESS_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        resolve_rp.pDependencies=resolve_deps.data();
        check(vkCreateRenderPass(device,&resolve_rp,nullptr,&godrays_resolve_pass),"create godrays resolve pass");
        make_fb(godrays_resolve_pass,hdr_target.view,width,height,godrays_resolve_framebuffer);
        check(vkCreateDescriptorSetLayout(device,&sbds,nullptr,&godrays_resolve_descriptors),"godrays resolve descriptor layout");
        auto resolve_pl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        resolve_pl.setLayoutCount=1;resolve_pl.pSetLayouts=&godrays_resolve_descriptors;
        check(vkCreatePipelineLayout(device,&resolve_pl,nullptr,&godrays_resolve_layout),"godrays resolve layout");
        auto gds=info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        auto g_binds=std::array<VkDescriptorSetLayoutBinding,3>{p_binds[0],p_binds[1],
            VkDescriptorSetLayoutBinding{2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
        gds.bindingCount=3;gds.pBindings=g_binds.data();
        check(vkCreateDescriptorSetLayout(device,&gds,nullptr,&godrays_descriptors),"godrays descriptor layout");
        VkPushConstantRange grange{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(GodraysPush)};
        auto gpl=info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        gpl.setLayoutCount=1;gpl.pSetLayouts=&godrays_descriptors;gpl.pushConstantRangeCount=1;gpl.pPushConstantRanges=&grange;
        check(vkCreatePipelineLayout(device,&gpl,nullptr,&godrays_layout),"godrays layout");
        const VkVertexInputBindingDescription gbinding{0,sizeof(c33::Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const std::array<VkVertexInputAttributeDescription,3> gattrs{{
            {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(c33::Vertex,position)},
            {1,0,VK_FORMAT_R32G32_SFLOAT,offsetof(c33::Vertex,uv)},
            {2,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(c33::Vertex,attr1)}}};
        auto gv=info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
        gv.vertexBindingDescriptionCount=1;gv.pVertexBindingDescriptions=&gbinding;
        gv.vertexAttributeDescriptionCount=3;gv.pVertexAttributeDescriptions=gattrs.data();
        std::array<VkPipelineShaderStageCreateInfo,2> gstages{
            load_stage(VK_SHADER_STAGE_VERTEX_BIT,godrays_vertex_spv,sizeof(godrays_vertex_spv)),
            load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,godrays_fragment_spv,sizeof(godrays_fragment_spv))};
        add_blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE;
        auto gp=p_pipe;gp.pStages=gstages.data();gp.pVertexInputState=&gv;gp.pColorBlendState=&add_cb;
        gp.pViewportState=&half_vp;gp.layout=godrays_layout;gp.renderPass=godrays_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&gp,nullptr,&godrays_pipeline),"create godrays half pipeline");
        std::array<VkPipelineShaderStageCreateInfo,2> resolve_stages{
            post_vs,load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,godrays_resolve_fragment_spv,sizeof(godrays_resolve_fragment_spv))};
        auto resolve_pipe=p_pipe;
        resolve_pipe.pStages=resolve_stages.data();resolve_pipe.pColorBlendState=&add_cb;
        resolve_pipe.layout=godrays_resolve_layout;resolve_pipe.renderPass=godrays_resolve_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&resolve_pipe,nullptr,&godrays_resolve_pipeline),"create godrays resolve pipeline");

        // C35 loads HDR after shafts and reuses the scene depth without writing it.
        std::array<VkAttachmentDescription,2> patts{hdr_load_att,attachments[1]};
        patts[1].loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        patts[1].initialLayout=patts[1].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        auto psub=bsub;psub.pDepthStencilAttachment=&depth;
        auto pdeps=gdeps;
        pdeps[0].srcStageMask|=VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        pdeps[0].srcAccessMask|=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        pdeps[0].dstStageMask|=VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
        pdeps[0].dstAccessMask|=VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
        auto pr=brp;pr.attachmentCount=2;pr.pAttachments=patts.data();pr.pSubpasses=&psub;pr.pDependencies=pdeps.data();
        check(vkCreateRenderPass(device,&pr,nullptr,&particles_pass),"particles pass");
        const std::array<VkImageView,2> pviews{hdr_target.view,z.view};
        auto pf=info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        pf.renderPass=particles_pass;pf.attachmentCount=2;pf.pAttachments=pviews.data();pf.width=width;pf.height=height;pf.layers=1;
        check(vkCreateFramebuffer(device,&pf,nullptr,&particles_framebuffer),"particles framebuffer");
        auto pbindings=g_binds;
        pbindings[2].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        auto pds_ci=gds;pds_ci.pBindings=pbindings.data();
        check(vkCreateDescriptorSetLayout(device,&pds_ci,nullptr,&particles_descriptors),"particles descriptors");
        VkPushConstantRange particle_range{VK_SHADER_STAGE_VERTEX_BIT,0,80};
        auto particle_pl=gpl;particle_pl.pSetLayouts=&particles_descriptors;particle_pl.pPushConstantRanges=&particle_range;
        check(vkCreatePipelineLayout(device,&particle_pl,nullptr,&particles_layout),"particles layout");
        const VkVertexInputBindingDescription pbinding{0,sizeof(c35::Vertex),VK_VERTEX_INPUT_RATE_VERTEX};
        const std::array<VkVertexInputAttributeDescription,3> pattrs{{
            {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(c35::Vertex,position)},
            {1,0,VK_FORMAT_R32G32B32A32_SFLOAT,offsetof(c35::Vertex,color)},
            {2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(c35::Vertex,uv)}}};
        auto pv=gv;pv.pVertexBindingDescriptions=&pbinding;pv.pVertexAttributeDescriptions=pattrs.data();
        std::array<VkPipelineShaderStageCreateInfo,2> particle_stages{
            load_stage(VK_SHADER_STAGE_VERTEX_BIT,particles_vertex_spv,sizeof(particles_vertex_spv)),
            load_stage(VK_SHADER_STAGE_FRAGMENT_BIT,particles_fragment_spv,sizeof(particles_fragment_spv))};
        auto particle_blend=add_blend;
        particle_blend.dstColorBlendFactor=particle_blend.dstAlphaBlendFactor=VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        auto particle_cb=add_cb;particle_cb.pAttachments=&particle_blend;
        auto particle_depth=depth_test;particle_depth.depthWriteEnable=VK_FALSE;
        auto particle_pipe=p_pipe;particle_pipe.pStages=particle_stages.data();particle_pipe.pVertexInputState=&pv;
        particle_pipe.pDepthStencilState=&particle_depth;particle_pipe.pColorBlendState=&particle_cb;
        particle_pipe.layout=particles_layout;particle_pipe.renderPass=particles_pass;
        check(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&particle_pipe,nullptr,&particles_pipeline),"particles pipeline");
    }
};
} // namespace

struct VulkanTempleSession::Impl {
    Renderer renderer;
    struct Draw {
        Buffer vertex,static_vertex,index;
        VkDescriptorSet descriptor{};
        VkPipeline ps4_opaque_pipeline{};
        VkPipelineLayout ps4_opaque_layout{};
        VkDescriptorSet ps4_opaque_ds{};
        Buffer ps4_opaque_srt_ssbo{};
        size_t ps4_opaque_sun_dw{SIZE_MAX},ps4_opaque_cam_dw{SIZE_MAX};
        VkImageView color_view{},spec_mask_view{},color2_view{},spec_mask2_view{},blend_view{};
        uint32_t count{};
        Push push{};
    };
    std::vector<Draw> draws;
    Buffer readback,shadow_ubo;
    Buffer godrays_vertex,godrays_index;
    Buffer particles_vertex,particles_index;
    uint32_t godrays_index_count{0},particles_index_count{0};
    std::vector<U2NativeFxSpawnerPreview> godray_spawners;
    U2NativeGodrayPartParams godray_params{};
    bool godray_part_loaded{false};
    bool godrays_from_pak{false};
    bool godray_eye_valid{false};
    std::array<float,3> last_godray_eye{};
    VkDescriptorSet particles_ds{};
    VkDescriptorSet godrays_ds{},godrays_resolve_ds{};
    VkDescriptorSet ssao_ds{},ssao_blur_ds{};
    VkDescriptorSet bloom_ds_hdr{},bloom_ds_a{},bloom_ds_b{},post_ds{},fxaa_ds{};
    VkDescriptorSet dof_ds_hdr{},dof_ds_a{};
    std::array<float,3> scene_center{};
    float scene_radius{1.f};
    bool draw_menu_effects{true};
    Image luma_mid{},luma_small{};
    Buffer luma_buf{};
    float adapted_exposure{captured_menu_exposure()};
    float last_exposure_time{0.f};
    bool fixed_exposure{false};
    bool has_sky{false};
    VkDescriptorSet ps4_post_ds{};
    VkDescriptorSet ps4_fxaa_ds{};
    Buffer ps4_post_ssbo1{},ps4_post_ssbo2{};
    bool ps4_post_active{false};
    bool ps4_post_reported{false};
    bool ps4_fog_active{false};
    bool ps4_fog_noise_active{false};
    bool ps4_fog_reported{false};
    Buffer ps4_opaque_vs_ubo{};
    VkDescriptorSet ps4_opaque_vs_ds{};
    bool ps4_opaque_baked_active{false};
    struct AnimatedDraw {
        size_t draw_index{0};
        U2NativeAnimatedActorRig rig;
        std::vector<TempleDynamicVertex> host_vertices;
        Buffer staging{};
    };
    std::vector<AnimatedDraw> animated_draws;
    float last_anim_time{0.f};
};
VulkanTempleSession::VulkanTempleSession()=default;
VulkanTempleSession::~VulkanTempleSession() { destroy(); }
void VulkanTempleSession::destroy() { m_impl.reset(); }

bool VulkanTempleSession::create(const std::vector<U2NativeMeshPreview> &meshes,
    const std::vector<TempleMaterial> &materials,const U2NativeLightTable &lights,
    const VulkanExternalDevice *external_device,const char *package_name,
    const std::vector<U2NativeAnimatedActorRig> *animated_rigs) {
    destroy();
    if(external_device && (!external_device->instance || !external_device->physical_device || !external_device->device))
        return false;
    const char *cpu=std::getenv("BB_NATIVE_CPU_PREVIEW");
    if(cpu && std::strcmp(cpu,"1")==0) return false;
    try {
        if(meshes.empty() || meshes.size()!=materials.size() || meshes.size()>1024) return false;
        // Validate all host inputs before creating any Vulkan resource.
        std::vector<TempleGeometry> geometries(meshes.size());
        for(size_t i=0;i<meshes.size();++i) {
            PreviewDepthImage::Vec3 sh_center{};
            const PreviewDepthImage::Vec3 *uniform_sh=nullptr;
            if(meshes[i].baked_radiosity.empty() && !meshes[i].positions.empty() && !lights.probes.empty()) {
                // C117b: PS4 a3abc74e evaluates one uniform SH matrix per draw (fd[80..118])
                // at the actor's world-space center rather than per-vertex.
                std::array<float,3> bmin{1e30f,1e30f,1e30f},bmax{-1e30f,-1e30f,-1e30f};
                bool finite_bounds=true;
                for(const auto &p : meshes[i].positions) {
                    for(size_t c=0;c<3;++c) {
                        if(!std::isfinite(p[c])) { finite_bounds=false; break; }
                        bmin[c]=std::min(bmin[c],p[c]);
                        bmax[c]=std::max(bmax[c],p[c]);
                    }
                    if(!finite_bounds) break;
                }
                if(finite_bounds) {
                    for(size_t c=0;c<3;++c) sh_center[c]=0.5f*(bmin[c]+bmax[c]);
                    uniform_sh=&sh_center;
                }
            }
            if(!prepare_temple_geometry(meshes[i],lights,&geometries[i],uniform_sh)) return false;
            for(float x : materials[i].tint) if(!std::isfinite(x)) return false;
            for(const auto *mips : {&materials[i].color_mips,&materials[i].normal_mips,&materials[i].spec_mask_mips,
                &materials[i].color2_mips,&materials[i].spec_mask2_mips,&materials[i].blend_mips}) {
                if(mips->empty()) continue;
                const auto &base=mips->front();
                if(!preview_texture_valid(base) || mips->size()>static_cast<size_t>(std::bit_width(std::max(base.width,base.height)))) return false;
                for(size_t mip=0;mip<mips->size();++mip) {
                    const auto &level=(*mips)[mip];
                    if(!preview_texture_valid(level) || level.width!=std::max(1u,base.width>>mip) ||
                       level.height!=std::max(1u,base.height>>mip) || level.srgb!=base.srgb) return false;
                }
            }
        }
        auto state=std::make_unique<Impl>();
        state->draw_menu_effects=package_name && std::strcmp(package_name,"menu-temple")==0;
        state->has_sky=!lights.probes.empty();
        std::array<float,3> smin{1e30f,1e30f,1e30f},smax{-1e30f,-1e30f,-1e30f};
        for(const auto &mesh : meshes) for(const auto &p : mesh.positions) for(size_t c=0;c<3;++c) {
            smin[c]=std::min(smin[c],p[c]);smax[c]=std::max(smax[c],p[c]);
        }
        for(size_t c=0;c<3;++c) state->scene_center[c]=0.5f*(smin[c]+smax[c]);
        state->scene_radius=0.5f*std::hypot(smax[0]-smin[0],smax[1]-smin[1],smax[2]-smin[2]);
        std::printf("[U2 Native Vulkan] scene_center=(%g,%g,%g) scene_radius=%g\n",
                    state->scene_center[0],state->scene_center[1],state->scene_center[2],state->scene_radius);
        auto &r=state->renderer;
        auto &draws=state->draws;
        r.init(external_device);r.create_pipeline();
        state->shadow_ubo=r.buffer(128,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
        const std::array<VkDescriptorPoolSize,2> pool_sizes{{
            {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,uint32_t(meshes.size()*11+27)},
            {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,uint32_t(meshes.size()*3+2)}}};
        auto dp=info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
        dp.maxSets=uint32_t(meshes.size()+16);dp.poolSizeCount=2;dp.pPoolSizes=pool_sizes.data();
        check(vkCreateDescriptorPool(r.device,&dp,nullptr,&r.descriptor_pool),"descriptor pool");
        const auto alloc_post_ds=[&](VkDescriptorSetLayout dsl,VkDescriptorSet &out_ds) {
            auto a=info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
            a.descriptorPool=r.descriptor_pool;a.descriptorSetCount=1;a.pSetLayouts=&dsl;
            check(vkAllocateDescriptorSets(r.device,&a,&out_ds),"allocate post descriptor");
        };
        const auto write_1=[&](VkDescriptorSet ds,VkImageView view) {
            VkDescriptorImageInfo ii{r.clamp_sampler,view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            auto w=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            w.dstSet=ds;w.dstBinding=0;w.descriptorCount=1;w.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;w.pImageInfo=&ii;
            vkUpdateDescriptorSets(r.device,1,&w,0,nullptr);
        };
        alloc_post_ds(r.bloom_descriptors,state->bloom_ds_hdr);write_1(state->bloom_ds_hdr,r.images[3].view);
        alloc_post_ds(r.bloom_descriptors,state->bloom_ds_a);write_1(state->bloom_ds_a,r.images[4].view);
        alloc_post_ds(r.bloom_descriptors,state->bloom_ds_b);write_1(state->bloom_ds_b,r.images[5].view);
        alloc_post_ds(r.post_descriptors,state->post_ds);
        alloc_post_ds(r.dof_descriptors,state->dof_ds_hdr);
        {
            const std::array<VkDescriptorImageInfo,2> di{{
                {r.clamp_sampler,r.images[3].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,2> dw{};
            for(uint32_t b=0;b<2;++b) {
                dw[b]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                dw[b].dstSet=state->dof_ds_hdr;dw[b].dstBinding=b;dw[b].descriptorCount=1;
                dw[b].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;dw[b].pImageInfo=&di[b];
            }
            vkUpdateDescriptorSets(r.device,2,dw.data(),0,nullptr);
        }
        alloc_post_ds(r.dof_descriptors,state->dof_ds_a);
        {
            const std::array<VkDescriptorImageInfo,2> di{{
                {r.clamp_sampler,r.dof_a.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,2> dw{};
            for(uint32_t b=0;b<2;++b) {
                dw[b]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                dw[b].dstSet=state->dof_ds_a;dw[b].dstBinding=b;dw[b].descriptorCount=1;
                dw[b].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;dw[b].pImageInfo=&di[b];
            }
            vkUpdateDescriptorSets(r.device,2,dw.data(),0,nullptr);
        }
        alloc_post_ds(r.bloom_descriptors,state->fxaa_ds);write_1(state->fxaa_ds,r.tonemap_target.view);
        alloc_post_ds(r.ssao_descriptors,state->ssao_ds);write_1(state->ssao_ds,r.images[1].view);
        alloc_post_ds(r.ssao_blur_descriptors,state->ssao_blur_ds);
        {
            const std::array<VkDescriptorImageInfo,2> sbi{{
                {r.clamp_sampler,r.ssao_target.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,2> sbw{};
            for(uint32_t b=0;b<2;++b) {
                sbw[b]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                sbw[b].dstSet=state->ssao_blur_ds;sbw[b].dstBinding=b;sbw[b].descriptorCount=1;
                sbw[b].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;sbw[b].pImageInfo=&sbi[b];
            }
            vkUpdateDescriptorSets(r.device,2,sbw.data(),0,nullptr);
        }
        std::vector<U2NativeFxSpawnerPreview> fx_spawners;
        u2_native_LoadLevelFxSpawners(package_name,&fx_spawners);
        static_assert(sizeof(U2NativeParticleVertex)==sizeof(c35::Vertex));
        std::vector<U2NativeParticleVertex> pak_pverts;
        std::vector<uint16_t> pak_pidx;
        u2_native_BuildDustParticleQuads(fx_spawners,&pak_pverts,&pak_pidx);
        const bool particles_from_pak=!pak_pverts.empty() && !pak_pidx.empty();
        if(particles_from_pak) {
            state->particles_vertex=r.buffer(pak_pverts.size()*sizeof(U2NativeParticleVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,pak_pverts.data());
            state->particles_index=r.buffer(pak_pidx.size()*sizeof(uint16_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,pak_pidx.data());
            state->particles_index_count=static_cast<uint32_t>(pak_pidx.size());
        } else {
            state->particles_vertex=r.buffer(sizeof(c35::vertices),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,c35::vertices);
            state->particles_index=r.buffer(sizeof(c35::indices),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,c35::indices);
            state->particles_index_count=static_cast<uint32_t>(std::size(c35::indices));
        }
        U2NativeTexturePreview dust_tex;
        const bool dust_from_pak=u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm-1",
            "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/particles/textures/snow-fall-03-mask.tga/1C1679FD00A599A3.ndb",
            &dust_tex);
        if(dust_from_pak) {
            dust_tex.pixels.srgb=true;
            for(auto &m:dust_tex.mipmaps) m.srgb=true;
        }
        const auto dust_atlas=r.texture(dust_tex.pixels,dust_tex.mipmaps,0,true);
        alloc_post_ds(r.particles_descriptors,state->particles_ds);
        {
            const std::array<VkDescriptorImageInfo,2> images{{
                {r.clamp_sampler,dust_atlas.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.shadow_sampler,r.images[2].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            VkDescriptorBufferInfo shadow_info{state->shadow_ubo.handle,0,64};
            std::array<VkWriteDescriptorSet,3> writes{};
            for(uint32_t b=0;b<3;++b) {
                auto &w=writes[b];w=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                w.dstSet=state->particles_ds;w.dstBinding=b;w.descriptorCount=1;
                w.descriptorType=b==2 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                if(b==2) w.pBufferInfo=&shadow_info; else w.pImageInfo=&images[b];
            }
            vkUpdateDescriptorSets(r.device,3,writes.data(),0,nullptr);
        }
        std::printf("[U2 Native Vulkan] C35 particles: %u quads (%s), atlas %ux%u sRGB (%zu mips, %s)\n",
            state->particles_index_count/6u, particles_from_pak ? "pak-spawners" : "c35-fallback",
            dust_from_pak ? dust_tex.width : 1u, dust_from_pak ? dust_tex.height : 1u,
            dust_from_pak ? dust_tex.mipmaps.size() : size_t{1},
            dust_from_pak ? "chunk-21-tstrm-1" : "fallback");
        static_assert(sizeof(U2NativeGodrayVertex)==sizeof(c33::Vertex));
        U2NativeGodrayPartParams godray_params{};
        const bool godray_part_loaded=u2_native_LoadMenuFxParamsFromPartModule(
            "/app0/u2data/build/main/dc2/part-module/part-menu.bin",&godray_params);
        std::vector<U2NativeGodrayVertex> pak_gverts;
        std::vector<uint16_t> pak_gidx;
        u2_native_BuildGodrayQuads(fx_spawners,&pak_gverts,&pak_gidx,godray_part_loaded ? &godray_params : nullptr);
        const bool godrays_from_pak=!pak_gverts.empty() && !pak_gidx.empty();
        if(godrays_from_pak) {
            state->godrays_vertex=r.buffer(pak_gverts.size()*sizeof(U2NativeGodrayVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,pak_gverts.data());
            state->godrays_index=r.buffer(pak_gidx.size()*sizeof(uint16_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,pak_gidx.data());
            state->godrays_index_count=static_cast<uint32_t>(pak_gidx.size());
            state->godray_spawners=fx_spawners;
            state->godray_params=godray_params;
            state->godray_part_loaded=godray_part_loaded;
            state->godrays_from_pak=true;
        } else {
            state->godrays_vertex=r.buffer(sizeof(c33::vertices),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,c33::vertices);
            state->godrays_index=r.buffer(sizeof(c33::indices),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,c33::indices);
            state->godrays_index_count=static_cast<uint32_t>(std::size(c33::indices));
        }
        U2NativeTexturePreview ray_tex;
        const bool ray_from_pak=u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm-1",
            "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/particles/textures/lightshaft-color.tga/960DB92270E2EE45.ndb",
            &ray_tex);
        const auto ray_mask=r.texture(ray_tex.pixels,ray_tex.mipmaps,0,true);
        VkFormatProperties noise_format{};
        vkGetPhysicalDeviceFormatProperties(r.physical,VK_FORMAT_R8_UNORM,&noise_format);
        const auto required=VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if((noise_format.optimalTilingFeatures&required)!=required)
            throw std::runtime_error("C34 R8 linear sampling unsupported");
        U2NativeTexturePreview fog_tex;
        const bool fog_from_pak=u2_cpp_PackageMgr_LoadNativeDictionaryTexturePreview("chunk-21-tstrm-1",
            "d:/dev/CP9/Data/U2/CookData/ND/build/texture2/art/general/textures/default/fog-trans.tga/0A1E298352262BAB.ndb",
            &fog_tex);
        const uint32_t noise_w=(fog_from_pak && !fog_tex.mipmaps.empty()) ? fog_tex.mipmaps[0].width : 1u;
        const uint32_t noise_h=(fog_from_pak && !fog_tex.mipmaps.empty()) ? fog_tex.mipmaps[0].height : 1u;
        const uint32_t noise_mips=(fog_from_pak && !fog_tex.mipmaps.empty()) ? static_cast<uint32_t>(fog_tex.mipmaps.size()) : 1u;
        std::vector<uint8_t> noise_bytes;
        std::vector<VkBufferImageCopy> noise_copies;
        if(fog_from_pak && !fog_tex.mipmaps.empty()) {
            for(uint32_t mip=0;mip<noise_mips;++mip) {
                const auto &level=fog_tex.mipmaps[mip];
                VkBufferImageCopy copy{};copy.bufferOffset=noise_bytes.size();
                copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,mip,0,1};
                copy.imageExtent={level.width,level.height,1};
                noise_copies.push_back(copy);
                for(uint32_t px:level.rgba) noise_bytes.push_back(static_cast<uint8_t>(px&0xFFu));
            }
        } else {
            noise_bytes={128};
            VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={1,1,1};
            noise_copies.push_back(copy);
        }
        const auto noise=r.image(noise_w,noise_h,VK_FORMAT_R8_UNORM,
            VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,noise_mips);
        const auto noise_upload=r.buffer(noise_bytes.size(),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,noise_bytes.data());
        r.transition(noise.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,noise_mips);
        vkCmdCopyBufferToImage(r.command,noise_upload.handle,noise.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            noise_mips,noise_copies.data());
        r.transition(noise.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,noise_mips);
        alloc_post_ds(r.godrays_descriptors,state->godrays_ds);
        {
            std::array<VkDescriptorImageInfo,3> gi{{
                {r.clamp_sampler,ray_mask.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,noise.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,3> gw{};
            for(uint32_t b=0;b<3;++b) {
                gw[b]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                gw[b].dstSet=state->godrays_ds;gw[b].dstBinding=b;gw[b].descriptorCount=1;
                gw[b].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;gw[b].pImageInfo=&gi[b];
            }
            vkUpdateDescriptorSets(r.device,3,gw.data(),0,nullptr);
        }
        alloc_post_ds(r.godrays_resolve_descriptors,state->godrays_resolve_ds);
        {
            const std::array<VkDescriptorImageInfo,2> images{{
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.godrays_half.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,2> writes{};
            for(uint32_t binding=0;binding<writes.size();++binding) {
                auto &write=writes[binding];
                write=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                write.dstSet=state->godrays_resolve_ds;write.dstBinding=binding;write.descriptorCount=1;
                write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&images[binding];
            }
            vkUpdateDescriptorSets(r.device,static_cast<uint32_t>(writes.size()),writes.data(),0,nullptr);
        }
        std::printf("[U2 Native Vulkan] C34 godrays: 24 quads, 96 vertices, 144 indices, mask %ux%u (%zu mips, %s), fs_img0 %ux%u R8 UNORM (%u mips, %s)\n",
            ray_from_pak ? ray_tex.width : 1u, ray_from_pak ? ray_tex.height : 1u,
            ray_from_pak ? ray_tex.mipmaps.size() : size_t{1}, ray_from_pak ? "chunk-21-tstrm-1" : "fallback",
            noise_w, noise_h, noise_mips, fog_from_pak ? "chunk-21-tstrm-1" : "fallback");
        {
            std::array<VkDescriptorImageInfo,4> pii{{
                {r.clamp_sampler,r.images[3].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[6].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.dof_b.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.images[1].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            std::array<VkWriteDescriptorSet,4> pw{};
            for(uint32_t b=0;b<4;++b) {
                pw[b]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                pw[b].dstSet=state->post_ds;pw[b].dstBinding=b;pw[b].descriptorCount=1;
                pw[b].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;pw[b].pImageInfo=&pii[b];
            }
            vkUpdateDescriptorSets(r.device,4,pw.data(),0,nullptr);
        }
        EnvCubeUbo cube_ubo{};
        std::vector<uint8_t> cube_dds;
        load_bpdata1_cubemap(package_name,cube_ubo,cube_dds);
        uint32_t cube_max_lod=0;bool cube_loaded=false;
        const auto env_cube_img=r.cubemap(cube_dds,cube_max_lod,cube_loaded);
        cube_ubo.params[1]=float(cube_max_lod);
        cube_ubo.params[2]=cube_loaded ? 1.f : 0.f;
        const auto env_cube_ubo=r.buffer(sizeof(EnvCubeUbo),VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,&cube_ubo);
        std::printf("[U2 Native Vulkan] C42 bpdata1 cubemap: loaded=%d maxLod=%u intensity=%g\n",
                    cube_loaded ? 1 : 0,cube_max_lod,cube_ubo.params[0]);
        std::unordered_map<size_t, const U2NativeAnimatedActorRig*> animated_by_mesh;
        if(animated_rigs && !animated_rigs->empty()) {
            for(const auto &rig : *animated_rigs) {
                if(rig.mesh_index<meshes.size() && !rig.bind_mesh.positions.empty() &&
                   geometries[rig.mesh_index].vertices.size()==rig.bind_mesh.triangles.size()*3) {
                    animated_by_mesh[rig.mesh_index]=&rig;
                }
            }
        }
        for(size_t i=0;i<meshes.size();++i) {
            const auto &geometry=geometries[i];
            Impl::Draw draw{};
            if(const auto ait=animated_by_mesh.find(i); ait!=animated_by_mesh.end()) {
                const auto &rig=*ait->second;
                const size_t nverts=rig.bind_mesh.positions.size();
                std::vector<TempleDynamicVertex> dyn_verts(nverts);
                std::vector<TempleStaticVertex> static_verts(nverts);
                std::vector<uint8_t> seen(nverts,0);
                std::vector<uint32_t> indexed;
                indexed.reserve(rig.bind_mesh.triangles.size()*3);
                size_t ci=0;
                for(const auto &tri : rig.bind_mesh.triangles) {
                    for(size_t c=0;c<3;++c) {
                        const uint32_t u=tri[c];
                        indexed.push_back(u);
                        if(u<nverts && !seen[u]) {
                            const auto &gv=geometry.vertices[ci];
                            dyn_verts[u]={gv.position,gv.normal};
                            static_verts[u]={gv.tangent,gv.uv,gv.sh};
                            seen[u]=1;
                        }
                        ++ci;
                    }
                }
                draw.vertex=r.device_buffer(dyn_verts.size()*sizeof(TempleDynamicVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,dyn_verts.data());
                draw.static_vertex=r.device_buffer(static_verts.size()*sizeof(TempleStaticVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,static_verts.data());
                draw.index=r.device_buffer(indexed.size()*sizeof(uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,indexed.data());
                draw.count=uint32_t(indexed.size());
                Impl::AnimatedDraw ad{};
                ad.draw_index=i;
                ad.rig=rig;
                ad.host_vertices=std::move(dyn_verts);
                ad.staging=r.mapped_buffer(ad.host_vertices.size()*sizeof(TempleDynamicVertex),VK_BUFFER_USAGE_TRANSFER_SRC_BIT,ad.host_vertices.data());
                state->animated_draws.push_back(std::move(ad));
            } else {
                std::vector<TempleDynamicVertex> dyn_verts(geometry.vertices.size());
                std::vector<TempleStaticVertex> static_verts(geometry.vertices.size());
                for(size_t vi=0;vi<geometry.vertices.size();++vi) {
                    dyn_verts[vi]={geometry.vertices[vi].position,geometry.vertices[vi].normal};
                    static_verts[vi]={geometry.vertices[vi].tangent,geometry.vertices[vi].uv,geometry.vertices[vi].sh};
                }
                draw.vertex=r.device_buffer(dyn_verts.size()*sizeof(TempleDynamicVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,dyn_verts.data());
                draw.static_vertex=r.device_buffer(static_verts.size()*sizeof(TempleStaticVertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,static_verts.data());
                draw.index=r.device_buffer(geometry.indices.size()*sizeof(uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,geometry.indices.data());
                draw.count=uint32_t(geometry.indices.size());
            }
            const auto &material=materials[i];
            const auto color=r.texture(material.color,material.color_mips,0xFFFFFFFFu,true);
            const auto normal=r.texture(material.normal,material.normal_mips,0xFFFF8080u,false);
            const auto spec_mask=r.texture(material.spec_mask,material.spec_mask_mips,0xFFFF8000u,false);
            const bool has_color2=!material.color2_mips.empty() || preview_texture_valid(material.color2);
            const bool has_spec2=!material.spec_mask2_mips.empty() || preview_texture_valid(material.spec_mask2);
            const bool has_blend=has_color2 && (!material.blend_mips.empty() || preview_texture_valid(material.blend));
            const auto color2=has_color2 ? r.texture(material.color2,material.color2_mips,0xFFFFFFFFu,true) : color;
            const auto spec_mask2=has_spec2 ? r.texture(material.spec_mask2,material.spec_mask2_mips,0xFFFF8000u,false) : spec_mask;
            const auto blend_tex=has_blend ? r.texture(material.blend,material.blend_mips,0x00000000u,false) : color;
            draw.color_view=color.view;
            draw.spec_mask_view=spec_mask.view;
            draw.color2_view=color2.view;
            draw.spec_mask2_view=spec_mask2.view;
            draw.blend_view=blend_tex.view;
            const std::array<float,16> blend_params{
                material.blend_softness,material.blend_offset,material.blend_uv_scale,has_blend ? 1.f : 0.f,
                material.translucency_rgb[0],material.translucency_rgb[1],material.translucency_rgb[2],
                (material.translucency_rgb[0]>0.f || material.translucency_rgb[1]>0.f || material.translucency_rgb[2]>0.f) ? 1.f : 0.f,
                material.diffuse2_tint[0],material.diffuse2_tint[1],material.diffuse2_tint[2],0.f,
                material.blend_color[0],material.blend_color[1],material.blend_color[2],
                material.disable_env_spec ? 1.f : 0.f};
            static_assert(sizeof(blend_params)==64);
            const auto blend_ubo=r.buffer(64,VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,blend_params.data());
            auto da=info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
            da.descriptorPool=r.descriptor_pool;da.descriptorSetCount=1;da.pSetLayouts=&r.descriptors;
            check(vkAllocateDescriptorSets(r.device,&da,&draw.descriptor),"allocate descriptor");
            std::array<VkDescriptorImageInfo,11> image_info{{
                {r.sampler,color.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,normal.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,spec_mask.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.shadow_sampler,r.images[2].view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,color2.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,spec_mask2.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,blend_tex.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,r.ssao_blur_target.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.clamp_sampler,env_cube_img.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.shadow_sampler,r.shadow_near_img.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                {r.sampler,noise.view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}}};
            VkDescriptorBufferInfo ubo_info{state->shadow_ubo.handle,0,128};
            VkDescriptorBufferInfo blend_ubo_info{blend_ubo.handle,0,64};
            VkDescriptorBufferInfo cube_ubo_info{env_cube_ubo.handle,0,sizeof(EnvCubeUbo)};
            std::array<VkWriteDescriptorSet,14> writes{};
            for(uint32_t binding=0;binding<4;++binding) {
                writes[binding]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                writes[binding].dstSet=draw.descriptor;writes[binding].dstBinding=binding;writes[binding].descriptorCount=1;
                writes[binding].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[binding].pImageInfo=&image_info[binding];
            }
            writes[4]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[4].dstSet=draw.descriptor;writes[4].dstBinding=4;writes[4].descriptorCount=1;
            writes[4].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;writes[4].pBufferInfo=&ubo_info;
            for(uint32_t idx=0;idx<3;++idx) {
                const uint32_t binding=5+idx;
                writes[binding]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                writes[binding].dstSet=draw.descriptor;writes[binding].dstBinding=binding;writes[binding].descriptorCount=1;
                writes[binding].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[binding].pImageInfo=&image_info[4+idx];
            }
            writes[8]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[8].dstSet=draw.descriptor;writes[8].dstBinding=8;writes[8].descriptorCount=1;
            writes[8].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;writes[8].pBufferInfo=&blend_ubo_info;
            writes[9]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[9].dstSet=draw.descriptor;writes[9].dstBinding=9;writes[9].descriptorCount=1;
            writes[9].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[9].pImageInfo=&image_info[7];
            writes[10]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[10].dstSet=draw.descriptor;writes[10].dstBinding=10;writes[10].descriptorCount=1;
            writes[10].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[10].pImageInfo=&image_info[8];
            writes[11]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[11].dstSet=draw.descriptor;writes[11].dstBinding=11;writes[11].descriptorCount=1;
            writes[11].descriptorType=VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;writes[11].pBufferInfo=&cube_ubo_info;
            writes[12]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[12].dstSet=draw.descriptor;writes[12].dstBinding=12;writes[12].descriptorCount=1;
            writes[12].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[12].pImageInfo=&image_info[9];
            writes[13]=info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[13].dstSet=draw.descriptor;writes[13].dstBinding=13;writes[13].descriptorCount=1;
            writes[13].descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;writes[13].pImageInfo=&image_info[10];
            vkUpdateDescriptorSets(r.device,14,writes.data(),0,nullptr);
            auto flags=temple_material_flags(material,lights);
            if(!meshes[i].baked_radiosity.empty()) flags[1]=1.f;
            draw.push={{},material.tint,{},flags,{}};
            draws.push_back(draw);
        }
        if(!state->animated_draws.empty()) {
            std::printf("[U2 Native Vulkan] C118e animated actor rigs=%zu\n",state->animated_draws.size());
        }
        const char *fixed_exp=std::getenv("BB_NATIVE_FIXED_EXPOSURE");
        // The captured menu uses manual EV. C52 adaptation remains available for other packages.
        state->fixed_exposure=state->draw_menu_effects || (fixed_exp && std::strcmp(fixed_exp,"1")==0);
        if(!state->fixed_exposure) {
            state->luma_mid=r.image(120,68,VK_FORMAT_R16G16B16A16_SFLOAT,
                VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
            state->luma_small=r.image(16,16,VK_FORMAT_R16G16B16A16_SFLOAT,
                VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
            const std::vector<uint8_t> zeros(16*16*8,0);
            state->luma_buf=r.buffer(zeros.size(),VK_BUFFER_USAGE_TRANSFER_DST_BIT,zeros.data());
        }
        if (const char* adr7_tm = std::getenv("BB_ADR007_TONEMAP");
            adr7_tm && std::strcmp(adr7_tm, "1") == 0) {
            const auto init_ps4_post = [&] {
                if (!r.ps4_spirv15_ready) return;
                const char* gdir_env = std::getenv("BB_GAME_DIR");
                const std::string bin_psarc = (gdir_env && *gdir_env)
                    ? (std::string(gdir_env) + "/u2data/build/main/bin.psarc")
                    : std::string("C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/build/main/bin.psarc");
                const char* srt_env = std::getenv("BB_ADR007_SRT_CAPTURE");
                const char* srt_path = (srt_env && *srt_env) ? srt_env : "scratch/c116d_3371ae8d_srt.bin";
                Ps4GcnShaderBlob blob{};
                Ps4PixelCompileDesc desc{};
                Ps4RecompiledShader recomp{}, gamma{}, luma{}, fxaa_recomp{};
                const auto compile_stage = [&](uint32_t hash, uint32_t buffers, uint32_t images,
                                               Ps4RecompiledShader& result) {
                    Ps4GcnShaderBlob stage_blob{};
                    Ps4PixelCompileDesc stage_desc{};
                    const bool desc_ok = (hash == 0x749bbec9u)
                        ? u2_native_BuildPs4Fxaa749bbec9Desc(&stage_desc)
                        : u2_native_BuildPs4GammaLumaDesc(hash, &stage_desc);
                    return u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), hash, &stage_blob) &&
                        desc_ok &&
                        u2_native_RecompilePs4PixelShader(stage_blob, stage_desc, &result) && result.valid &&
                        result.num_buffers == buffers && result.num_images == images && result.num_samplers == 1;
                };
                constexpr VkImageUsageFlags color_sample =
                    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
                VkImageFormatProperties gamma_limits{};
                VkFormatProperties unorm_properties{};
                vkGetPhysicalDeviceFormatProperties(r.physical, VK_FORMAT_R8G8B8A8_UNORM, &unorm_properties);
                if (!(unorm_properties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) ||
                    vkGetPhysicalDeviceImageFormatProperties(r.physical, VK_FORMAT_R8G8B8A8_SRGB,
                        VK_IMAGE_TYPE_2D, VK_IMAGE_TILING_OPTIMAL, color_sample,
                        VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT, &gamma_limits) != VK_SUCCESS ||
                    gamma_limits.maxExtent.width < width || gamma_limits.maxExtent.height < height ||
                    !std::filesystem::exists(bin_psarc) ||
                    !u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), 0x3371ae8du, &blob) ||
                    !u2_native_LoadPs4Tonemap3371ae8dDesc(srt_path, &desc) ||
                    !u2_native_RecompilePs4PixelShader(blob, desc, &recomp) || !recomp.valid ||
                    recomp.num_buffers != 2 || recomp.num_images != 6 || recomp.num_samplers != 2 ||
                    !compile_stage(0x484cdbf5u, 1, 3, gamma) ||
                    !compile_stage(0x6bd1e015u, 0, 1, luma) ||
                    !compile_stage(0x749bbec9u, 1, 1, fxaa_recomp)) {
                    return;
                }

                const VkShaderModule ps4_vs = r.ps4_post_module(ps4_fullscreen_vert_spv);
                const VkShaderModule ps4_fs = r.ps4_post_module(recomp.spirv);

                std::array<VkDescriptorSetLayoutBinding, 10> pbinds{};
                for (uint32_t i = 0; i < 10; ++i) {
                    pbinds[i].binding = i; pbinds[i].descriptorCount = 1;
                    pbinds[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
                    pbinds[i].descriptorType = (i < 2) ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                                             : (i < 8) ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
                                                       : VK_DESCRIPTOR_TYPE_SAMPLER;
                }
                auto dsl_ci = info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
                dsl_ci.bindingCount = static_cast<uint32_t>(pbinds.size()); dsl_ci.pBindings = pbinds.data();
                check(vkCreateDescriptorSetLayout(r.device, &dsl_ci, nullptr, &r.ps4_post_descriptors), "ps4 #48 dsl");
                const VkPushConstantRange pcr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
                auto pl_ci = info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
                pl_ci.setLayoutCount = 1; pl_ci.pSetLayouts = &r.ps4_post_descriptors;
                pl_ci.pushConstantRangeCount = 1; pl_ci.pPushConstantRanges = &pcr;
                check(vkCreatePipelineLayout(r.device, &pl_ci, nullptr, &r.ps4_post_layout), "ps4 #48 layout");

                r.create_ps4_post_pipeline(ps4_vs, ps4_fs, r.ps4_post_layout, r.post_pass, r.ps4_post_pipeline);

                // C36 captured constants: bloom (bit 1) + DoF (bit 2) + exposure/tonemap/gamma (bit 4) -> flags = 7.
                std::array<uint32_t, 112> cbuf{};
                auto put_f = [&](size_t idx, float val) { cbuf[idx] = std::bit_cast<uint32_t>(val); };
                put_f(0, 0.909429967f);
                put_f(1, 4.13531399f);
                put_f(4, 1.01335371f);
                put_f(5, -0.858017385f);
                put_f(6, -4.19053602f);
                put_f(21, float(bloom_lod2.width));
                put_f(22, float(bloom_lod2.height));
                put_f(23, 2.5f);
                put_f(25, 1.0f);
                put_f(26, 0.0f);
                put_f(27, 1.20000005f);
                put_f(35, 0.0f);
                put_f(36, 1.0f); put_f(37, 1.0f); put_f(38, 1.0f);
                put_f(40, 0.0f); put_f(41, 0.0f); put_f(42, 0.0f);
                put_f(76, 0.0f);
                put_f(108, 0.0f);
                cbuf[88] = 1u | 2u | 4u;
                cbuf[90] = 0x3a088889u; // C36 reciprocal width
                cbuf[91] = 0x3a72b9d6u; // C36 reciprocal height
                std::array<uint32_t, 4> ebuf{std::bit_cast<uint32_t>(captured_menu_exposure()), 0u, 0u, 0u};
                state->ps4_post_ssbo1 = r.buffer(sizeof(cbuf), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, cbuf.data());
                state->ps4_post_ssbo2 = r.buffer(sizeof(ebuf), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, ebuf.data());

                const std::array<float, 4> zeros{0.f, 0.f, 0.f, 0.f};
                const auto stg_zero = r.buffer(sizeof(zeros), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, zeros.data());
                const auto dummy2d = r.image(1, 1, VK_FORMAT_R8G8B8A8_UNORM,
                    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
                auto& lut3d = r.images.emplace_back();
                auto lci = info<VkImageCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
                lci.imageType = VK_IMAGE_TYPE_3D; lci.format = VK_FORMAT_R8G8B8A8_UNORM; lci.extent = {1, 1, 1};
                lci.mipLevels = 1; lci.arrayLayers = 1; lci.samples = VK_SAMPLE_COUNT_1_BIT;
                lci.tiling = VK_IMAGE_TILING_OPTIMAL; lci.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
                check(vkCreateImage(r.device, &lci, nullptr, &lut3d.handle), "ps4 #48 lut3d");
                VkMemoryRequirements lreq{};
                vkGetImageMemoryRequirements(r.device, lut3d.handle, &lreq);
                auto lai = info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
                lai.allocationSize = lreq.size;
                lai.memoryTypeIndex = r.memory_type(lreq.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                check(vkAllocateMemory(r.device, &lai, nullptr, &lut3d.memory), "ps4 #48 lut3d mem");
                check(vkBindImageMemory(r.device, lut3d.handle, lut3d.memory, 0), "ps4 #48 lut3d bind");
                auto lvi = info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
                lvi.image = lut3d.handle; lvi.viewType = VK_IMAGE_VIEW_TYPE_3D; lvi.format = VK_FORMAT_R8G8B8A8_UNORM;
                lvi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                check(vkCreateImageView(r.device, &lvi, nullptr, &lut3d.view), "ps4 #48 lut3d view");

                auto init_1x1 = [&](VkImage img) {
                    r.transition(img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                    VkBufferImageCopy c{};
                    c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                    c.imageExtent = {1, 1, 1};
                    vkCmdCopyBufferToImage(r.command, stg_zero.handle, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
                    r.transition(img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                };
                init_1x1(dummy2d.handle);
                init_1x1(lut3d.handle);

                std::array<VkDescriptorPoolSize, 3> psizes{{
                    {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
                    {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 6},
                    {VK_DESCRIPTOR_TYPE_SAMPLER, 2},
                }};
                auto dp_ci = info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
                dp_ci.maxSets = 1; dp_ci.poolSizeCount = static_cast<uint32_t>(psizes.size()); dp_ci.pPoolSizes = psizes.data();
                check(vkCreateDescriptorPool(r.device, &dp_ci, nullptr, &r.ps4_post_pool), "ps4 #48 dpool");
                auto da = info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
                da.descriptorPool = r.ps4_post_pool; da.descriptorSetCount = 1; da.pSetLayouts = &r.ps4_post_descriptors;
                check(vkAllocateDescriptorSets(r.device, &da, &state->ps4_post_ds), "ps4 #48 dset");

                auto coc_vi = info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
                coc_vi.image = r.dof_a.handle; coc_vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
                coc_vi.format = VK_FORMAT_R16G16B16A16_SFLOAT;
                coc_vi.components = {VK_COMPONENT_SWIZZLE_A, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ZERO, VK_COMPONENT_SWIZZLE_ONE};
                coc_vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                check(vkCreateImageView(r.device, &coc_vi, nullptr, &r.ps4_dof_coc_view), "ps4 #48 dof coc view");

                const std::array<VkDescriptorBufferInfo, 2> binfo{{
                    {state->ps4_post_ssbo1.handle, 0, sizeof(cbuf)},
                    {state->ps4_post_ssbo2.handle, 0, sizeof(ebuf)},
                }};
                const std::array<VkDescriptorImageInfo, 8> iinfo{{
                    {VK_NULL_HANDLE, r.images[3].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {VK_NULL_HANDLE, r.dof_b.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {VK_NULL_HANDLE, r.ps4_dof_coc_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {VK_NULL_HANDLE, r.images[6].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {VK_NULL_HANDLE, lut3d.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {VK_NULL_HANDLE, dummy2d.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                    {r.clamp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                    {r.clamp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                }};
                std::array<VkWriteDescriptorSet, 10> pwrites{};
                for (uint32_t i = 0; i < 10; ++i) {
                    pwrites[i] = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                    pwrites[i].dstSet = state->ps4_post_ds; pwrites[i].dstBinding = i; pwrites[i].descriptorCount = 1;
                    pwrites[i].descriptorType = pbinds[i].descriptorType;
                    if (i < 2) pwrites[i].pBufferInfo = &binfo[i];
                    else pwrites[i].pImageInfo = &iinfo[i - 2];
                }
                vkUpdateDescriptorSets(r.device, static_cast<uint32_t>(pwrites.size()), pwrites.data(), 0, nullptr);

                VkAttachmentDescription attachment{};
                attachment.format = VK_FORMAT_R8G8B8A8_SRGB;
                attachment.samples = VK_SAMPLE_COUNT_1_BIT;
                attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
                attachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                attachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                attachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                attachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                const VkAttachmentReference color{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
                VkSubpassDescription subpass{};
                subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
                subpass.colorAttachmentCount = 1;
                subpass.pColorAttachments = &color;
                const VkSubpassDependency sample_after{
                    0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    VK_ACCESS_SHADER_READ_BIT, 0};
                auto pass_info = info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
                pass_info.attachmentCount = 1;
                pass_info.pAttachments = &attachment;
                pass_info.subpassCount = 1;
                pass_info.pSubpasses = &subpass;
                pass_info.dependencyCount = 1;
                pass_info.pDependencies = &sample_after;
                check(vkCreateRenderPass(r.device, &pass_info, nullptr, &r.ps4_gamma_pass), "create PS4 #51 pass");
                const auto gamma_target = r.image(width, height, attachment.format, color_sample,
                    VK_IMAGE_ASPECT_COLOR_BIT, 1, VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT);
                const auto luma_target = r.image(width, height, VK_FORMAT_R8G8B8A8_UNORM,
                    color_sample, VK_IMAGE_ASPECT_COLOR_BIT);

                // FXAA writes directly to the viewer's UNORM display target. Expose
                // the stored sRGB bytes to #52 so its luma is perceptual as well.
                auto view_usage = info<VkImageViewUsageCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_USAGE_CREATE_INFO);
                view_usage.usage = VK_IMAGE_USAGE_SAMPLED_BIT;
                auto view = info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
                view.pNext = &view_usage;
                view.image = gamma_target.handle;
                view.viewType = VK_IMAGE_VIEW_TYPE_2D;
                view.format = VK_FORMAT_R8G8B8A8_UNORM;
                view.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                check(vkCreateImageView(r.device, &view, nullptr, &r.ps4_gamma_sample_view), "create PS4 #52 source view");

                // The viewer supplies a zero distortion field and leaves the
                // motion blur composition bit clear (C88 bit 8).
                const auto no_distortion = r.image(1, 1, VK_FORMAT_R16G16B16A16_SFLOAT,
                    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
                init_1x1(no_distortion.handle);
                const std::array gamma_inputs{no_distortion.view, r.tonemap_target.view, dummy2d.view};
                r.create_ps4_post_stage(r.ps4_gamma, r.ps4_gamma_pass, gamma_target.view,
                    ps4_vs, gamma, gamma_inputs, &state->ps4_post_ssbo1);
                const std::array luma_inputs{r.ps4_gamma_sample_view};
                r.create_ps4_post_stage(r.ps4_luma, r.post_pass, luma_target.view, ps4_vs, luma, luma_inputs);

                // #53 FXAA (0x749bbec9) outputs luma in alpha; clear alpha to 1.0 and write RGB only
                // so the display target stays opaque without altering the PS4 shader.
                VkAttachmentDescription fxaa_att = attachment;
                fxaa_att.format = VK_FORMAT_R8G8B8A8_UNORM;
                fxaa_att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
                fxaa_att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
                const VkSubpassDependency transfer_after{
                    0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                    VK_ACCESS_TRANSFER_READ_BIT, 0};
                auto fxaa_rp_info = pass_info;
                fxaa_rp_info.pAttachments = &fxaa_att;
                fxaa_rp_info.pDependencies = &transfer_after;
                check(vkCreateRenderPass(r.device, &fxaa_rp_info, nullptr, &r.ps4_fxaa_pass), "create PS4 #53 FXAA pass");
                const std::array<float, 5> fxaa_consts{
                    1.f / float(width), 1.f / float(height), 0.75f, 0.166f, 0.0833f};
                const auto fxaa_ssbo = r.buffer(sizeof(fxaa_consts), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, fxaa_consts.data());
                const std::array fxaa_inputs{luma_target.view};
                r.create_ps4_post_stage(r.ps4_fxaa, r.ps4_fxaa_pass, r.images[0].view, ps4_vs, fxaa_recomp,
                    fxaa_inputs, &fxaa_ssbo,
                    VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT);

                alloc_post_ds(r.bloom_descriptors, state->ps4_fxaa_ds);
                write_1(state->ps4_fxaa_ds, luma_target.view);
                state->ps4_post_active = true;

                if (!state->draw_menu_effects) return;
                const auto init_ps4_fog = [&] {
                    Ps4GcnShaderBlob fog_blob{};
                    Ps4PixelCompileDesc fog_desc{};
                    Ps4RecompiledShader fog{};
                    if (!u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), 0x84adaaeau, &fog_blob) ||
                        fog_blob.code_bytes != 616 ||
                        !u2_native_BuildPs4Fog84adaaeaDesc(&fog_desc) ||
                        !u2_native_RecompilePs4PixelShader(fog_blob, fog_desc, &fog) || !fog.valid ||
                        fog.num_buffers != 1 || fog.num_images != 2 || fog.num_samplers != 2) {
                        return;
                    }

                    // C36 draw 82, V0[0..71], kept as captured float32 bits.
                    constexpr std::array<uint32_t, 72> fog_constants{
                        0xbf446f8a, 0x3edcfd7c, 0x3f800193, 0xbe75c595,
                        0x3f63b57d, 0xbe487ac9, 0x3ed366c0, 0xc29cc505,
                        0x32800000, 0x3f675045, 0x3edb5cf3, 0x41d73055,
                        0xbee9f676, 0xbec31eef, 0x3f4dc02a, 0xc1ed0831,
                        0xc29cc505, 0x41d73055, 0xc1ed0831, 0x3f800000,
                        0x3d3f9016, 0xbeef740c, 0x3da9d973, 0xbf294c68,
                        0x42200000, 0x00000000, 0xbf45c794, 0xc2a717b4,
                        0x40266666, 0x40300000, 0x3fc00000, 0x40c00000,
                        0x00000000, 0x00000000, 0x00000000, 0x00000000,
                        0x00000000, 0x00000000, 0x00000000, 0x00000000,
                        0x3e4ccccd, 0x3f4ccccd, 0x3e4ccccd, 0x3f4ccccd,
                        0x00000000, 0x00000000, 0x00000000, 0x00000000,
                        0x3c0331d1, 0x80000000, 0xba0f3f83, 0x3f800000,
                        0x3f666666, 0x3dccccd0, 0x00000000, 0x00000000,
                        0x3ea8a86d, 0x3e9e9e1b, 0x3e7cfd4c, 0x3f800000,
                        0x00000000, 0x00000000, 0x00000000, 0x00000000,
                        0x00000000, 0x00000000, 0x00000000, 0x00000000,
                        0x3f800000, 0x3f800000, 0x00000000, 0x00000000,
                    };
                    const auto fog_ssbo = r.buffer(sizeof(fog_constants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                        fog_constants.data());
                    const auto mask = r.image(1, 1, VK_FORMAT_R16G16B16A16_SFLOAT,
                        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
                    r.transition(mask.handle, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                    const VkClearColorValue white{{1.f, 1.f, 1.f, 1.f}};
                    const VkImageSubresourceRange mask_range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                    vkCmdClearColorImage(r.command, mask.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &white, 1, &mask_range);
                    r.transition(mask.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                        VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);

                    auto depth_sampler = info<VkSamplerCreateInfo>(VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO);
                    depth_sampler.magFilter = depth_sampler.minFilter = VK_FILTER_NEAREST;
                    depth_sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
                    depth_sampler.addressModeU = depth_sampler.addressModeV = depth_sampler.addressModeW =
                        VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
                    check(vkCreateSampler(r.device, &depth_sampler, nullptr, &r.ps4_fog_depth_sampler), "create PS4 #29 depth sampler");

                    VkImageView fog_mask_view = mask.view;
                    Ps4GcnShaderBlob noise_blob{};
                    Ps4PixelCompileDesc noise_desc{};
                    Ps4RecompiledShader fog_noise{};
                    if (u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), 0xe743d3d2u, &noise_blob) &&
                        noise_blob.code_bytes == 1152 &&
                        u2_native_BuildPs4FogNoiseE743d3d2Desc(&noise_desc) &&
                        u2_native_RecompilePs4PixelShader(noise_blob, noise_desc, &fog_noise) && fog_noise.valid &&
                        fog_noise.num_buffers == 1 && fog_noise.num_images == 2 && fog_noise.num_samplers == 2) {
                        // C114 draw 81, V0[0..47] (192 B), kept as captured float32 bits.
                        constexpr std::array<uint32_t, 48> fog_noise_constants{
                            0xbf446f8a, 0x3edcfd7c, 0x3f800193, 0xbe75c595,
                            0x3f63b57d, 0xbe487ac9, 0x3ed366c0, 0xc29cc505,
                            0x32800000, 0x3f675045, 0x3edb5cf3, 0x41d73055,
                            0xbee9f676, 0xbec31eef, 0x3f4dc02a, 0xc1ed0831,
                            0x3c2d7e15, 0xbb18bf12, 0x3ba11155, 0xbf636e34,
                            0x2f8ad8f3, 0x3c7aea99, 0x3bedf403, 0x3f050607,
                            0xbbedad2a, 0xbbc637cd, 0x3c51043a, 0xbed23e63,
                            0x3d610e10, 0x3d5d67c9, 0x3d58b836, 0x00000000,
                            0x3f1ea0f6, 0x3e501339, 0x3e4babe0, 0x00000000,
                            0x42200000, 0x00000000, 0xbf45c794, 0xc2a717b4,
                            0x40266666, 0x40300000, 0x3fc00000, 0x40c00000,
                            0x3f800000, 0x3f800000, 0x00000000, 0x00000000,
                        };
                        const auto fog_noise_ssbo = r.buffer(sizeof(fog_noise_constants),
                            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, fog_noise_constants.data());
                        const VkExtent2D noise_extent{width / 4, height / 4};
                        const auto fog_noise_target = r.image(noise_extent.width, noise_extent.height,
                            VK_FORMAT_R16G16B16A16_SFLOAT, color_sample, VK_IMAGE_ASPECT_COLOR_BIT);
                        r.transition(fog_noise_target.handle, VK_IMAGE_LAYOUT_UNDEFINED,
                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, 0, VK_ACCESS_SHADER_READ_BIT,
                            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                        VkImageView perlin_noise_view = noise.view;
                        const std::string fog_perlin_dds = (gdir_env && *gdir_env)
                            ? (std::string(gdir_env) + "/u2data/data/post/textured-fog-alpha.dds")
                            : std::string("C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/data/post/textured-fog-alpha.dds");
                        std::vector<U2NativeTexturePixels> perlin_mips;
                        if (u2_native_LoadUncompressedDds32FromFile(&perlin_mips, fog_perlin_dds.c_str()) &&
                            !perlin_mips.empty()) {
                            const uint32_t pmips = static_cast<uint32_t>(perlin_mips.size());
                            std::vector<uint32_t> perlin_pixels;
                            std::vector<VkBufferImageCopy> perlin_copies;
                            perlin_copies.reserve(pmips);
                            for (uint32_t mip = 0; mip < pmips; ++mip) {
                                const auto& level = perlin_mips[mip];
                                VkBufferImageCopy copy{};
                                copy.bufferOffset = perlin_pixels.size() * sizeof(uint32_t);
                                copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, mip, 0, 1};
                                copy.imageExtent = {level.width, level.height, 1};
                                perlin_copies.push_back(copy);
                                perlin_pixels.insert(perlin_pixels.end(), level.rgba.begin(), level.rgba.end());
                            }
                            const auto perlin_img = r.image(perlin_mips[0].width, perlin_mips[0].height,
                                VK_FORMAT_R8G8B8A8_UNORM,
                                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                                VK_IMAGE_ASPECT_COLOR_BIT, pmips);
                            const auto perlin_upload = r.buffer(perlin_pixels.size() * sizeof(uint32_t),
                                VK_BUFFER_USAGE_TRANSFER_SRC_BIT, perlin_pixels.data());
                            r.transition(perlin_img.handle, VK_IMAGE_LAYOUT_UNDEFINED,
                                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
                                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, pmips);
                            vkCmdCopyBufferToImage(r.command, perlin_upload.handle, perlin_img.handle,
                                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, pmips, perlin_copies.data());
                            r.transition(perlin_img.handle, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
                                VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, pmips);
                            perlin_noise_view = perlin_img.view;
                            std::printf("[U2 Native Vulkan] ADR-007 PS4 #24 Perlin noise loaded: %ux%u mips=%u (textured-fog-alpha.dds)\n",
                                perlin_mips[0].width, perlin_mips[0].height, pmips);
                        } else {
                            std::printf("[U2 Native Vulkan] ADR-007 PS4 #24 Perlin noise DDS unavailable (%s), falling back to fog-trans.tga\n",
                                fog_perlin_dds.c_str());
                        }
                        const std::array noise_inputs{r.images[1].view, perlin_noise_view};
                        r.create_ps4_post_stage(r.ps4_fog_noise, r.bloom_clear_pass, fog_noise_target.view,
                            ps4_vs, fog_noise, noise_inputs, &fog_noise_ssbo,
                            VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                            r.ps4_fog_depth_sampler, false, noise_extent, r.sampler);
                        fog_mask_view = fog_noise_target.view;
                        state->ps4_fog_noise_active = true;
                    }

                    const std::array fog_inputs{r.images[1].view, fog_mask_view};
                    r.create_ps4_post_stage(r.ps4_fog, r.godrays_resolve_pass, r.images[3].view,
                        ps4_vs, fog, fog_inputs, &fog_ssbo,
                        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                        r.ps4_fog_depth_sampler, true);
                    state->ps4_fog_active = true;
                };
                try {
                    init_ps4_fog();
                } catch (const std::runtime_error& error) {
                    std::printf("[U2 Native Vulkan] ADR-007 PS4 #29 fog initialization failed: %s\n", error.what());
                }
                if (!state->ps4_fog_active) {
                    std::printf("[U2 Native Vulkan] ADR-007 PS4 #29 fog unavailable, using temple.frag\n");
                }
                const auto init_ps4_opaque_baked = [&]() {
                    const std::string main_dir = bin_psarc.substr(0, bin_psarc.rfind('/'));
                    const std::string temple_pak = main_dir + "/pak22/ps4/menu-temple.pak";
                    const std::string banner_pak = main_dir + "/actor27/ps4/temple-cloth-banner-single.pak";
                    const std::string vine_pak = main_dir + "/actor27/ps4/title-vine-d.pak";
                    struct ShaderMatch { uint32_t hash{0}; const std::string* pak{nullptr}; bool is_actor_sh{false}; };
                    auto shader_for_mesh = [&](const std::string& name) -> ShaderMatch {
                        if (name == "menu-temple.Prototype0.Submesh10" ||
                            name == "menu-temple.Prototype0.Submesh14" ||
                            name == "menu-temple.Prototype0.Submesh4" ||
                            name == "menu-temple.Prototype0.Submesh12" ||
                            name == "menu-temple.Prototype0.Submesh1" ||
                            name == "menu-temple.Prototype0.Submesh27" ||
                            name == "menu-temple.Prototype0.Submesh2") return {0x55af766bu, &temple_pak, false};
                        if (name == "menu-temple.Prototype0.Submesh21") return {0xf1ef5c58u, &temple_pak, false};
                        if (name == "menu-temple.Prototype0.Submesh25" ||
                            name == "menu-temple.Prototype0.Submesh35") return {0x56f7ad4cu, &temple_pak, false};
                        if (name == "menu-temple.Prototype0.Submesh0") return {0x6d84e189u, &temple_pak, false};
                        if (name == "menu-temple.Prototype0.Submesh26") return {0x8bfd9667u, &temple_pak, false};
                        if (name == "menu-temple.Prototype0.Submesh36") return {0xc215c20du, &temple_pak, false};
                        if (name.rfind("temple-cloth-banner-single.", 0) == 0) return {0x617ebf88u, &banner_pak, true};
                        if (name.rfind("title-vine-d.", 0) == 0) return {0xa3abc74eu, &vine_pak, true};
                        return {};
                    };
                    struct MatchedDraw { size_t index; uint32_t hash; const std::string* pak; bool is_actor_sh; };
                    std::vector<MatchedDraw> matched;
                    for (size_t di = 0; di < meshes.size(); ++di) {
                        if (const auto sm = shader_for_mesh(meshes[di].name); sm.hash != 0u) {
                            matched.push_back({di, sm.hash, sm.pak, sm.is_actor_sh});
                        }
                    }
                    if (matched.empty()) return;

                    VkDescriptorSetLayoutBinding vbind{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
                    auto vdsl = info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
                    vdsl.bindingCount = 1; vdsl.pBindings = &vbind;
                    check(vkCreateDescriptorSetLayout(r.device, &vdsl, nullptr, &r.ps4_opaque_vs_ds_layout),
                        "create PS4 opaque set1 layout");

                    const VkShaderModule ovs_baked = r.ps4_post_module(
                        std::span<const uint32_t>(ps4_opaque_55af766b_vertex_spv, std::size(ps4_opaque_55af766b_vertex_spv)));
                    const VkShaderModule ovs_flags = r.ps4_post_module(
                        std::span<const uint32_t>(ps4_flags_8bfd9667_vertex_spv, std::size(ps4_flags_8bfd9667_vertex_spv)));
                    const VkShaderModule ovs_vine = r.ps4_post_module(
                        std::span<const uint32_t>(ps4_actor_a3abc74e_vertex_spv, std::size(ps4_actor_a3abc74e_vertex_spv)));
                    const VkShaderModule ovs_banner = r.ps4_post_module(
                        std::span<const uint32_t>(ps4_actor_617ebf88_vertex_spv, std::size(ps4_actor_617ebf88_vertex_spv)));
                    const std::array<VkVertexInputBindingDescription, 2> vbinds{{
                        {0, sizeof(TempleDynamicVertex), VK_VERTEX_INPUT_RATE_VERTEX},
                        {1, sizeof(TempleStaticVertex), VK_VERTEX_INPUT_RATE_VERTEX},
                    }};
                    std::array<VkVertexInputAttributeDescription, 13> vattrs{};
                    vattrs[0] = {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(TempleDynamicVertex, position)};
                    vattrs[1] = {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(TempleDynamicVertex, normal)};
                    vattrs[2] = {2, 1, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(TempleStaticVertex, tangent)};
                    vattrs[3] = {3, 1, VK_FORMAT_R32G32_SFLOAT, offsetof(TempleStaticVertex, uv)};
                    for (uint32_t k = 0; k < 9; ++k) {
                        vattrs[4 + k] = {4 + k, 1, VK_FORMAT_R32G32B32A32_SFLOAT,
                            static_cast<uint32_t>(offsetof(TempleStaticVertex, sh) + k * sizeof(std::array<float, 4>))};
                    }
                    auto ovi = info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
                    ovi.vertexBindingDescriptionCount = 2; ovi.pVertexBindingDescriptions = vbinds.data();
                    ovi.vertexAttributeDescriptionCount = 13; ovi.pVertexAttributeDescriptions = vattrs.data();
                    auto oia = info<VkPipelineInputAssemblyStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);
                    oia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
                    const VkViewport ovp_rect{0, 0, float(width), float(height), 0.f, 1.f};
                    const VkRect2D osc_rect{{0, 0}, {width, height}};
                    auto ovp = info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
                    ovp.viewportCount = 1; ovp.pViewports = &ovp_rect; ovp.scissorCount = 1; ovp.pScissors = &osc_rect;
                    auto ors = info<VkPipelineRasterizationStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
                    ors.polygonMode = VK_POLYGON_MODE_FILL; ors.cullMode = VK_CULL_MODE_NONE; ors.lineWidth = 1.f;
                    auto oms = info<VkPipelineMultisampleStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
                    oms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
                    // PS4 #21 uses zprepass depth (LOAD) with EQUAL compare and depthWrite=FALSE for exact alpha cutout.
                    auto ods = info<VkPipelineDepthStencilStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
                    ods.depthTestEnable = VK_TRUE; ods.depthWriteEnable = VK_FALSE; ods.depthCompareOp = VK_COMPARE_OP_EQUAL;
                    VkPipelineColorBlendAttachmentState ocba{};
                    ocba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
                    auto ocb = info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
                    ocb.attachmentCount = 1; ocb.pAttachments = &ocba;

                    struct SigLayout { VkDescriptorSetLayout ds_layout{}; VkPipelineLayout pipe_layout{}; };
                    std::unordered_map<uint64_t, SigLayout> sig_layouts;
                    auto get_sig_layout = [&](uint32_t nimg, uint32_t nsamp) -> SigLayout {
                        const uint64_t key = (uint64_t(nimg) << 32) | nsamp;
                        if (auto it = sig_layouts.find(key); it != sig_layouts.end()) return it->second;
                        std::vector<VkDescriptorSetLayoutBinding> binds;
                        binds.reserve(1 + nimg + nsamp);
                        binds.push_back({0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
                        for (uint32_t b = 1; b <= nimg; ++b)
                            binds.push_back({b, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
                        for (uint32_t s = 0; s < nsamp; ++s)
                            binds.push_back({1u + nimg + s, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr});
                        SigLayout sl{};
                        auto dsl = info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
                        dsl.bindingCount = static_cast<uint32_t>(binds.size());
                        dsl.pBindings = binds.data();
                        check(vkCreateDescriptorSetLayout(r.device, &dsl, nullptr, &sl.ds_layout), "create PS4 opaque ds layout");
                        r.ps4_opaque_ds_layouts.push_back(sl.ds_layout);
                        std::array<VkDescriptorSetLayout, 2> sets{sl.ds_layout, r.ps4_opaque_vs_ds_layout};
                        VkPushConstantRange pcr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
                        auto pl = info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
                        pl.setLayoutCount = 2; pl.pSetLayouts = sets.data();
                        pl.pushConstantRangeCount = 1; pl.pPushConstantRanges = &pcr;
                        check(vkCreatePipelineLayout(r.device, &pl, nullptr, &sl.pipe_layout), "create PS4 opaque pipe layout");
                        r.ps4_opaque_layouts.push_back(sl.pipe_layout);
                        sig_layouts[key] = sl;
                        return sl;
                    };

                    struct CompiledBaked {
                        VkPipeline pipeline{};
                        VkPipelineLayout pipe_layout{};
                        VkDescriptorSetLayout ds_layout{};
                        uint32_t num_images{0}, num_samplers{0};
                        Ps4GcnShaderBlob blob;
                    };
                    std::unordered_map<uint32_t, CompiledBaked> by_hash;
                    for (const auto& m : matched) {
                        if (by_hash.count(m.hash)) continue;
                        Ps4GcnShaderBlob blob{};
                        Ps4PixelCompileDesc desc{};
                        Ps4RecompiledShader ps{};
                        const std::array<std::array<float, 4>, 9> zero_sh{};
                        const bool desc_ok = m.is_actor_sh
                            ? u2_native_BuildPs4ActorShDesc(m.hash, zero_sh, &desc)
                            : u2_native_BuildPs4BakedOpaqueDesc(m.hash, {}, &desc);
                        if (!u2_native_ExtractOrbShdrFromFile(m.pak->c_str(), m.hash, &blob) ||
                            !desc_ok ||
                            !u2_native_RecompilePs4PixelShader(blob, desc, &ps) ||
                            !ps.valid || ps.num_buffers != 1 ||
                            (ps.num_images != 7 && ps.num_images != 10 && ps.num_images != 11)) {
                            continue;
                        }
                        const auto sl = get_sig_layout(ps.num_images, ps.num_samplers);
                        const VkShaderModule ofs = r.ps4_post_module(ps.spirv);
                        const VkShaderModule vs_mod = (m.hash == 0x617ebf88u) ? ovs_banner
                            : (m.hash == 0xa3abc74eu) ? ovs_vine
                            : (m.hash == 0x8bfd9667u) ? ovs_flags : ovs_baked;
                        std::array<VkPipelineShaderStageCreateInfo, 2> ostages{};
                        ostages[0] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
                        ostages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; ostages[0].module = vs_mod; ostages[0].pName = "main";
                        ostages[1] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
                        ostages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; ostages[1].module = ofs; ostages[1].pName = "main";
                        auto ods_cur = ods;
                        // Opaque meshes use LESS_OR_EQUAL; alpha-cutout shaders (flags/leaves) use EQUAL with invariant gl_Position.
                        const bool needs_equal = (m.hash == 0x8bfd9667u || m.hash == 0xa3abc74eu);
                        ods_cur.depthCompareOp = needs_equal ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_LESS_OR_EQUAL;
                        auto ogp = info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
                        ogp.stageCount = 2; ogp.pStages = ostages.data();
                        ogp.pVertexInputState = &ovi; ogp.pInputAssemblyState = &oia;
                        ogp.pViewportState = &ovp; ogp.pRasterizationState = &ors;
                        ogp.pMultisampleState = &oms; ogp.pDepthStencilState = &ods_cur;
                        ogp.pColorBlendState = &ocb; ogp.layout = sl.pipe_layout; ogp.renderPass = r.pass;
                        VkPipeline pipe{};
                        check(vkCreateGraphicsPipelines(r.device, VK_NULL_HANDLE, 1, &ogp, nullptr, &pipe),
                            "create PS4 baked opaque pipeline");
                        r.ps4_opaque_pipelines.push_back(pipe);
                        by_hash[m.hash] = {pipe, sl.pipe_layout, sl.ds_layout, ps.num_images, ps.num_samplers, std::move(blob)};
                    }
                    if (by_hash.empty()) return;

                    // 1x1 zero FP16 texture for inactive #14 reflection and #13 spec, plus 1x1 0.5 neutral detail map.
                    const std::array<uint16_t, 4> zero_px{0, 0, 0, 0};
                    const auto zero_stg = r.buffer(sizeof(zero_px), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, zero_px.data());
                    const auto zero_img = r.image(1, 1, VK_FORMAT_R16G16B16A16_SFLOAT,
                        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
                    const uint32_t neutral_px = 0x80808080u;
                    const auto neutral_stg = r.buffer(sizeof(neutral_px), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, &neutral_px);
                    const auto neutral_img = r.image(1, 1, VK_FORMAT_R8G8B8A8_UNORM,
                        VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
                    auto upload_1x1 = [&](VkImage dst, VkBuffer src) {
                        r.transition(dst, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                            0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                        VkBufferImageCopy c{};
                        c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                        c.imageExtent = {1, 1, 1};
                        vkCmdCopyBufferToImage(r.command, src, dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
                        r.transition(dst, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                    };
                    upload_1x1(zero_img.handle, zero_stg.handle);
                    upload_1x1(neutral_img.handle, neutral_stg.handle);

                    const uint32_t nd = static_cast<uint32_t>(matched.size());
                    const std::array<VkDescriptorPoolSize, 4> psizes{{
                        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nd},
                        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, nd * 11u},
                        {VK_DESCRIPTOR_TYPE_SAMPLER, nd * 2u},
                        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1u},
                    }};
                    auto opool = info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
                    opool.maxSets = nd + 1u;
                    opool.poolSizeCount = static_cast<uint32_t>(psizes.size());
                    opool.pPoolSizes = psizes.data();
                    check(vkCreateDescriptorPool(r.device, &opool, nullptr, &r.ps4_opaque_pool),
                        "create PS4 opaque descriptor pool");

                    state->ps4_opaque_vs_ubo = r.mapped_buffer(96, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT);
                    auto vda = info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
                    vda.descriptorPool = r.ps4_opaque_pool; vda.descriptorSetCount = 1;
                    vda.pSetLayouts = &r.ps4_opaque_vs_ds_layout;
                    check(vkAllocateDescriptorSets(r.device, &vda, &state->ps4_opaque_vs_ds),
                        "allocate PS4 opaque VS descriptor");
                    VkDescriptorBufferInfo vbi{state->ps4_opaque_vs_ubo.handle, 0, 96};
                    auto vwr = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                    vwr.dstSet = state->ps4_opaque_vs_ds; vwr.dstBinding = 0; vwr.descriptorCount = 1;
                    vwr.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER; vwr.pBufferInfo = &vbi;
                    vkUpdateDescriptorSets(r.device, 1, &vwr, 0, nullptr);

                    const uint32_t sun_tag = std::bit_cast<uint32_t>(89.1389923f);
                    const uint32_t cam_tag = std::bit_cast<uint32_t>(-78.2667007f);
                    uint32_t bound_count = 0;
                    for (const auto& m : matched) {
                        const auto it = by_hash.find(m.hash);
                        if (it == by_hash.end()) continue;
                        const auto& cb = it->second;
                        const auto& mat = materials[m.index];
                        Ps4PixelCompileDesc ddesc{};
                        Ps4RecompiledShader dps{};
                        bool ddesc_ok = false;
                        if (m.is_actor_sh) {
                            const auto& sh_bands = geometries[m.index].vertices.empty()
                                ? std::array<std::array<float, 4>, 9>{}
                                : geometries[m.index].vertices[0].sh;
                            ddesc_ok = u2_native_BuildPs4ActorShDesc(m.hash, sh_bands, &ddesc);
                        } else {
                            Ps4BakedMaterialParams mp{};
                            mp.diffuse2_tint = mat.diffuse2_tint;
                            mp.blend_color = mat.blend_color;
                            mp.translucency_rgb = mat.translucency_rgb;
                            mp.blend_softness = mat.blend_softness;
                            mp.blend_uv_scale = mat.blend_uv_scale;
                            ddesc_ok = u2_native_BuildPs4BakedOpaqueDesc(m.hash, mp, &ddesc);
                        }
                        if (!ddesc_ok ||
                            !u2_native_RecompilePs4PixelShader(cb.blob, ddesc, &dps) ||
                            dps.flattened_ud_buf.size() < 32) {
                            continue;
                        }
                        auto& d = state->draws[m.index];
                        for (size_t k = 0; k + 3 <= dps.flattened_ud_buf.size(); ++k) {
                            if (d.ps4_opaque_sun_dw == SIZE_MAX && dps.flattened_ud_buf[k] == sun_tag) d.ps4_opaque_sun_dw = k;
                            if (d.ps4_opaque_cam_dw == SIZE_MAX && dps.flattened_ud_buf[k] == cam_tag) d.ps4_opaque_cam_dw = k;
                        }
                        const VkDeviceSize srt_bytes = dps.flattened_ud_buf.size() * sizeof(uint32_t);
                        d.ps4_opaque_srt_ssbo = r.mapped_buffer(srt_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                            dps.flattened_ud_buf.data());
                        auto dda = info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
                        dda.descriptorPool = r.ps4_opaque_pool; dda.descriptorSetCount = 1;
                        dda.pSetLayouts = &cb.ds_layout;
                        check(vkAllocateDescriptorSets(r.device, &dda, &d.ps4_opaque_ds), "allocate PS4 opaque draw ds");

                        std::vector<VkDescriptorImageInfo> dii;
                        if (cb.num_images == 7) {
                            dii = {
                                {VK_NULL_HANDLE, r.gbuffer_normal.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.spec_mask_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.color_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.ssao_blur_view_rrrr, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.gbuffer_diff_shadow.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {r.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                            };
                        } else if (cb.num_images == 10) {
                            const bool color_first = (m.hash == 0xf1ef5c58u || m.hash == 0x56f7ad4cu);
                            const VkImageView m1a = color_first ? d.color_view : d.spec_mask_view;
                            const VkImageView m1b = color_first ? d.spec_mask_view : d.color_view;
                            const VkImageView m2a = color_first ? d.color2_view : d.spec_mask2_view;
                            const VkImageView m2b = color_first ? d.spec_mask2_view : d.color2_view;
                            dii = {
                                {VK_NULL_HANDLE, r.gbuffer_normal.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, m1a, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, m1b, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.blend_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, m2a, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, m2b, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.ssao_blur_view_rrrr, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.gbuffer_diff_shadow.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {r.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                                {r.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                            };
                        } else {
                            // 11 images: 0x6d84e189 (fs_img1/2 = color1/spec1, fs_img3 = neutral detail, fs_img4 = blend, fs_img5/6 = color2/spec2)
                            dii = {
                                {VK_NULL_HANDLE, r.gbuffer_normal.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.color_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.spec_mask_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, neutral_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.blend_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.color2_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, d.spec_mask2_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.ssao_blur_view_rrrr, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, zero_img.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {VK_NULL_HANDLE, r.gbuffer_diff_shadow.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                {r.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                                {r.sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
                            };
                        }
                        VkDescriptorBufferInfo sbi{d.ps4_opaque_srt_ssbo.handle, 0, srt_bytes};
                        std::vector<VkWriteDescriptorSet> dw(1 + dii.size());
                        dw[0] = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                        dw[0].dstSet = d.ps4_opaque_ds; dw[0].dstBinding = 0; dw[0].descriptorCount = 1;
                        dw[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER; dw[0].pBufferInfo = &sbi;
                        for (uint32_t b = 1; b <= dii.size(); ++b) {
                            dw[b] = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
                            dw[b].dstSet = d.ps4_opaque_ds; dw[b].dstBinding = b; dw[b].descriptorCount = 1;
                            dw[b].descriptorType = (b <= cb.num_images) ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLER;
                            dw[b].pImageInfo = &dii[b - 1];
                        }
                        vkUpdateDescriptorSets(r.device, static_cast<uint32_t>(dw.size()), dw.data(), 0, nullptr);
                        d.ps4_opaque_pipeline = cb.pipeline;
                        d.ps4_opaque_layout = cb.pipe_layout;
                        ++bound_count;
                    }
                    state->ps4_opaque_baked_active = (bound_count > 0);
                    std::printf("[U2 Native Vulkan] ADR-007 Palier 3 PS4 #21 shaders active: %zu pipelines on %u submeshes\n",
                        by_hash.size(), bound_count);
                };
                try {
                    init_ps4_opaque_baked();
                } catch (const std::runtime_error& error) {
                    std::printf("[U2 Native Vulkan] ADR-007 Palier 3 baked init failed: %s\n", error.what());
                }
            };
            try {
                init_ps4_post();
            } catch (const std::runtime_error& error) {
                std::printf("[U2 Native Vulkan] ADR-007 PS4 post-process initialization failed: %s\n", error.what());
            }
            if (!state->ps4_post_active) {
                std::printf("[U2 Native Vulkan] ADR-007 PS4 post-process unavailable, using post.frag\n");
            }
        }
        check(vkEndCommandBuffer(r.command),"end upload commands");
        auto fc=info<VkFenceCreateInfo>(VK_STRUCTURE_TYPE_FENCE_CREATE_INFO);
        check(vkCreateFence(r.device,&fc,nullptr,&r.fence),"create fence");
        auto submit=info<VkSubmitInfo>(VK_STRUCTURE_TYPE_SUBMIT_INFO);
        submit.commandBufferCount=1;submit.pCommandBuffers=&r.command;
        check(vkQueueSubmit(r.queue,1,&submit,r.fence),"submit upload");
        check(vkWaitForFences(r.device,1,&r.fence,VK_TRUE,30'000'000'000ull),"wait for upload");
        std::printf("[U2 Native Vulkan] Vulkan trilinear mipmaps uploaded=%zu\n",r.uploaded_mips);
        std::printf("[U2 Native Vulkan] session meshes=%zu device='%s' size=%ux%u\n",
            meshes.size(),r.properties.deviceName,width,height);
        m_impl=std::move(state);
        if (!m_impl->renderer.m_owns_device && m_impl->renderer.ps4_spirv15_ready) {
            const char* adr7_env = std::getenv("BB_ADR007_RECOMPILE");
            const char* srt_env = std::getenv("BB_ADR007_SRT_CAPTURE");
            if (adr7_env && std::strcmp(adr7_env, "1") == 0 && srt_env && *srt_env) {
                const char* gdir_env = std::getenv("BB_GAME_DIR");
                const std::string bin_psarc = (gdir_env && *gdir_env)
                    ? (std::string(gdir_env) + "/u2data/build/main/bin.psarc")
                    : std::string("C:/Users/Yohan/Desktop/Uncharted/CUSA02343/u2data/build/main/bin.psarc");
                Ps4GcnShaderBlob blob{};
                Ps4PixelCompileDesc desc{};
                Ps4RecompiledShader recomp{};
                std::array<uint8_t, 4> rgba{};
                if (std::filesystem::exists(bin_psarc) &&
                    u2_native_ExtractOrbShdrFromFile(bin_psarc.c_str(), 0x3371ae8du, &blob) &&
                    u2_native_LoadPs4Tonemap3371ae8dDesc(srt_env, &desc) &&
                    u2_native_RecompilePs4PixelShader(blob, desc, &recomp) &&
                    probe_ps4_tonemap_3371ae8d(recomp.spirv, {0.5f, 0.25f, 0.125f, 1.0f}, 1.0f, &rgba)) {
                    std::printf("[U2 Native Vulkan] ADR-007 #48 draw+readback on SDL presentation device: rgba=(%u,%u,%u,%u) device=%p\n",
                                unsigned(rgba[0]), unsigned(rgba[1]), unsigned(rgba[2]), unsigned(rgba[3]),
                                static_cast<void*>(m_impl->renderer.device));
                }
            }
        }
        return true;
    } catch(const std::exception &e) {
        std::printf("[U2 Native Vulkan] unavailable: %s; CPU fallback\n",e.what());return false;
    }
}
bool VulkanTempleSession::render(const std::array<float,16> &matrix,
    const std::array<float,3> &toward_light,std::vector<uint32_t> &out_pixels,double *out_gpu_ms,
    const std::array<float,3> &camera_position,float sun_scale,float time) {
    return render_frame(matrix,toward_light,&out_pixels,out_gpu_ms,camera_position,sun_scale,time);
}
bool VulkanTempleSession::render_to_image(const std::array<float,16> &matrix,
    const std::array<float,3> &toward_light,double *out_gpu_ms,
    const std::array<float,3> &camera_position,float sun_scale,float time) {
    return render_frame(matrix,toward_light,nullptr,out_gpu_ms,camera_position,sun_scale,time);
}
bool VulkanTempleSession::render_hdr(const std::array<float,16> &matrix,
    const std::array<float,3> &toward_light,std::vector<float> &out_hdr_rgba,
    const std::array<float,3> &camera_position,float sun_scale,float time) {
    return render_frame(matrix,toward_light,nullptr,nullptr,camera_position,sun_scale,time,&out_hdr_rgba);
}
uint64_t VulkanTempleSession::color_image_handle() const {
    return m_impl ? std::bit_cast<uint64_t>(m_impl->renderer.images[0].handle) : 0;
}
float VulkanTempleSession::current_exposure() const {
    return m_impl ? m_impl->adapted_exposure : captured_menu_exposure();
}
bool VulkanTempleSession::probe_ps4_tonemap_3371ae8d(const std::vector<uint32_t> &spirv,
    std::array<float,4> hdr_rgba,float exposure,std::array<uint8_t,4> *out_rgba) const {
    if (!m_impl || !m_impl->renderer.ps4_spirv15_ready || spirv.empty() || spirv[0] != 0x07230203u || !out_rgba) {
        return false;
    }
    auto &r = m_impl->renderer;
    struct ProbeScope {
        VkDevice dev{};
        std::vector<VkBuffer> bufs;
        std::vector<VkImage> imgs;
        std::vector<VkImageView> views;
        std::vector<VkDeviceMemory> mems;
        VkShaderModule vs{}, fs{};
        VkDescriptorSetLayout dsl{};
        VkDescriptorPool dpool{};
        VkPipelineLayout pl{};
        VkRenderPass rp{};
        VkFramebuffer fb{};
        VkPipeline pipe{};
        ~ProbeScope() {
            if (!dev) return;
            if (pipe) vkDestroyPipeline(dev, pipe, nullptr);
            if (fb) vkDestroyFramebuffer(dev, fb, nullptr);
            if (rp) vkDestroyRenderPass(dev, rp, nullptr);
            if (pl) vkDestroyPipelineLayout(dev, pl, nullptr);
            if (dpool) vkDestroyDescriptorPool(dev, dpool, nullptr);
            if (dsl) vkDestroyDescriptorSetLayout(dev, dsl, nullptr);
            if (fs) vkDestroyShaderModule(dev, fs, nullptr);
            if (vs) vkDestroyShaderModule(dev, vs, nullptr);
            for (auto v : views) vkDestroyImageView(dev, v, nullptr);
            for (auto i : imgs) vkDestroyImage(dev, i, nullptr);
            for (auto b : bufs) vkDestroyBuffer(dev, b, nullptr);
            for (auto m : mems) vkFreeMemory(dev, m, nullptr);
        }
    } s{};
    s.dev = r.device;

    try {
        auto make_buf = [&](VkDeviceSize sz, VkBufferUsageFlags usage, const void* init_data, VkDeviceMemory* out_mem = nullptr) -> VkBuffer {
            VkBuffer b{};
            VkDeviceMemory m{};
            auto ci = info<VkBufferCreateInfo>(VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO);
            ci.size = sz; ci.usage = usage; ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            check(vkCreateBuffer(r.device, &ci, nullptr, &b), "probe create buffer");
            s.bufs.push_back(b);
            VkMemoryRequirements req{};
            vkGetBufferMemoryRequirements(r.device, b, &req);
            auto ai = info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = r.memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            check(vkAllocateMemory(r.device, &ai, nullptr, &m), "probe alloc buffer");
            s.mems.push_back(m);
            check(vkBindBufferMemory(r.device, b, m, 0), "probe bind buffer");
            if (init_data) {
                void* p = nullptr;
                check(vkMapMemory(r.device, m, 0, sz, 0, &p), "probe map buffer");
                std::memcpy(p, init_data, static_cast<size_t>(sz));
                vkUnmapMemory(r.device, m);
            }
            if (out_mem) *out_mem = m;
            return b;
        };
        auto make_img = [&](uint32_t w, uint32_t h, uint32_t d, VkImageType type, VkImageViewType vtype,
                            VkFormat fmt, VkImageUsageFlags usage, VkImageView* out_view) -> VkImage {
            VkImage img{};
            VkDeviceMemory m{};
            auto ci = info<VkImageCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO);
            ci.imageType = type; ci.format = fmt; ci.extent = {w, h, d};
            ci.mipLevels = 1; ci.arrayLayers = 1; ci.samples = VK_SAMPLE_COUNT_1_BIT;
            ci.tiling = VK_IMAGE_TILING_OPTIMAL; ci.usage = usage;
            check(vkCreateImage(r.device, &ci, nullptr, &img), "probe create image");
            s.imgs.push_back(img);
            VkMemoryRequirements req{};
            vkGetImageMemoryRequirements(r.device, img, &req);
            auto ai = info<VkMemoryAllocateInfo>(VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO);
            ai.allocationSize = req.size;
            ai.memoryTypeIndex = r.memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
            check(vkAllocateMemory(r.device, &ai, nullptr, &m), "probe alloc image");
            s.mems.push_back(m);
            check(vkBindImageMemory(r.device, img, m, 0), "probe bind image");
            VkImageView v{};
            auto vi = info<VkImageViewCreateInfo>(VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO);
            vi.image = img; vi.viewType = vtype; vi.format = fmt;
            vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            check(vkCreateImageView(r.device, &vi, nullptr, &v), "probe create image view");
            s.views.push_back(v);
            *out_view = v;
            return img;
        };

        // C36 captured PS4 #48 tonemap constants (flags = 4: exposure + tonemap + gamma, no DoF/bloom/LUT/overlay).
        std::array<uint32_t, 112> cbuf{};
        auto put_f = [&](size_t idx, float val) { cbuf[idx] = std::bit_cast<uint32_t>(val); };
        put_f(0, 0.909429967f);
        put_f(1, 4.13531399f);
        put_f(4, 1.01335371f);
        put_f(5, -0.858017385f);
        put_f(6, -4.19053602f);
        put_f(35, 0.0f);
        put_f(36, 1.0f); put_f(37, 1.0f); put_f(38, 1.0f);
        put_f(40, 0.0f); put_f(41, 0.0f); put_f(42, 0.0f);
        put_f(76, 0.0f);
        put_f(108, 0.0f);
        cbuf[88] = 4u;
        std::array<uint32_t, 4> ebuf{std::bit_cast<uint32_t>(exposure), 0u, 0u, 0u};

        const VkBuffer ssbo1 = make_buf(sizeof(cbuf), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, cbuf.data());
        const VkBuffer ssbo2 = make_buf(sizeof(ebuf), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, ebuf.data());
        const VkBuffer stg_hdr = make_buf(sizeof(hdr_rgba), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, hdr_rgba.data());
        const std::array<float, 4> zeros{0.f, 0.f, 0.f, 0.f};
        const VkBuffer stg_zero = make_buf(sizeof(zeros), VK_BUFFER_USAGE_TRANSFER_SRC_BIT, zeros.data());
        VkDeviceMemory readback_mem{};
        const VkBuffer readback = make_buf(4 * 4 * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT, nullptr, &readback_mem);

        VkImageView hdr_view{}, dummy2d_view{}, lut3d_view{}, rt_view{};
        const VkImage hdr_img = make_img(1, 1, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D,
            VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &hdr_view);
        const VkImage dummy2d_img = make_img(1, 1, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D,
            VK_FORMAT_R32G32B32A32_SFLOAT, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &dummy2d_view);
        const VkImage lut3d_img = make_img(1, 1, 1, VK_IMAGE_TYPE_3D, VK_IMAGE_VIEW_TYPE_3D,
            VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, &lut3d_view);
        const VkImage rt_img = make_img(4, 4, 1, VK_IMAGE_TYPE_2D, VK_IMAGE_VIEW_TYPE_2D,
            VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, &rt_view);

        auto sm = info<VkShaderModuleCreateInfo>(VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO);
        sm.codeSize = sizeof(ps4_fullscreen_vert_spv); sm.pCode = ps4_fullscreen_vert_spv;
        check(vkCreateShaderModule(r.device, &sm, nullptr, &s.vs), "probe create vs");
        sm.codeSize = spirv.size() * sizeof(uint32_t); sm.pCode = spirv.data();
        check(vkCreateShaderModule(r.device, &sm, nullptr, &s.fs), "probe create fs");

        std::array<VkDescriptorSetLayoutBinding, 10> binds{};
        for (uint32_t i = 0; i < 10; ++i) {
            binds[i].binding = i;
            binds[i].descriptorCount = 1;
            binds[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
            binds[i].descriptorType = (i < 2) ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                                    : (i < 8) ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE
                                              : VK_DESCRIPTOR_TYPE_SAMPLER;
        }
        auto dsl_ci = info<VkDescriptorSetLayoutCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO);
        dsl_ci.bindingCount = static_cast<uint32_t>(binds.size()); dsl_ci.pBindings = binds.data();
        check(vkCreateDescriptorSetLayout(r.device, &dsl_ci, nullptr, &s.dsl), "probe dsl");

        const VkPushConstantRange pcr{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128};
        auto pl_ci = info<VkPipelineLayoutCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO);
        pl_ci.setLayoutCount = 1; pl_ci.pSetLayouts = &s.dsl;
        pl_ci.pushConstantRangeCount = 1; pl_ci.pPushConstantRanges = &pcr;
        check(vkCreatePipelineLayout(r.device, &pl_ci, nullptr, &s.pl), "probe pipeline layout");

        VkAttachmentDescription att{};
        att.format = VK_FORMAT_R8G8B8A8_UNORM; att.samples = VK_SAMPLE_COUNT_1_BIT;
        att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED; att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        VkAttachmentReference cref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        VkSubpassDescription sub{}; sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
        sub.colorAttachmentCount = 1; sub.pColorAttachments = &cref;
        VkSubpassDependency dep{};
        dep.srcSubpass = 0; dep.dstSubpass = VK_SUBPASS_EXTERNAL;
        dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
        dep.dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
        dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
        dep.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        auto rp_ci = info<VkRenderPassCreateInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO);
        rp_ci.attachmentCount = 1; rp_ci.pAttachments = &att;
        rp_ci.subpassCount = 1; rp_ci.pSubpasses = &sub;
        rp_ci.dependencyCount = 1; rp_ci.pDependencies = &dep;
        check(vkCreateRenderPass(r.device, &rp_ci, nullptr, &s.rp), "probe render pass");

        auto fb_ci = info<VkFramebufferCreateInfo>(VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO);
        fb_ci.renderPass = s.rp; fb_ci.attachmentCount = 1; fb_ci.pAttachments = &rt_view;
        fb_ci.width = 4; fb_ci.height = 4; fb_ci.layers = 1;
        check(vkCreateFramebuffer(r.device, &fb_ci, nullptr, &s.fb), "probe framebuffer");

        std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
        stages[0] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = s.vs; stages[0].pName = "main";
        stages[1] = info<VkPipelineShaderStageCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO);
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = s.fs; stages[1].pName = "main";
        auto vi = info<VkPipelineVertexInputStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO);
        auto ia = info<VkPipelineInputAssemblyStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO);
        ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        const VkViewport vp_rect{0, 0, 4.f, 4.f, 0.f, 1.f};
        const VkRect2D sc_rect{{0, 0}, {4, 4}};
        auto vp = info<VkPipelineViewportStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO);
        vp.viewportCount = 1; vp.pViewports = &vp_rect; vp.scissorCount = 1; vp.pScissors = &sc_rect;
        auto rs = info<VkPipelineRasterizationStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO);
        rs.polygonMode = VK_POLYGON_MODE_FILL; rs.cullMode = VK_CULL_MODE_NONE; rs.lineWidth = 1.f;
        auto ms = info<VkPipelineMultisampleStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO);
        ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        auto ds = info<VkPipelineDepthStencilStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO);
        VkPipelineColorBlendAttachmentState cba{};
        cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        auto cb = info<VkPipelineColorBlendStateCreateInfo>(VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO);
        cb.attachmentCount = 1; cb.pAttachments = &cba;
        auto gp = info<VkGraphicsPipelineCreateInfo>(VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO);
        gp.stageCount = 2; gp.pStages = stages.data(); gp.pVertexInputState = &vi; gp.pInputAssemblyState = &ia;
        gp.pViewportState = &vp; gp.pRasterizationState = &rs; gp.pMultisampleState = &ms;
        gp.pDepthStencilState = &ds; gp.pColorBlendState = &cb; gp.layout = s.pl; gp.renderPass = s.rp;
        check(vkCreateGraphicsPipelines(r.device, VK_NULL_HANDLE, 1, &gp, nullptr, &s.pipe), "probe create pipeline");

        std::array<VkDescriptorPoolSize, 3> psizes{{
            {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2},
            {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 6},
            {VK_DESCRIPTOR_TYPE_SAMPLER, 2},
        }};
        auto dp_ci = info<VkDescriptorPoolCreateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO);
        dp_ci.maxSets = 1; dp_ci.poolSizeCount = static_cast<uint32_t>(psizes.size()); dp_ci.pPoolSizes = psizes.data();
        check(vkCreateDescriptorPool(r.device, &dp_ci, nullptr, &s.dpool), "probe dpool");
        VkDescriptorSet dset{};
        auto da = info<VkDescriptorSetAllocateInfo>(VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO);
        da.descriptorPool = s.dpool; da.descriptorSetCount = 1; da.pSetLayouts = &s.dsl;
        check(vkAllocateDescriptorSets(r.device, &da, &dset), "probe alloc dset");

        const std::array<VkDescriptorBufferInfo, 2> binfo{{
            {ssbo1, 0, sizeof(cbuf)},
            {ssbo2, 0, sizeof(ebuf)},
        }};
        const std::array<VkDescriptorImageInfo, 8> iinfo{{
            {VK_NULL_HANDLE, hdr_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {VK_NULL_HANDLE, dummy2d_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {VK_NULL_HANDLE, dummy2d_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {VK_NULL_HANDLE, dummy2d_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {VK_NULL_HANDLE, lut3d_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {VK_NULL_HANDLE, dummy2d_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
            {r.clamp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
            {r.clamp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED},
        }};
        std::array<VkWriteDescriptorSet, 10> writes{};
        for (uint32_t i = 0; i < 10; ++i) {
            writes[i] = info<VkWriteDescriptorSet>(VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET);
            writes[i].dstSet = dset; writes[i].dstBinding = i; writes[i].descriptorCount = 1;
            writes[i].descriptorType = binds[i].descriptorType;
            if (i < 2) writes[i].pBufferInfo = &binfo[i];
            else writes[i].pImageInfo = &iinfo[i - 2];
        }
        vkUpdateDescriptorSets(r.device, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);

        check(vkResetFences(r.device, 1, &r.fence), "probe reset fence");
        check(vkResetCommandBuffer(r.command, 0), "probe reset cmd");
        auto cb_begin = info<VkCommandBufferBeginInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO);
        cb_begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(r.command, &cb_begin), "probe begin cmd");

        auto upload_1x1 = [&](VkImage img, VkBuffer stg) {
            r.transition(img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
            VkBufferImageCopy c{};
            c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            c.imageExtent = {1, 1, 1};
            vkCmdCopyBufferToImage(r.command, stg, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
            r.transition(img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        };
        upload_1x1(hdr_img, stg_hdr);
        upload_1x1(dummy2d_img, stg_zero);
        upload_1x1(lut3d_img, stg_zero);

        VkClearValue clear{};
        auto rpb = info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
        rpb.renderPass = s.rp; rpb.framebuffer = s.fb; rpb.renderArea = {{0, 0}, {4, 4}};
        rpb.clearValueCount = 1; rpb.pClearValues = &clear;
        vkCmdBeginRenderPass(r.command, &rpb, VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, s.pipe);
        vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, s.pl, 0, 1, &dset, 0, nullptr);
        std::array<uint32_t, 32> push_zeros{};
        vkCmdPushConstants(r.command, s.pl, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 128, push_zeros.data());
        vkCmdDraw(r.command, 3, 1, 0, 0);
        vkCmdEndRenderPass(r.command);

        VkBufferImageCopy rb_copy{};
        rb_copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        rb_copy.imageExtent = {4, 4, 1};
        vkCmdCopyImageToBuffer(r.command, rt_img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1, &rb_copy);
        auto bmb = info<VkBufferMemoryBarrier>(VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER);
        bmb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; bmb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
        bmb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; bmb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bmb.buffer = readback; bmb.size = VK_WHOLE_SIZE;
        vkCmdPipelineBarrier(r.command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
            0, 0, nullptr, 1, &bmb, 0, nullptr);

        check(vkEndCommandBuffer(r.command), "probe end cmd");
        auto submit = info<VkSubmitInfo>(VK_STRUCTURE_TYPE_SUBMIT_INFO);
        submit.commandBufferCount = 1; submit.pCommandBuffers = &r.command;
        check(vkQueueSubmit(r.queue, 1, &submit, r.fence), "probe submit");
        check(vkWaitForFences(r.device, 1, &r.fence, VK_TRUE, 30'000'000'000ull), "probe wait");

        void* mapped = nullptr;
        check(vkMapMemory(r.device, readback_mem, 0, 4 * 4 * 4, 0, &mapped), "probe map readback");
        const auto* bytes = static_cast<const uint8_t*>(mapped);
        const size_t px_off = (2 * 4 + 2) * 4;
        *out_rgba = {bytes[px_off + 0], bytes[px_off + 1], bytes[px_off + 2], bytes[px_off + 3]};
        vkUnmapMemory(r.device, readback_mem);
        return true;
    } catch (const std::exception& e) {
        std::printf("[U2 Native Vulkan] ADR-007 #48 probe failed: %s\n", e.what());
        return false;
    }
}
bool VulkanTempleSession::render_frame(const std::array<float,16> &matrix,
    const std::array<float,3> &toward_light,std::vector<uint32_t> *out_pixels,double *out_gpu_ms,
    const std::array<float,3> &camera_position,float sun_scale,float time,
    std::vector<float> *out_hdr_rgba) {
    if(out_gpu_ms) *out_gpu_ms=0;
    const char *cpu=std::getenv("BB_NATIVE_CPU_PREVIEW");
    if(!m_impl || (cpu && std::strcmp(cpu,"1")==0)) return false;
    for(float x : matrix) if(!std::isfinite(x)) return false;
    for(float x : toward_light) if(!std::isfinite(x)) return false;
    for(float x : camera_position) if(!std::isfinite(x)) return false;
    if(!std::isfinite(time) || !std::isfinite(godrays_noise_phase(time)) || !std::isfinite(sun_scale) || sun_scale<0.f) return false;
    try {
        auto &r=m_impl->renderer;
        auto &draws=m_impl->draws;
        auto &readback=m_impl->readback;
        if(out_pixels || out_hdr_rgba) {
            if(!readback.handle) readback=r.buffer(VkDeviceSize(width)*height*8,VK_BUFFER_USAGE_TRANSFER_DST_BIT);
            if(out_pixels) out_pixels->resize(size_t(width)*height);
            if(out_hdr_rgba) out_hdr_rgba->resize(size_t(width)*height*4);
        }
        // SDL may have submitted sampling work on the shared queue since our last fence.
        if(!r.m_owns_device) check(vkQueueWaitIdle(r.queue),"wait for presenter");
        check(vkResetFences(r.device,1,&r.fence),"reset fence");
        bool animated_updated=false;
        if(!m_impl->animated_draws.empty() && time!=m_impl->last_anim_time) {
            std::unordered_map<std::string,std::vector<std::array<float,16>>> skin_cache;
            struct LocalPose { std::vector<std::array<float,3>> pos; std::vector<std::array<float,4>> norm; };
            std::unordered_map<std::string,LocalPose> local_pose_cache;
            for(auto &ad : m_impl->animated_draws) {
                const std::string key=ad.rig.anim_package+"|"+ad.rig.anim_clip;
                auto it=skin_cache.find(key);
                if(it==skin_cache.end()) {
                    U2NativeAnimClipPreview clip{};
                    std::vector<std::array<float,16>> pose_world,mats;
                    const char *clip_name=ad.rig.anim_clip.empty() ? nullptr : ad.rig.anim_clip.c_str();
                    if(u2_cpp_PackageMgr_EvaluateNativeAnimAtTime(ad.rig.anim_package.c_str(),clip_name,time,&clip) &&
                       u2_native_EvaluateAnimPoseWorld(ad.rig.hierarchy,clip,&pose_world)) {
                        u2_native_ComputeSkinMatrices(ad.rig.hierarchy,pose_world,&mats);
                    }
                    it=skin_cache.emplace(key,std::move(mats)).first;
                }
                if(it->second.empty() || !ad.staging.mapped) continue;
                const std::string mesh_key=key+"|"+ad.rig.bind_mesh.name+"|"+std::to_string(ad.rig.bind_mesh.positions.size());
                auto pit=local_pose_cache.find(mesh_key);
                if(pit==local_pose_cache.end()) {
                    LocalPose lp{};
                    u2_native_SkinMeshLBS(ad.rig.bind_mesh,it->second,&lp.pos,
                                          ad.rig.bind_mesh.normals.empty() ? nullptr : &lp.norm);
                    pit=local_pose_cache.emplace(mesh_key,std::move(lp)).first;
                }
                const auto &lpos=pit->second.pos;
                const auto &lnorm=pit->second.norm;
                if(lpos.empty()) continue;
                const auto &q=ad.rig.placement.orientation;
                const auto &tpos=ad.rig.placement.position;
                const auto rotate=[&](const std::array<float,3> &p) {
                    const float tx=2.f*(q[1]*p[2]-q[2]*p[1]);
                    const float ty=2.f*(q[2]*p[0]-q[0]*p[2]);
                    const float tz=2.f*(q[0]*p[1]-q[1]*p[0]);
                    return std::array<float,3>{
                        p[0]+q[3]*tx+q[1]*tz-q[2]*ty,
                        p[1]+q[3]*ty+q[2]*tx-q[0]*tz,
                        p[2]+q[3]*tz+q[0]*ty-q[1]*tx};
                };
                auto *dst=ad.host_vertices.data();
                const size_t nverts=std::min(lpos.size(),ad.host_vertices.size());
                const bool has_norm=lnorm.size()>=nverts;
                for(size_t idx=0;idx<nverts;++idx) {
                    auto wp=rotate(lpos[idx]);
                    wp[0]+=tpos[0]; wp[1]+=tpos[1]; wp[2]+=tpos[2];
                    dst[idx].position=wp;
                    if(has_norm) {
                        const auto &n4=lnorm[idx];
                        dst[idx].normal=rotate({n4[0],n4[1],n4[2]});
                    }
                }
                std::memcpy(ad.staging.mapped,ad.host_vertices.data(),static_cast<size_t>(ad.staging.size));
                animated_updated=true;
            }
            m_impl->last_anim_time=time;
        }
        if(m_impl->godrays_from_pak &&
           (!m_impl->godray_eye_valid || camera_position!=m_impl->last_godray_eye)) {
            std::vector<U2NativeGodrayVertex> gverts;
            std::vector<uint16_t> gidx;
            if(u2_native_BuildGodrayQuads(m_impl->godray_spawners,&gverts,&gidx,
                   m_impl->godray_part_loaded ? &m_impl->godray_params : nullptr,&camera_position) &&
               gverts.size()*sizeof(U2NativeGodrayVertex)==m_impl->godrays_vertex.size) {
                void *mapped=nullptr;
                check(vkMapMemory(r.device,m_impl->godrays_vertex.memory,0,m_impl->godrays_vertex.size,0,&mapped),
                    "map godrays vertex buffer");
                std::memcpy(mapped,gverts.data(),static_cast<size_t>(m_impl->godrays_vertex.size));
                vkUnmapMemory(r.device,m_impl->godrays_vertex.memory);
                m_impl->last_godray_eye=camera_position;
                m_impl->godray_eye_valid=true;
            }
        }
        check(vkResetCommandBuffer(r.command,0),"reset frame commands");
        auto cb=info<VkCommandBufferBeginInfo>(VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO);
        cb.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(r.command,&cb),"begin frame commands");
        if(animated_updated) {
            for(const auto &ad : m_impl->animated_draws) {
                if(!ad.staging.handle) continue;
                const auto &vb=draws[ad.draw_index].vertex;
                if(vb.handle && ad.staging.size<=vb.size) {
                    const VkBufferCopy region{0,0,ad.staging.size};
                    vkCmdCopyBuffer(r.command,ad.staging.handle,vb.handle,1,&region);
                }
            }
            auto mem_bar=info<VkMemoryBarrier>(VK_STRUCTURE_TYPE_MEMORY_BARRIER);
            mem_bar.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
            mem_bar.dstAccessMask=VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT;
            vkCmdPipelineBarrier(r.command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,
                0,1,&mem_bar,0,nullptr,0,nullptr);
        }
        if(r.queries) vkCmdResetQueryPool(r.command,r.queries,0,2);
        std::array<float,16> light_vp{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        std::array<float,16> near_light_vp{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
        const float l_len=std::hypot(toward_light[0],toward_light[1],toward_light[2]);
        if(sun_scale>0.f && l_len>1e-6f) {
            const std::array<float,3> ldir{toward_light[0]/l_len,toward_light[1]/l_len,toward_light[2]/l_len};
            const std::array<float,3> sdir{-ldir[0],-ldir[1],-ldir[2]};
            const std::array<float,3> ref=(std::abs(sdir[1])<0.9f) ? std::array<float,3>{0,1,0} : std::array<float,3>{1,0,0};
            const auto cross3=[](const std::array<float,3> &a,const std::array<float,3> &b) {
                return std::array<float,3>{a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
            };
            auto right=cross3(ref,sdir);
            const float rlen=std::hypot(right[0],right[1],right[2]);
            for(float &v : right) v/=rlen;
            const auto up=cross3(sdir,right);
            const auto dot3=[](const std::array<float,3> &a,const std::array<float,3> &b) {
                return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
            };
            const auto build_ortho=[&](const std::array<float,3> &c,float R_xy,float R_z) {
                const std::array<float,3> o{c[0]+ldir[0]*R_z,c[1]+ldir[1]*R_z,c[2]+ldir[2]*R_z};
                return std::array<float,16>{
                    right[0]/R_xy,up[0]/R_xy,sdir[0]/(2.f*R_z),0.f,
                    right[1]/R_xy,up[1]/R_xy,sdir[1]/(2.f*R_z),0.f,
                    right[2]/R_xy,up[2]/R_xy,sdir[2]/(2.f*R_z),0.f,
                    -dot3(o,right)/R_xy,-dot3(o,up)/R_xy,-dot3(o,sdir)/(2.f*R_z),1.f};
            };
            const float R=(m_impl->scene_radius<=24.f) ? std::max(m_impl->scene_radius*1.25f,2.f) : 24.f;
            const auto center=(m_impl->scene_radius<=24.f) ? m_impl->scene_center : camera_position;
            light_vp=build_ortho(center,R,R);
            // C113: tight near shadow cascade (~5.4 mm/texel) centered on statue/dagger/foliage in front of camera.
            const std::array<float,3> cam_fwd{matrix[3],matrix[7],matrix[11]};
            const float fwd_len=std::hypot(cam_fwd[0],cam_fwd[1],cam_fwd[2]);
            std::array<float,3> near_center=center;
            if(fwd_len>1e-5f) {
                const float inv_f=3.5f/fwd_len;
                near_center={camera_position[0]+cam_fwd[0]*inv_f,
                             camera_position[1]+cam_fwd[1]*inv_f,
                             camera_position[2]+cam_fwd[2]*inv_f};
            }
            const float R_near=std::min(R,5.5f);
            const float D_near=std::min(R,18.0f);
            near_light_vp=build_ortho(near_center,R_near,D_near);
        }
        void *ubo_mapped=nullptr;
        check(vkMapMemory(r.device,m_impl->shadow_ubo.memory,0,128,0,&ubo_mapped),"map shadow ubo");
        std::memcpy(ubo_mapped,light_vp.data(),64);
        std::memcpy(static_cast<uint8_t *>(ubo_mapped)+64,near_light_vp.data(),64);
        vkUnmapMemory(r.device,m_impl->shadow_ubo.memory);

        VkClearValue shadow_clear{};shadow_clear.depthStencil={1,0};
        const auto render_shadow_cascade=[&](VkFramebuffer fb,const std::array<float,16> &svp) {
            auto sbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            sbegin.renderPass=r.shadow_pass;sbegin.framebuffer=fb;
            sbegin.renderArea={{0,0},{shadow_size,shadow_size}};sbegin.clearValueCount=1;sbegin.pClearValues=&shadow_clear;
            vkCmdBeginRenderPass(r.command,&sbegin,VK_SUBPASS_CONTENTS_INLINE);
            if(sun_scale>0.f && l_len>1e-6f) {
                vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.shadow_pipeline);
                for(auto &draw : draws) {
                    Push spush=draw.push;spush.matrix=svp;spush.light={toward_light[0],toward_light[1],toward_light[2],time};
                    const VkDeviceSize offset=0;
                    const VkBuffer vbs[2]{draw.vertex.handle,draw.static_vertex.handle};
            const VkDeviceSize offs[2]{offset,offset};
            vkCmdBindVertexBuffers(r.command,0,2,vbs,offs);
                    vkCmdBindIndexBuffer(r.command,draw.index.handle,0,VK_INDEX_TYPE_UINT32);
                    vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.layout,0,1,&draw.descriptor,0,nullptr);
                    vkCmdPushConstants(r.command,r.layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Push),&spush);
                    vkCmdDrawIndexed(r.command,draw.count,1,0,0,0);
                }
            }
            vkCmdEndRenderPass(r.command);
        };
        render_shadow_cascade(r.shadow_framebuffer,light_vp);
        render_shadow_cascade(r.shadow_near_framebuffer,near_light_vp);

        std::array<float,16> y_flipped_matrix=matrix;
        y_flipped_matrix[1]=-y_flipped_matrix[1];
        y_flipped_matrix[5]=-y_flipped_matrix[5];
        y_flipped_matrix[9]=-y_flipped_matrix[9];
        y_flipped_matrix[13]=-y_flipped_matrix[13];

        std::array<VkClearValue,3> z_clears{};
        z_clears[0].color={{0.5f,0.5f,1.0f,1.0f}};
        z_clears[1].color={{0.0f,0.0f,0.0f,1.0f}};
        z_clears[2].depthStencil={1.0f,0};
        auto zbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
        zbegin.renderPass=r.zprepass_pass;zbegin.framebuffer=r.zprepass_framebuffer;
        zbegin.renderArea={{0,0},{width,height}};zbegin.clearValueCount=3;zbegin.pClearValues=z_clears.data();
        vkCmdBeginRenderPass(r.command,&zbegin,VK_SUBPASS_CONTENTS_INLINE);
        vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.zprepass_pipeline);
        for(auto &draw : draws) {
            Push zpush=draw.push;zpush.matrix=matrix;zpush.light={toward_light[0],toward_light[1],toward_light[2],time};
            zpush.camera_pos={camera_position[0],camera_position[1],camera_position[2],sun_scale};
            const VkDeviceSize offset=0;
            const VkBuffer vbs[2]{draw.vertex.handle,draw.static_vertex.handle};
            const VkDeviceSize offs[2]{offset,offset};
            vkCmdBindVertexBuffers(r.command,0,2,vbs,offs);
            vkCmdBindIndexBuffer(r.command,draw.index.handle,0,VK_INDEX_TYPE_UINT32);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.layout,0,1,&draw.descriptor,0,nullptr);
            vkCmdPushConstants(r.command,r.layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Push),&zpush);
            vkCmdDrawIndexed(r.command,draw.count,1,0,0,0);
        }
        vkCmdEndRenderPass(r.command);

        if(sun_scale>0.f) {
            auto ssao_begin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            ssao_begin.renderPass=r.ssao_pass;ssao_begin.framebuffer=r.ssao_framebuffer;
            ssao_begin.renderArea={{0,0},{width/2,height/2}};
            vkCmdBeginRenderPass(r.command,&ssao_begin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.ssao_pipeline);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.ssao_layout,0,1,&m_impl->ssao_ds,0,nullptr);
            const SsaoPush ssao_push{y_flipped_matrix,invert_mat4(y_flipped_matrix),{camera_position[0],camera_position[1],camera_position[2],0.75f}};
            vkCmdPushConstants(r.command,r.ssao_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(SsaoPush),&ssao_push);
            vkCmdDraw(r.command,3,1,0,0);
            vkCmdEndRenderPass(r.command);

            auto blur_begin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            blur_begin.renderPass=r.ssao_pass;blur_begin.framebuffer=r.ssao_blur_framebuffer;
            blur_begin.renderArea={{0,0},{width/2,height/2}};
            vkCmdBeginRenderPass(r.command,&blur_begin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.ssao_blur_pipeline);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.ssao_blur_layout,0,1,&m_impl->ssao_blur_ds,0,nullptr);
            const BlurPush blur_push{{1.f/float(width/2),1.f/float(height/2),0.f,0.f}};
            vkCmdPushConstants(r.command,r.ssao_blur_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(BlurPush),&blur_push);
            vkCmdDraw(r.command,3,1,0,0);
            vkCmdEndRenderPass(r.command);
        }

        r.transition(r.images[1].handle,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            1,VK_IMAGE_ASPECT_DEPTH_BIT);

        const bool update_exposure=(sun_scale>0.f && !m_impl->fixed_exposure && !out_pixels && !out_hdr_rgba);
        const float active_exposure=update_exposure ? m_impl->adapted_exposure : captured_menu_exposure();
        bool use_ps4_post = m_impl->ps4_post_active && sun_scale > 0.f;
        if (use_ps4_post) {
            void* emap = nullptr;
            use_ps4_post = vkMapMemory(r.device, m_impl->ps4_post_ssbo2.memory, 0,
                sizeof(uint32_t), 0, &emap) == VK_SUCCESS;
            if (use_ps4_post) {
                const uint32_t ebits = std::bit_cast<uint32_t>(active_exposure);
                std::memcpy(emap, &ebits, sizeof(ebits));
                vkUnmapMemory(r.device, m_impl->ps4_post_ssbo2.memory);
            }
        }
        const bool use_ps4_fog = use_ps4_post && m_impl->draw_menu_effects && m_impl->ps4_fog_active;
        const std::array<uint32_t, 32> push_zeros{};
        const auto draw_ps4_stage = [&](VkRenderPass pass, const Ps4PostStage& stage) {
            auto stage_begin = info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            stage_begin.renderPass = pass;
            stage_begin.framebuffer = stage.framebuffer;
            stage_begin.renderArea = {{0, 0}, {width, height}};
            vkCmdBeginRenderPass(r.command, &stage_begin, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, stage.pipeline);
            vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, stage.layout,
                0, 1, &stage.set, 0, nullptr);
            vkCmdPushConstants(r.command, stage.layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                0, sizeof(push_zeros), push_zeros.data());
            vkCmdDraw(r.command, 3, 1, 0, 0);
            vkCmdEndRenderPass(r.command);
        };

        const bool use_ps4_opaque = use_ps4_post && m_impl->ps4_opaque_baked_active &&
                                    m_impl->ps4_opaque_vs_ubo.mapped;
        if (use_ps4_opaque) {
            struct Ps4OpaqueVsData {
                std::array<float, 16> viewProj;
                std::array<float, 4> cameraPos;
                std::array<float, 4> towardLight;
            } vs_data{
                matrix,
                {camera_position[0], camera_position[1], camera_position[2], 1.f},
                {-0.064319998f, 1.f, -0.176630005f, time},
            };
            std::memcpy(m_impl->ps4_opaque_vs_ubo.mapped, &vs_data, sizeof(vs_data));
            for (const auto& draw : draws) {
                if (!draw.ps4_opaque_srt_ssbo.mapped) continue;
                auto* srt = static_cast<uint32_t*>(draw.ps4_opaque_srt_ssbo.mapped);
                if (draw.ps4_opaque_sun_dw != SIZE_MAX) {
                    srt[draw.ps4_opaque_sun_dw + 0] = std::bit_cast<uint32_t>(sun_scale * 89.1389923f);
                    srt[draw.ps4_opaque_sun_dw + 1] = std::bit_cast<uint32_t>(sun_scale * 69.8635406f);
                    srt[draw.ps4_opaque_sun_dw + 2] = std::bit_cast<uint32_t>(sun_scale * 46.2246017f);
                }
                if (draw.ps4_opaque_cam_dw != SIZE_MAX) {
                    srt[draw.ps4_opaque_cam_dw + 0] = std::bit_cast<uint32_t>(camera_position[0]);
                    srt[draw.ps4_opaque_cam_dw + 1] = std::bit_cast<uint32_t>(camera_position[1]);
                    srt[draw.ps4_opaque_cam_dw + 2] = std::bit_cast<uint32_t>(camera_position[2]);
                }
            }
        }
        std::array<VkClearValue,2> clear{};
        clear[0].color={{8/255.f,12/255.f,19/255.f,m_impl->has_sky ? 0.f : 1.f}};clear[1].depthStencil={1,0};
        auto begin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
        begin.renderPass=r.pass;begin.framebuffer=r.framebuffer;begin.renderArea={{0,0},{width,height}};begin.clearValueCount=2;begin.pClearValues=clear.data();
        if(r.queries) vkCmdWriteTimestamp(r.command,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,r.queries,0);
        vkCmdBeginRenderPass(r.command,&begin,VK_SUBPASS_CONTENTS_INLINE);
        VkPipeline bound_pipe = VK_NULL_HANDLE;
        for(const auto &draw : draws) {
            const VkDeviceSize offset=0;
            const VkBuffer vbs[2]{draw.vertex.handle,draw.static_vertex.handle};
            const VkDeviceSize offs[2]{offset,offset};
            vkCmdBindVertexBuffers(r.command,0,2,vbs,offs);
            vkCmdBindIndexBuffer(r.command,draw.index.handle,0,VK_INDEX_TYPE_UINT32);
            if (use_ps4_opaque && draw.ps4_opaque_ds != VK_NULL_HANDLE && draw.ps4_opaque_pipeline != VK_NULL_HANDLE) {
                if (bound_pipe != draw.ps4_opaque_pipeline) {
                    vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, draw.ps4_opaque_pipeline);
                    bound_pipe = draw.ps4_opaque_pipeline;
                }
                const std::array<VkDescriptorSet, 2> dsets{draw.ps4_opaque_ds, m_impl->ps4_opaque_vs_ds};
                vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, draw.ps4_opaque_layout,
                    0, 2, dsets.data(), 0, nullptr);
                vkCmdPushConstants(r.command, draw.ps4_opaque_layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                    0, sizeof(push_zeros), push_zeros.data());
            } else {
                if (bound_pipe != r.pipeline) {
                    vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.pipeline);
                    bound_pipe = r.pipeline;
                }
                Push push=draw.push;
                push.matrix=matrix;push.light={toward_light[0],toward_light[1],toward_light[2],time};
                push.camera_pos={camera_position[0],camera_position[1],camera_position[2],sun_scale};
                if (use_ps4_fog && push.flags[1] > 0.5f) push.flags[1] = 2.f;
                vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.layout,0,1,&draw.descriptor,0,nullptr);
                vkCmdPushConstants(r.command,r.layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Push),&push);
            }
            vkCmdDrawIndexed(r.command,draw.count,1,0,0,0);
        }
        vkCmdEndRenderPass(r.command);
        if(sun_scale>0.f && m_impl->draw_menu_effects) {
            r.transition(r.images[1].handle,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,1,VK_IMAGE_ASPECT_DEPTH_BIT);
            if (use_ps4_fog) {
                if (m_impl->ps4_fog_noise_active) {
                    auto nbegin = info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
                    nbegin.renderPass = r.bloom_clear_pass;
                    nbegin.framebuffer = r.ps4_fog_noise.framebuffer;
                    nbegin.renderArea = {{0, 0}, {width / 4, height / 4}};
                    vkCmdBeginRenderPass(r.command, &nbegin, VK_SUBPASS_CONTENTS_INLINE);
                    vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_fog_noise.pipeline);
                    vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_fog_noise.layout,
                        0, 1, &r.ps4_fog_noise.set, 0, nullptr);
                    vkCmdPushConstants(r.command, r.ps4_fog_noise.layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                        0, sizeof(push_zeros), push_zeros.data());
                    vkCmdDraw(r.command, 3, 1, 0, 0);
                    vkCmdEndRenderPass(r.command);
                }
                draw_ps4_stage(r.godrays_resolve_pass, r.ps4_fog);
            }
            auto gbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            const VkClearValue godrays_clear{};
            gbegin.renderPass=r.godrays_pass;gbegin.framebuffer=r.godrays_framebuffer;
            gbegin.renderArea={{0,0},{half_w,half_h}};gbegin.clearValueCount=1;gbegin.pClearValues=&godrays_clear;
            vkCmdBeginRenderPass(r.command,&gbegin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.godrays_pipeline);
            const VkDeviceSize offset=0;
            vkCmdBindVertexBuffers(r.command,0,1,&m_impl->godrays_vertex.handle,&offset);
            vkCmdBindIndexBuffer(r.command,m_impl->godrays_index.handle,0,VK_INDEX_TYPE_UINT16);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.godrays_layout,0,1,&m_impl->godrays_ds,0,nullptr);
            // Projection row w is the camera forward row (near/far do not affect it).
            std::array<float,3> forward{matrix[3],matrix[7],matrix[11]};
            // Orthographic diagnostic views have constant clip.w; use their z row.
            if(std::hypot(forward[0],forward[1],forward[2])<1e-6f) forward={matrix[2],matrix[6],matrix[10]};
            const float forward_len=std::max(1e-6f,std::hypot(forward[0],forward[1],forward[2]));
            GodraysPush gp{matrix,{std::abs(forward[0])/forward_len,std::abs(forward[1])/forward_len,std::abs(forward[2])/forward_len,sun_scale},{godrays_noise_phase(time),0,0,0}};
            vkCmdPushConstants(r.command,r.godrays_layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(gp),&gp);
            vkCmdDrawIndexed(r.command,m_impl->godrays_index_count,1,0,0,0);
            vkCmdEndRenderPass(r.command); // Final layout makes godrays_half readable by #28.

            auto resolve_begin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            resolve_begin.renderPass=r.godrays_resolve_pass;resolve_begin.framebuffer=r.godrays_resolve_framebuffer;
            resolve_begin.renderArea={{0,0},{width,height}};
            vkCmdBeginRenderPass(r.command,&resolve_begin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.godrays_resolve_pipeline);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.godrays_resolve_layout,0,1,&m_impl->godrays_resolve_ds,0,nullptr);
            vkCmdDraw(r.command,3,1,0,0);
            vkCmdEndRenderPass(r.command);

            r.transition(r.images[1].handle,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
                1,VK_IMAGE_ASPECT_DEPTH_BIT);
            auto pbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            pbegin.renderPass=r.particles_pass;pbegin.framebuffer=r.particles_framebuffer;pbegin.renderArea={{0,0},{width,height}};
            vkCmdBeginRenderPass(r.command,&pbegin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.particles_pipeline);
            vkCmdBindVertexBuffers(r.command,0,1,&m_impl->particles_vertex.handle,&offset);
            vkCmdBindIndexBuffer(r.command,m_impl->particles_index.handle,0,VK_INDEX_TYPE_UINT16);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.particles_layout,0,1,&m_impl->particles_ds,0,nullptr);
            struct ParticlesPush { std::array<float,16> m; std::array<float,4> anim; } ppush{matrix,{time,0.f,0.f,0.f}};
            vkCmdPushConstants(r.command,r.particles_layout,VK_SHADER_STAGE_VERTEX_BIT,0,sizeof(ppush),&ppush);
            vkCmdDrawIndexed(r.command,m_impl->particles_index_count,1,0,0,0);
            vkCmdEndRenderPass(r.command);
        }
        auto run_bloom=[&](VkFramebuffer fb_h,VkDescriptorSet ds_h,VkExtent2D extent,float mode) {
            auto bbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
            bbegin.renderPass=r.bloom_clear_pass;bbegin.framebuffer=fb_h;bbegin.renderArea={{0,0},extent};
            vkCmdBeginRenderPass(r.command,&bbegin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.bloom_pipeline);
            const VkViewport bvp{0,0,float(extent.width),float(extent.height),0,1};
            const VkRect2D bsc{{0,0},extent};
            vkCmdSetViewport(r.command,0,1,&bvp);vkCmdSetScissor(r.command,0,1,&bsc);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.bloom_layout,0,1,&ds_h,0,nullptr);
            const PostPush pp{{mode,0.f,0.f,0.f}};
            vkCmdPushConstants(r.command,r.bloom_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PostPush),&pp);
            vkCmdDraw(r.command,3,1,0,0);
            vkCmdEndRenderPass(r.command);
        };
        r.transition(r.images[1].handle,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
            VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,1,VK_IMAGE_ASPECT_DEPTH_BIT);
        if(sun_scale>0.f) {
            run_bloom(r.bloom_fb_a,m_impl->bloom_ds_hdr,bloom_lod0,0.f);
            run_bloom(r.bloom_fb_b,m_impl->bloom_ds_a,bloom_lod1,1.f);
            run_bloom(r.bloom_fb_c,m_impl->bloom_ds_b,bloom_lod2,1.f);
            // C115b: PS4 480x270 DoF premultiplied downsample (0x4c610459 + 0x435d0016) + RGBA blur (0xb1032a3f).
            auto run_dof=[&](VkFramebuffer fb_h,VkDescriptorSet ds_h,const PostPush &dpp) {
                auto dbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
                dbegin.renderPass=r.bloom_clear_pass;dbegin.framebuffer=fb_h;dbegin.renderArea={{0,0},{width/4,height/4}};
                vkCmdBeginRenderPass(r.command,&dbegin,VK_SUBPASS_CONTENTS_INLINE);
                vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.dof_pipeline);
                const VkViewport dvp{0,0,float(width/4),float(height/4),0,1};const VkRect2D dsc{{0,0},{width/4,height/4}};
                vkCmdSetViewport(r.command,0,1,&dvp);vkCmdSetScissor(r.command,0,1,&dsc);
                vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.dof_layout,0,1,&ds_h,0,nullptr);
                vkCmdPushConstants(r.command,r.dof_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PostPush),&dpp);
                vkCmdDraw(r.command,3,1,0,0);
                vkCmdEndRenderPass(r.command);
            };
            run_dof(r.dof_fb_a,m_impl->dof_ds_hdr,{{1.f/float(width),1.f/float(height),0.f,0.f}});
            run_dof(r.dof_fb_b,m_impl->dof_ds_a,{{1.f/float(width/4),1.f/float(height/4),1.f,0.f}});
        }
        auto pbegin=info<VkRenderPassBeginInfo>(VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO);
        pbegin.renderPass=r.post_pass;pbegin.framebuffer=r.post_framebuffer;pbegin.renderArea={{0,0},{width,height}};
        vkCmdBeginRenderPass(r.command,&pbegin,VK_SUBPASS_CONTENTS_INLINE);
        if (use_ps4_post) {
            vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_post_pipeline);
            vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_post_layout, 0, 1, &m_impl->ps4_post_ds, 0, nullptr);
            vkCmdPushConstants(r.command, r.ps4_post_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(push_zeros), push_zeros.data());
            vkCmdDraw(r.command, 3, 1, 0, 0);
        } else {
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.post_pipeline);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.post_layout,0,1,&m_impl->post_ds,0,nullptr);
            const PostPush pp{{sun_scale,2.5f,active_exposure,camera_position[1]}};
            vkCmdPushConstants(r.command,r.post_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PostPush),&pp);
            vkCmdDraw(r.command,3,1,0,0);
        }
        vkCmdEndRenderPass(r.command);
        if (use_ps4_post) {
            draw_ps4_stage(r.ps4_gamma_pass, r.ps4_gamma);
            draw_ps4_stage(r.post_pass, r.ps4_luma);
        }
        r.transition(r.images[1].handle,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
            VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT|VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT,
            1,VK_IMAGE_ASPECT_DEPTH_BIT);
        if(update_exposure) {
            r.transition(r.images[3].handle,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            r.transition(m_impl->luma_mid.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            VkImageBlit blit1{};
            blit1.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            blit1.srcOffsets[1]={int32_t(width),int32_t(height),1};
            blit1.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            blit1.dstOffsets[1]={120,68,1};
            vkCmdBlitImage(r.command,r.images[3].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_impl->luma_mid.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit1,VK_FILTER_LINEAR);
            r.transition(r.images[3].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            r.transition(m_impl->luma_mid.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            r.transition(m_impl->luma_small.handle,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                0,VK_ACCESS_TRANSFER_WRITE_BIT,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            VkImageBlit blit2{};
            blit2.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            blit2.srcOffsets[1]={120,68,1};
            blit2.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            blit2.dstOffsets[1]={16,16,1};
            vkCmdBlitImage(r.command,m_impl->luma_mid.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                m_impl->luma_small.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit2,VK_FILTER_LINEAR);
            r.transition(m_impl->luma_small.handle,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
            VkBufferImageCopy lcopy{};lcopy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};lcopy.imageExtent={16,16,1};
            vkCmdCopyImageToBuffer(r.command,m_impl->luma_small.handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,m_impl->luma_buf.handle,1,&lcopy);
            auto lhost=info<VkBufferMemoryBarrier>(VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER);
            lhost.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;lhost.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            lhost.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;lhost.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;
            lhost.buffer=m_impl->luma_buf.handle;lhost.size=VK_WHOLE_SIZE;
            vkCmdPipelineBarrier(r.command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&lhost,0,nullptr);
        }
        if (use_ps4_post) {
            VkClearValue opaque_clear{};
            opaque_clear.color = {{0.f, 0.f, 0.f, 1.f}};
            pbegin.renderPass = r.ps4_fxaa_pass;
            pbegin.framebuffer = r.ps4_fxaa.framebuffer;
            pbegin.clearValueCount = 1;
            pbegin.pClearValues = &opaque_clear;
            vkCmdBeginRenderPass(r.command, &pbegin, VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_fxaa.pipeline);
            vkCmdBindDescriptorSets(r.command, VK_PIPELINE_BIND_POINT_GRAPHICS, r.ps4_fxaa.layout,
                0, 1, &r.ps4_fxaa.set, 0, nullptr);
            vkCmdPushConstants(r.command, r.ps4_fxaa.layout, VK_SHADER_STAGE_FRAGMENT_BIT,
                0, sizeof(push_zeros), push_zeros.data());
            vkCmdDraw(r.command, 3, 1, 0, 0);
            vkCmdEndRenderPass(r.command);
        } else {
            pbegin.renderPass=r.fxaa_pass;pbegin.framebuffer=r.fxaa_framebuffer;
            vkCmdBeginRenderPass(r.command,&pbegin,VK_SUBPASS_CONTENTS_INLINE);
            vkCmdBindPipeline(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.fxaa_pipeline);
            vkCmdBindDescriptorSets(r.command,VK_PIPELINE_BIND_POINT_GRAPHICS,r.bloom_layout,0,1,&m_impl->fxaa_ds,0,nullptr);
            const PostPush fxaa{{sun_scale,1.f/float(width),1.f/float(height),0.f}};
            vkCmdPushConstants(r.command,r.bloom_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(PostPush),&fxaa);
            vkCmdDraw(r.command,3,1,0,0);
            vkCmdEndRenderPass(r.command);
        }
        if(r.queries) vkCmdWriteTimestamp(r.command,VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,r.queries,1);
        if(out_pixels || out_hdr_rgba) {
            VkBufferImageCopy copy{};copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={width,height,1};
            if(out_pixels) {
                vkCmdCopyImageToBuffer(r.command,r.images[0].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
            } else {
                r.transition(r.images[0].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
                r.transition(r.images[3].handle,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    VK_ACCESS_SHADER_READ_BIT,VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT);
                vkCmdCopyImageToBuffer(r.command,r.images[3].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,readback.handle,1,&copy);
                r.transition(r.images[3].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_ACCESS_TRANSFER_READ_BIT,VK_ACCESS_SHADER_READ_BIT,
                    VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
            }
            auto host=info<VkBufferMemoryBarrier>(VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER);
            host.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;host.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            host.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;host.buffer=readback.handle;host.size=VK_WHOLE_SIZE;
            vkCmdPipelineBarrier(r.command,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,0,nullptr,1,&host,0,nullptr);
        } else {
            r.transition(r.images[0].handle,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT,
                VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        }
        check(vkEndCommandBuffer(r.command),"end commands");
        auto submit=info<VkSubmitInfo>(VK_STRUCTURE_TYPE_SUBMIT_INFO);submit.commandBufferCount=1;submit.pCommandBuffers=&r.command;
        const auto started=std::chrono::steady_clock::now();
        check(vkQueueSubmit(r.queue,1,&submit,r.fence),"submit");
        check(vkWaitForFences(r.device,1,&r.fence,VK_TRUE,30'000'000'000ull),"wait for render");
        if (use_ps4_fog && !m_impl->ps4_fog_reported) {
            m_impl->ps4_fog_reported = true;
            if (m_impl->ps4_fog_noise_active) {
                std::printf("[U2 Native Vulkan] ADR-007 PS4 #24 -> #29 fog rendered (%ux%u -> %ux%u)\n",
                            width / 4, height / 4, width, height);
            } else {
                std::printf("[U2 Native Vulkan] ADR-007 PS4 #29 fog rendered (%ux%u)\n", width, height);
            }
        }
        if (use_ps4_post && !m_impl->ps4_post_reported) {
            m_impl->ps4_post_reported = true;
            std::printf("[U2 Native Vulkan] ADR-007 PS4 #48 -> #51 -> #52 -> #53 FXAA rendered (%ux%u)\n", width, height);
        }
        double gpu_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count();
        if(r.queries) {
            uint64_t ticks[2]{};
            check(vkGetQueryPoolResults(r.device,r.queries,0,2,sizeof(ticks),ticks,sizeof(uint64_t),VK_QUERY_RESULT_64_BIT),"read timestamps");
            const uint64_t mask=r.timestamp_bits==64 ? ~uint64_t(0) : (uint64_t(1)<<r.timestamp_bits)-1;
            gpu_ms=double((ticks[1]-ticks[0])&mask)*r.properties.limits.timestampPeriod/1e6;
        }
        if(out_pixels) {
            void *mapped=nullptr;check(vkMapMemory(r.device,readback.memory,0,readback.size,0,&mapped),"map readback");
            std::memcpy(out_pixels->data(),mapped,out_pixels->size()*sizeof(uint32_t));vkUnmapMemory(r.device,readback.memory);
        } else if(out_hdr_rgba) {
            void *mapped=nullptr;check(vkMapMemory(r.device,readback.memory,0,readback.size,0,&mapped),"map hdr readback");
            const auto *half=static_cast<const uint16_t *>(mapped);
            for(size_t i=0;i<out_hdr_rgba->size();++i) {
                const uint32_t h=half[i],s=(h&0x8000u)<<16,e=(h>>10)&0x1Fu,m=h&0x3FFu;
                uint32_t f=0;
                if(e==0) {
                    if(m) { uint32_t m2=m,e2=127-14; while((m2&0x400u)==0) { m2<<=1;--e2; } f=s|(e2<<23)|((m2&0x3FFu)<<13); }
                    else f=s;
                } else if(e==31) f=s|0x7F800000u|(m<<13);
                else f=s|((e+127-15)<<23)|(m<<13);
                (*out_hdr_rgba)[i]=std::bit_cast<float>(f);
            }
            vkUnmapMemory(r.device,readback.memory);
        }
        if(update_exposure) {
            void *lmapped=nullptr;
            if(vkMapMemory(r.device,m_impl->luma_buf.memory,0,m_impl->luma_buf.size,0,&lmapped)==VK_SUCCESS) {
                const auto *half=static_cast<const uint16_t *>(lmapped);
                std::array<float,16*16*4> rgba{};
                for(size_t i=0;i<rgba.size();++i) {
                    const uint32_t h=half[i],s=(h&0x8000u)<<16,e=(h>>10)&0x1Fu,m=h&0x3FFu;
                    uint32_t f=0;
                    if(e==0) {
                        if(m) { uint32_t m2=m,e2=127-14; while((m2&0x400u)==0) { m2<<=1;--e2; } f=s|(e2<<23)|((m2&0x3FFu)<<13); }
                        else f=s;
                    } else if(e==31) f=s|0x7F800000u|(m<<13);
                    else f=s|((e+127-15)<<23)|(m<<13);
                    rgba[i]=std::bit_cast<float>(f);
                }
                vkUnmapMemory(r.device,m_impl->luma_buf.memory);
                const float dt=(time>m_impl->last_exposure_time) ? (time-m_impl->last_exposure_time) : 0.016f;
                m_impl->last_exposure_time=time;
                m_impl->adapted_exposure=temple_compute_adaptive_exposure(rgba.data(),16*16,m_impl->adapted_exposure,dt);
            }
        }
        if(out_gpu_ms) *out_gpu_ms=gpu_ms;
        return true;
    } catch(const std::exception &e) {
        std::printf("[U2 Native Vulkan] frame failed: %s; retaining static preview\n",e.what());
        if(out_pixels) destroy(); // Direct textures must be released before their image.
        return false;
    }
}
bool render_vulkan_temple(const std::vector<U2NativeMeshPreview> &meshes,
    const std::vector<TempleMaterial> &materials,const U2NativeLightTable &lights,
    const std::array<float,16> &matrix,const std::array<float,3> &toward_light,std::vector<uint32_t> &out_pixels,
    const std::array<float,3> &camera_position,float sun_scale) {
    VulkanTempleSession session;
    return session.create(meshes,materials,lights) && session.render(matrix,toward_light,out_pixels,nullptr,camera_position,sun_scale);
}
} // namespace u2::standalone
