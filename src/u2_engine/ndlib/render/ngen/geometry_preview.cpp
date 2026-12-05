#include "geometry_preview.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <new>
#include <string_view>
#include <unordered_map>
#include <utility>

bool u2_native_ReadSimpleActorPlacements(std::vector<U2NativeActorPlacementPreview> *out,
    const uint8_t *page,size_t size,size_t metadata) {
    if(!out || !page || metadata>size || size-metadata<0x48) return false;
    const auto u32=[&](size_t at) { uint32_t n=0;for(unsigned b=0;b<4;++b)n|=uint32_t(page[at+b])<<(8*b);return n; };
    const auto u64=[&](size_t at) { uint64_t n=0;for(unsigned b=0;b<8;++b)n|=uint64_t(page[at+b])<<(8*b);return n; };
    const auto range=[&](uint64_t at,size_t bytes) { return at<=size && bytes<=size-at; };
    const uint64_t type=u64(metadata+8);
    constexpr char expected[]="SPAWNER_GROUP";
    if(!range(type,sizeof(expected)) || std::memcmp(page+type,expected,sizeof(expected))) return false;
    // menu-temple-ingame10: metadata 5290, pointer table 52E0, 45 records.
    // These are direct records (not the preceding tagged Default wrappers).
    const uint32_t count=u32(metadata+0x30);
    const uint64_t table=u64(metadata+0x28);
    if(count>size/8 || !range(table,size_t(count)*8) || table%8) return false;
    try {
        std::vector<U2NativeActorPlacementPreview> result;
        size_t text_budget=size;
        const auto text=[&](uint64_t at,std::string &s) {
            if(!range(at,1)) return false;
            const auto *end=static_cast<const uint8_t *>(std::memchr(page+at,0,size-at));
            if(!end || size_t(end-page-at)+1>text_budget) return false;
            text_budget-=size_t(end-page-at)+1;
            s.assign(reinterpret_cast<const char *>(page+at),end-(page+at));return true;
        };
        for(size_t i=0;i<count;++i) {
            const uint64_t at=u64(size_t(table)+i*8);
            if(at%16 || !range(at,0x90)) return false;
            // CRC("SimpleActor") = 516A073B; registration A20F90..A20FC0.
            if(u32(size_t(at)+0x40)!=0x516A073Bu) continue;
            // 4BDFE0..4BE14C: +60 parent, +0 position, +10 quaternion.
            // Parent composition is intentionally unsupported here.
            if(u64(size_t(at)+0x60) || u64(size_t(at)+0x58)!=metadata+0x20) return false;
            U2NativeActorPlacementPreview actor;
            if(!text(u64(size_t(at)+0x20),actor.name) || !text(u64(size_t(at)+0x48),actor.asset) ||
               actor.name.empty() || actor.asset.empty()) return false;
            for(size_t c=0;c<3;++c) actor.position[c]=std::bit_cast<float>(u32(size_t(at)+c*4));
            double norm=0;
            for(size_t c=0;c<4;++c) {
                actor.orientation[c]=std::bit_cast<float>(u32(size_t(at)+0x10+c*4));
                norm+=double(actor.orientation[c])*actor.orientation[c];
            }
            for(float v:actor.position) if(!std::isfinite(v)) return false;
            if(!std::isfinite(norm) || std::abs(norm-1)>0.00001) return false;
            // Optional PropertyMap at +0x68: decode ss-play-anim-on-spawn clip (0x45C51F9F / 0x9FD65E3F).
            const uint64_t pmap=u64(size_t(at)+0x68);
            if(pmap && pmap%8==0 && range(pmap,0x10)) {
                const uint64_t arr=u64(size_t(pmap));
                const uint32_t pcnt=u32(size_t(pmap)+8);
                if(arr%8==0 && pcnt<=64 && range(arr,size_t(pcnt)*16)) {
                    std::string state_script, anim_clip;
                    for(uint32_t k=0;k<pcnt;++k) {
                        const uint32_t kh=u32(size_t(arr)+size_t(k)*16);
                        if(kh!=0x45C51F9Fu && kh!=0x9FD65E3Fu) continue;
                        const uint64_t vp=u64(size_t(arr)+size_t(k)*16+8);
                        if(vp%8!=0 || !range(vp,0x10)) continue;
                        const uint16_t vt=uint16_t(u32(size_t(vp))&0xFFFFu);
                        if(vt!=5) continue;
                        const uint64_t dp=u64(size_t(vp)+8);
                        if(dp%8!=0 || !range(dp,8)) continue;
                        const uint64_t sp=u64(size_t(dp));
                        std::string val;
                        if(!text(sp,val)) continue;
                        if(kh==0x45C51F9Fu) state_script=std::move(val);
                        else if(kh==0x9FD65E3Fu) anim_clip=std::move(val);
                    }
                    if(state_script=="ss-play-anim-on-spawn" && !anim_clip.empty()) {
                        actor.spawn_anim_clip=std::move(anim_clip);
                    }
                }
            }
            result.push_back(std::move(actor));
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_PlaceActorGeometry(std::vector<U2NativeMeshPreview> *meshes,
    const U2NativeActorPlacementPreview &placement) {
    if(!meshes) return false;
    const auto &q=placement.orientation;
    double norm=0;for(float v:q) norm+=double(v)*v;
    if(!std::isfinite(norm) || std::abs(norm-1)>0.00001) return false;
    for(float v:placement.position) if(!std::isfinite(v)) return false;
    // Same xyzw rotation used by the parent-composition code at 4BE06E.
    const auto rotate=[&](std::array<float,3> p) {
        const std::array<float,3> t{2*(q[1]*p[2]-q[2]*p[1]),2*(q[2]*p[0]-q[0]*p[2]),2*(q[0]*p[1]-q[1]*p[0])};
        return std::array<float,3>{p[0]+q[3]*t[0]+q[1]*t[2]-q[2]*t[1],
            p[1]+q[3]*t[1]+q[2]*t[0]-q[0]*t[2],p[2]+q[3]*t[2]+q[0]*t[1]-q[1]*t[0]};
    };
    try {
        auto result=*meshes;
        for(auto &mesh:result) {
            for(auto &p:mesh.positions) {
                p=rotate(p);
                for(size_t c=0;c<3;++c) { p[c]+=placement.position[c];if(!std::isfinite(p[c])) return false; }
            }
            for(auto &n:mesh.normals) {
                const auto r=rotate({n[0],n[1],n[2]});
                for(size_t c=0;c<3;++c) { if(!std::isfinite(r[c])) return false;n[c]=r[c]; }
            }
        }
        *meshes=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_TextureImageMatchesReference(const U2NativeTextureReferencePreview &reference,
                                           const U2NativeTexturePreview &image) {
    const std::string_view name=image.cooked_name,key=reference.cooked_name;
    return !key.empty() && name.size()>=4 && name.ends_with(".ndb") && name.substr(0,name.size()-4)==key;
}

bool u2_native_BindGeometryTexturePreviews(std::vector<U2NativeMeshPreview> *meshes,
                                         const std::vector<U2NativeTexturePreview> &images) {
    if(!meshes || images.size()>INT32_MAX) return false;
    try {
        std::vector<int32_t> resolved;
        for(const auto &mesh:*meshes) for(const auto &reference:mesh.material_textures) {
            if(reference.texture_index<0 || reference.cooked_name.empty()) return false;
            int32_t match=-1;
            for(size_t i=0;i<images.size();++i) {
                if(!u2_native_TextureImageMatchesReference(reference,images[i])) continue;
                if(match>=0) return false; // No established rule for ambiguous snapshots.
                match=static_cast<int32_t>(i);
            }
            if(match<0) return false;
            resolved.push_back(match);
        }
        size_t at=0;
        for(auto &mesh:*meshes) for(auto &reference:mesh.material_textures)
            reference.image_index=resolved[at++];
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_ReadGeometryPreview(std::vector<U2NativeMeshPreview> *out,
                                   const uint8_t *page, size_t size, size_t metadata) {
    return u2_native_ReadGeometryPreviewMulti(out, &page, &size, 1, 0, metadata);
}

bool u2_native_ReadGeometryPreviewMulti(std::vector<U2NativeMeshPreview> *out,
                                        const uint8_t *const *pages, const size_t *sizes,
                                        size_t page_count, size_t page_index, size_t metadata) {
    if (!out || !pages || !sizes || !page_count || page_index >= page_count || !pages[page_index]) return false;
    const uint8_t *page = pages[page_index];
    const size_t size = sizes[page_index];
    if (metadata > size || 0x78 > size - metadata) return false;
    auto u16 = [](const uint8_t *p) { return uint16_t(p[0] | (uint16_t(p[1]) << 8)); };
    auto u32 = [](const uint8_t *p) { return uint32_t(p[0]) | (uint32_t(p[1])<<8) | (uint32_t(p[2])<<16) | (uint32_t(p[3])<<24); };
    auto u64 = [](const uint8_t *p) {
        uint64_t value=0;
        for (unsigned i=0;i<8;++i) value |= uint64_t(p[i]) << (i*8);
        return value;
    };
    auto read_half = [&u16](const uint8_t *p,float &value) {
        const uint16_t half=u16(p);
        const unsigned exponent=(half>>10)&31, fraction=half&1023;
        if (exponent==31) return false;
        const float magnitude=exponent ? std::ldexp(float(1024+fraction),int(exponent)-25)
                                       : std::ldexp(float(fraction),-24);
        value=(half&0x8000) ? -magnitude : magnitude;
        return true;
    };
    constexpr char type[] = "GEOMETRY_1";
    const uint64_t type_offset=u64(page+metadata+8);
    if (type_offset > size || sizeof(type) > size-type_offset ||
        std::memcmp(page+type_offset,type,sizeof(type))) return false;
    size_t total_size = 0;
    for (size_t p = 0; p < page_count; ++p) {
        if (!pages[p]) return false;
        total_size += sizes[p];
    }
    auto range = [pages,sizes,page_count](uint64_t address, size_t bytes, const uint8_t *&ptr, size_t &avail) {
        for (size_t p = 0; p < page_count; ++p) {
            const auto base=reinterpret_cast<uintptr_t>(pages[p]);
            if (address>=base && address-base<=sizes[p] && bytes<=sizes[p]-(address-base)) {
                const size_t off=static_cast<size_t>(address-base);
                ptr=pages[p]+off;
                avail=sizes[p]-off;
                return true;
            }
        }
        return false;
    };
    // GeoGroup mesh definitions: geometry payload+8/+10, stride 88 hex.
    // C29394/C29398 and C29660..C296F6; vertex count at MeshDesc+20
    // and stream count/pointer +28/+30 at C36E2E/C296EA2/C36F80..C36FAC.
    constexpr size_t mesh_entry_size=0x88;
    static_assert(0x60+sizeof(uint64_t)<=mesh_entry_size);
    const uint32_t count=u32(page+metadata+0x28);
    const uint8_t *records_ptr=nullptr;
    size_t records_avail=0;
    if (count && (!range(u64(page+metadata+0x30),0,records_ptr,records_avail) || count>records_avail/mesh_entry_size)) return false;
    try {
        // PrepareBinary C2B06F..C2B1EA: geometry payload+48/+50,
        // 72-byte material definitions, name pointer +0; MeshDesc name +48.
        // B26FC0 hashes unsigned bytes with CRC polynomial 04C11DB7, seed 0,
        // no final complement. Duplicate hashes retain the first table index.
        const auto material_hash=[](std::string_view name) {
            uint32_t hash=0;
            for(unsigned char byte : name) {
                hash^=uint32_t(byte)<<24;
                for(unsigned bit=0;bit<8;++bit) hash=(hash<<1)^((hash&0x80000000u) ? 0x04C11DB7u : 0u);
            }
            return hash;
        };
        size_t remaining_name_bytes=total_size;
        const auto material_text=[&](uint64_t address,std::string_view &text) {
            text={};
            if(!address) return true; // Original hash accepts NULL as empty (hash 0).
            const uint8_t *ptr=nullptr;
            size_t avail=0;
            if(!range(address,1,ptr,avail)) return false;
            const auto *end=static_cast<const uint8_t *>(std::memchr(ptr,0,avail));
            if(!end || size_t(end-ptr)+1>remaining_name_bytes) return false;
            remaining_name_bytes-=size_t(end-ptr)+1;
            text=std::string_view(reinterpret_cast<const char *>(ptr),end-ptr);
            return true;
        };
        const uint32_t materials=u32(page+metadata+0x68);
        const uint8_t *material_table=nullptr;
        size_t material_avail=0;
        if(materials>INT32_MAX || (materials && (!range(u64(page+metadata+0x70),0,material_table,material_avail) ||
            materials>material_avail/72))) return false;
        std::vector<std::pair<uint32_t,int32_t>> material_order;
        material_order.reserve(materials);
        for(uint32_t i=0;i<materials;++i) {
            std::string_view name;
            if(!material_text(u64(material_table+size_t(i)*72),name)) return false;
            material_order.emplace_back(material_hash(name),int32_t(i));
        }
        std::sort(material_order.begin(),material_order.end());
        // PrepareBinary C2BA2A..C2BC6A: geometry payload+38/+40,
        // 40-byte texture entries whose first pointer is the cooked name.
        const uint32_t textures=u32(page+metadata+0x58);
        const uint8_t *texture_table=nullptr;
        size_t texture_avail=0;
        if(textures>INT32_MAX || (textures && (!range(u64(page+metadata+0x60),0,texture_table,texture_avail) ||
            textures>texture_avail/40))) return false;
        std::vector<std::pair<uint32_t,int32_t>> texture_order;
        texture_order.reserve(textures);
        for(uint32_t i=0;i<textures;++i) {
            std::string_view name;
            if(!material_text(u64(texture_table+size_t(i)*40),name)) return false;
            texture_order.emplace_back(material_hash(name),int32_t(i));
        }
        std::sort(texture_order.begin(),texture_order.end());
        size_t remaining_texture_refs=total_size/40;
        size_t remaining_parameter_refs=total_size/24,remaining_parameter_components=total_size/4;
        std::vector<U2NativeMeshPreview> result;
        result.reserve(count);
        size_t remaining_positions=total_size/12;
        size_t remaining_indices=total_size/2;
        for (size_t i=0;i<count;++i) {
            const auto *record=records_ptr+i*mesh_entry_size;
            const uint32_t vertices=u32(record+0x20), streams=u32(record+0x28);
            const uint32_t indices=u32(record+0x24);
            const uint8_t *index_data=nullptr;
            size_t index_avail=0;
            if (!indices || indices%3 || indices>remaining_indices ||
                !range(u64(record+0x40),size_t(indices)*2,index_data,index_avail)) return false;
            remaining_indices-=indices;
            const uint8_t *stream=nullptr,*attribute=nullptr,*data=nullptr,*name_ptr=nullptr;
            size_t stream_avail=0,attr_avail=0,data_avail=0,name_avail=0;
            if (!vertices || vertices>65536 || vertices>remaining_positions || !streams ||
                !range(u64(record+0x30),0,stream,stream_avail) || streams>stream_avail/24 ||
                !range(u64(record+8),1,name_ptr,name_avail)) return false;
            remaining_positions-=vertices;
            const auto *desc=stream;
            if (u16(desc)!=1 || u16(desc+2)!=12 || u32(desc+4)!=vertices*12 ||
                !range(u64(desc+8),4,attribute,attr_avail) || u32(attribute)!=0x060C0000 ||
                !range(u64(desc+0x10),vertices*12,data,data_avail)) return false;
            const auto *end=static_cast<const uint8_t *>(std::memchr(name_ptr,0,name_avail));
            if (!end) return false;
            U2NativeMeshPreview mesh;
            mesh.name.assign(reinterpret_cast<const char *>(name_ptr),end-name_ptr);
            std::string_view material_name;
            if(!material_text(u64(record+0x48),material_name)) return false;
            mesh.material_name=material_name;
            mesh.material_name_hash=material_hash(material_name);
            const auto material=std::lower_bound(material_order.begin(),material_order.end(),
                std::pair<uint32_t,int32_t>{mesh.material_name_hash,0});
            if(material!=material_order.end() && material->first==mesh.material_name_hash)
                mesh.material_index=material->second;
            if(mesh.material_index>=0) {
                const auto *definition=material_table+size_t(mesh.material_index)*72;
                const uint32_t parameters=u32(definition+0x34);
                const uint64_t parameter_address=u64(definition+0x20);
                const uint8_t *parameter_table=nullptr;
                size_t param_avail=0;
                if(parameters>remaining_parameter_refs || (parameters &&
                    (parameter_address%8 || !range(parameter_address,0,parameter_table,param_avail) ||
                     parameters>param_avail/24))) return false;
                remaining_parameter_refs-=parameters;
                mesh.material_parameters.reserve(parameters);
                for(size_t p=0;p<parameters;++p) {
                    const auto *parameter=parameter_table+p*24;
                    const uint32_t components=u32(parameter+0x10);
                    const uint64_t value_address=u64(parameter+8);
                    const uint8_t *values=nullptr;
                    size_t val_avail=0;
                    std::string_view parameter_name;
                    if(!components || components>4 || components>remaining_parameter_components ||
                        value_address%4 || !range(value_address,size_t(components)*4,values,val_avail) ||
                        !material_text(u64(parameter),parameter_name) || parameter_name.empty()) return false;
                    remaining_parameter_components-=components;
                    U2NativeMaterialParameterPreview owned;
                    owned.name=parameter_name;
                    owned.values.reserve(components);
                    for(size_t c=0;c<components;++c) {
                        const float value=std::bit_cast<float>(u32(values+c*4));
                        if(!std::isfinite(value)) return false;
                        owned.values.push_back(value);
                    }
                    mesh.material_parameters.push_back(std::move(owned));
                }
                const uint32_t references=u32(definition+0x38);
                const uint8_t *reference_table=nullptr;
                size_t ref_avail=0;
                if(references>remaining_texture_refs || (references &&
                    (!range(u64(definition+0x28),0,reference_table,ref_avail) || references>ref_avail/40))) return false;
                remaining_texture_refs-=references;
                mesh.material_textures.reserve(references);
                for(size_t r=0;r<references;++r) {
                    const auto *reference=reference_table+r*40;
                    std::string_view parameter,source,cooked;
                    if(!material_text(u64(reference),parameter) || !material_text(u64(reference+8),source) ||
                        !material_text(u64(reference+16),cooked)) return false;
                    U2NativeTextureReferencePreview texture;
                    texture.parameter_name=parameter;texture.source_path=source;texture.cooked_name=cooked;
                    texture.cooked_name_hash=material_hash(cooked);
                    const auto found=std::lower_bound(texture_order.begin(),texture_order.end(),
                        std::pair<uint32_t,int32_t>{texture.cooked_name_hash,0});
                    if(found==texture_order.end() || found->first!=texture.cooked_name_hash) return false;
                    texture.texture_index=found->second;
                    mesh.material_textures.push_back(std::move(texture));
                }
            }
            for (size_t s=0;s<streams;++s) {
                const auto *extra=stream+s*24;
                const uint16_t attributes=u16(extra);
                const uint8_t *definitions=nullptr;
                size_t def_avail=0;
                if (!attributes || attributes>4 || !range(u64(extra+8),size_t(attributes)*4,definitions,def_avail)) return false;
                for (size_t a=0;a<attributes;++a) {
                    if (definitions[a*4]==1) {
                        const uint8_t *uv_data=nullptr;
                        size_t uv_avail=0;
                        if (!mesh.texcoords.empty() || attributes!=1 || u32(definitions)!=0x22040001 ||
                            u16(extra+2)!=4 || u32(extra+4)!=vertices*4 ||
                            !range(u64(extra+16),size_t(vertices)*4,uv_data,uv_avail)) return false;
                        mesh.texcoords.resize(vertices);
                        for (size_t v=0;v<vertices;++v) for (size_t component=0;component<2;++component)
                            if (!read_half(uv_data+v*4+component*2,mesh.texcoords[v][component])) {
                                if (page_count <= 2) return false;
                                mesh.texcoords[v][component]=0.f;
                            }
                    }
                    if (definitions[a*4]==12) {
                        const uint8_t *skin_data=nullptr;
                        size_t skin_avail=0;
                        if (!mesh.skin_indices.empty() || attributes!=1 || u32(definitions)!=0x2204000Cu ||
                            u16(extra+2)!=4 || u32(extra+4)!=vertices*4 ||
                            !range(u64(extra+16),size_t(vertices)*4,skin_data,skin_avail)) return false;
                        mesh.skin_indices.resize(vertices);
                        for (size_t v=0;v<vertices;++v) {
                            for (size_t c=0;c<4;++c) mesh.skin_indices[v][c]=skin_data[v*4+c];
                        }
                        continue;
                    }
                    if (definitions[a*4]==4) {
                        const uint8_t *vcol_data=nullptr;
                        size_t vcol_avail=0;
                        if (!mesh.vertex_colors.empty() || attributes!=1 || u32(definitions)!=0x0A080004u ||
                            u16(extra+2)!=8 || u32(extra+4)!=vertices*8 ||
                            !range(u64(extra+16),size_t(vertices)*8,vcol_data,vcol_avail)) return false;
                        mesh.vertex_colors.resize(vertices);
                        for (size_t v=0;v<vertices;++v) for (size_t component=0;component<4;++component)
                            if (!read_half(vcol_data+v*8+component*2,mesh.vertex_colors[v][component])) {
                                if (page_count <= 2) return false;
                                mesh.vertex_colors[v][component]=0.f;
                            }
                        continue;
                    }
                    if (definitions[a*4]!=2) continue;
                    const uint8_t *normal_data=nullptr;
                    size_t norm_avail=0;
                    if (!mesh.normals.empty() || attributes!=1 || u32(definitions)!=0x0A080002 ||
                        u16(extra+2)!=8 || u32(extra+4)!=vertices*8 ||
                        !range(u64(extra+16),size_t(vertices)*8,normal_data,norm_avail)) return false;
                    mesh.normals.resize(vertices);
                    for (size_t v=0;v<vertices;++v) for (size_t component=0;component<4;++component)
                        if (!read_half(normal_data+v*8+component*2,mesh.normals[v][component])) {
                            if (page_count <= 2) return false;
                            mesh.normals[v][component]=0.f;
                        }
                }
            }
            // The complete MeshDesc array above bounds the +0x60 pointer read.
            if (const uint64_t address=u64(record+0x60)) {
                const uint8_t *block=nullptr;
                size_t avail=0;
                if (address%8 || !range(address,0x28,block,avail)) return false;
                const uint32_t total=u32(block+4);
                const uint8_t *counts=nullptr,*offsets=nullptr,*joints=nullptr,*weights=nullptr;
                const uint64_t count_address=u64(block+8),offset_address=u64(block+0x10);
                const uint64_t joint_address=u64(block+0x18),weight_address=u64(block+0x20);
                if (!total || total>total_size/4 || count_address%2 || offset_address%2 ||
                    joint_address%2 || weight_address%4 ||
                    !range(count_address,size_t(vertices)*2,counts,avail) ||
                    !range(offset_address,size_t(vertices)*2,offsets,avail) ||
                    !range(joint_address,size_t(total)*2,joints,avail) ||
                    !range(weight_address,size_t(total)*4,weights,avail)) return false;
                for (size_t n=0;n<total;++n)
                    if (u16(joints+n*2)>=256 ||
                        !std::isfinite(std::bit_cast<float>(u32(weights+n*4)))) return false;
                mesh.global_skin_indices.assign(vertices,{});
                mesh.skin_weights.resize(vertices);
                for (size_t v=0;v<vertices;++v) {
                    const size_t lanes=u16(counts+v*2),offset=u16(offsets+v*2);
                    if (!lanes || lanes>4 || offset>total || lanes>total-offset) return false;
                    for (size_t lane=0;lane<lanes;++lane) {
                        mesh.global_skin_indices[v][lane]=uint8_t(u16(joints+(offset+lane)*2));
                        mesh.skin_weights[v][lane]=std::bit_cast<float>(u32(weights+(offset+lane)*4));
                    }
                }
                if (mesh.skin_indices.empty()) mesh.skin_indices=mesh.global_skin_indices;
            }
            mesh.positions.resize(vertices);
            mesh.triangles.resize(indices/3);
            for (size_t triangle=0;triangle<mesh.triangles.size();++triangle) {
                for (size_t corner=0;corner<3;++corner) {
                    const uint16_t index=u16(index_data+(triangle*3+corner)*2);
                    if (index>=vertices) return false;
                    mesh.triangles[triangle][corner]=index;
                }
            }
            for (size_t v=0;v<vertices;++v) {
                for (size_t axis=0;axis<3;++axis) {
                    const float value=std::bit_cast<float>(u32(data+v*12+axis*4));
                    if (!std::isfinite(value)) return false;
                    mesh.positions[v][axis]=value;
                }
            }
            result.push_back(std::move(mesh));
        }

        // C113: the prototype stream is a zero-filled slot. The relocated
        // GEOMETRY_1 instance records own the actual lighting for each submesh.
        const auto local_range = [page,size](uint64_t address, size_t alignment,
                                             size_t count, size_t stride) -> const uint8_t * {
            const auto base=reinterpret_cast<uintptr_t>(page);
            if (address<base || address%alignment || address-base>size ||
                count>(size-(address-base))/stride) return nullptr;
            return page+size_t(address-base);
        };
        std::unordered_map<std::string_view,const uint8_t *> instance_submeshes;
        const auto collect_instance_submeshes = [&]() {
            const size_t instances=u32(page+metadata+0x48);
            if (!instances) return true;
            if (metadata%8) return false;
            const auto *table=local_range(u64(page+metadata+0x50),8,instances,8);
            if (!table) return false;
            size_t remaining_submeshes=size/0x50;
            size_t remaining_names=size;
            for (size_t i=0;i<instances;++i) {
                const auto *instance=local_range(u64(table+i*8),8,1,0x38);
                if (!instance) return false;
                const size_t submeshes=u32(instance+0x20);
                if (!submeshes) continue;
                const auto *entries=local_range(u64(instance+0x30),8,submeshes,0x50);
                if (!entries || submeshes>remaining_submeshes) return false;
                remaining_submeshes-=submeshes;
                for (size_t j=0;j<submeshes;++j) {
                    const auto *entry=entries+j*0x50;
                    const auto *name=local_range(u64(entry),1,1,1);
                    if (!name) return false;
                    const size_t bound=std::min(remaining_names,size-size_t(name-page));
                    const auto *end=static_cast<const uint8_t *>(std::memchr(name,0,bound));
                    if (!end || end==name) return false;
                    const size_t length=size_t(end-name);
                    remaining_names-=length+1;
                    const auto [it,inserted]=instance_submeshes.emplace(
                        std::string_view(reinterpret_cast<const char *>(name),length),entry);
                    // This preview has no instance selection for repeated names.
                    if (!inserted) it->second=nullptr;
                }
            }
            return true;
        };
        if (collect_instance_submeshes()) for (auto &mesh : result) {
            const auto found=instance_submeshes.find(mesh.name);
            if (found==instance_submeshes.end() || !found->second) continue;
            const auto *entry=found->second;
            const size_t stream_count=u32(entry+0x10);
            const auto *streams=local_range(u64(entry+0x18),8,stream_count,24);
            if (!streams) continue;
            const size_t vertices=mesh.positions.size();
            const uint8_t *baked=nullptr;
            for (size_t s=0;s<stream_count;++s) {
                const auto *desc=streams+s*24;
                if (u16(desc)!=1) continue;
                const auto *definition=local_range(u64(desc+8),4,1,4);
                if (!definition || u32(definition)!=0x0A080008u) continue;
                if (baked || u16(desc+2)!=8 || u32(desc+4)!=vertices*8) {
                    baked=nullptr;
                    break;
                }
                baked=local_range(u64(desc+0x10),2,vertices,8);
                if (!baked) break;
            }
            if (!baked) continue;
            std::vector<std::array<float,4>> values(vertices);
            bool nonzero=false, finite=true;
            for (size_t v=0;v<vertices && finite;++v) {
                for (size_t c=0;c<4;++c) {
                    if (!read_half(baked+v*8+c*2,values[v][c])) {
                        finite=false;
                        break;
                    }
                    nonzero|=values[v][c]!=0.f;
                }
            }
            if (finite && nonzero) mesh.baked_radiosity=std::move(values);
        }
        *out=std::move(result);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool u2_native_ReadForegroundSectionPreviewMulti(
    U2NativeForegroundSectionPreview *out,
    const uint8_t *const *pages,const size_t *sizes,size_t page_count,
    size_t page_index,size_t metadata) {
    if (!out || !pages || !sizes || !page_count || page_index >= page_count) return false;
    const uint8_t *page = pages[page_index];
    const size_t size = sizes[page_index];
    if (!page || metadata > size || size - metadata < 0x38) return false;

    const auto u32 = [](const uint8_t *p) { uint32_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto u64 = [](const uint8_t *p) { uint64_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };

    const auto range = [&](uint64_t address, size_t bytes, const uint8_t *&ptr, size_t &avail) -> bool {
        if (!address) return false;
        for (size_t p = 0; p < page_count; ++p) {
            if (!pages[p]) continue;
            const auto base = reinterpret_cast<uintptr_t>(pages[p]);
            if (address >= base && address - base <= sizes[p] && bytes <= sizes[p] - (address - base)) {
                const size_t off = static_cast<size_t>(address - base);
                ptr = pages[p] + off;
                avail = sizes[p] - off;
                return true;
            }
        }
        return false;
    };

    constexpr char kFgType[] = "FOREGROUND_SECTION_2";
    const uint64_t type_offset = u64(page + metadata + 0x08);
    if (type_offset > size || sizeof(kFgType) > size - type_offset ||
        std::memcmp(page + type_offset, kFgType, sizeof(kFgType)) != 0)
        return false;

    const uint32_t count = u32(page + metadata + 0x10);
    const uint32_t magic = u32(page + metadata + 0x14);
    if (magic != 0x12345u || count == 0 || count > 512) return false;

    const uint8_t *name_ptr = nullptr;
    size_t name_avail = 0;
    if (!range(u64(page + metadata + 0x20), 1, name_ptr, name_avail)) return false;
    const auto *name_end = static_cast<const uint8_t *>(std::memchr(name_ptr, 0, name_avail));
    if (!name_end) return false;

    const uint8_t *table_ptr = nullptr;
    size_t table_avail = 0;
    if (!range(u64(page + metadata + 0x30), size_t(count) * 8, table_ptr, table_avail)) return false;

    try {
        U2NativeForegroundSectionPreview parsed;
        parsed.prototype_name.assign(reinterpret_cast<const char *>(name_ptr), size_t(name_end - name_ptr));
        parsed.section_hash = u64(page + metadata + 0x28);
        parsed.joint_hashes.resize(count);
        for (uint32_t i = 0; i < count; ++i) {
            parsed.joint_hashes[i] = u64(table_ptr + size_t(i) * 8);
        }
        *out = std::move(parsed);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_ReadJointHierarchyPreviewMulti(
    U2NativeJointHierarchyPreview *out,
    const uint8_t *const *pages,const size_t *sizes,size_t page_count,
    size_t page_index,size_t metadata) {
    if (!out || !pages || !sizes || !page_count || page_index >= page_count) return false;
    const uint8_t *page = pages[page_index];
    const size_t size = sizes[page_index];
    if (!page || metadata > size || size - metadata < 0x58) return false;

    const auto u16 = [](const uint8_t *p) { uint16_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto u32 = [](const uint8_t *p) { uint32_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto u64 = [](const uint8_t *p) { uint64_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto f32 = [&u32](const uint8_t *p) { return std::bit_cast<float>(u32(p)); };

    const auto range = [&](uint64_t address, size_t bytes, const uint8_t *&ptr, size_t &avail) -> bool {
        if (!address) return false;
        for (size_t p = 0; p < page_count; ++p) {
            if (!pages[p]) continue;
            const auto base = reinterpret_cast<uintptr_t>(pages[p]);
            if (address >= base && address - base <= sizes[p] && bytes <= sizes[p] - (address - base)) {
                const size_t off = static_cast<size_t>(address - base);
                ptr = pages[p] + off;
                avail = sizes[p] - off;
                return true;
            }
        }
        return false;
    };

    constexpr char kJhType[] = "JOINT_HIERARCHY";
    const uint64_t type_offset = u64(page + metadata + 0x08);
    if (type_offset > size || sizeof(kJhType) > size - type_offset ||
        std::memcmp(page + type_offset, kJhType, sizeof(kJhType)) != 0)
        return false;

    const uint32_t magic = u32(page + metadata + 0x14);
    const uint32_t joint_count = u32(page + metadata + 0x24);
    if (magic != 0x12345u || joint_count == 0 || joint_count > 512) return false;

    const uint8_t *blob = nullptr;
    size_t blob_avail = 0;
    if (!range(u64(page + metadata + 0x28), 0x50, blob, blob_avail)) return false;

    const uint32_t blob_magic = u32(blob + 0x00);
    const uint32_t hierarchy_hash = u32(blob + 0x04);
    const uint32_t blob_bytes = u32(blob + 0x08);
    const uint16_t num_total = u16(blob + 0x0C);
    const uint16_t num_animated = u16(blob + 0x0E);
    const uint32_t local_bind_off = u32(blob + 0x28);
    const uint32_t inv_bind_off = u32(blob + 0x30);
    const uint32_t cmd_table_off = u32(blob + 0x40);
    if (blob_magic != 0x41480106u || blob_bytes < 0x50 || blob_bytes > blob_avail ||
        num_total != joint_count || num_animated > num_total)
        return false;

    const size_t xform_bytes = size_t(joint_count) * 48;
    if (local_bind_off > blob_bytes || xform_bytes > blob_bytes - local_bind_off ||
        inv_bind_off > blob_bytes || xform_bytes > blob_bytes - inv_bind_off)
        return false;

    const uint8_t *joint_table = nullptr;
    size_t joint_avail = 0;
    if (!range(u64(page + metadata + 0x38), size_t(joint_count) * 16, joint_table, joint_avail))
        return false;

    try {
        U2NativeJointHierarchyPreview parsed;
        parsed.hierarchy_hash = hierarchy_hash;
        parsed.num_animated_joints = num_animated;
        parsed.joints.resize(joint_count);

        for (uint32_t i = 0; i < joint_count; ++i) {
            auto &dst = parsed.joints[i];
            const uint8_t *entry = joint_table + size_t(i) * 16;
            dst.hash = u32(entry + 0x00);

            const uint8_t *name_ptr = nullptr;
            size_t name_avail = 0;
            if (!range(u64(entry + 0x08), 1, name_ptr, name_avail)) return false;
            const auto *name_end = static_cast<const uint8_t *>(std::memchr(name_ptr, 0, name_avail));
            if (!name_end) return false;
            dst.name.assign(reinterpret_cast<const char *>(name_ptr), size_t(name_end - name_ptr));

            const uint8_t *loc = blob + local_bind_off + size_t(i) * 48;
            const uint8_t *inv = blob + inv_bind_off + size_t(i) * 48;
            for (size_t k = 0; k < 4; ++k) {
                dst.local_scale[k] = f32(loc + k * 4);
                dst.local_rotation[k] = f32(loc + 16 + k * 4);
                dst.local_translation[k] = f32(loc + 32 + k * 4);
                if (i < num_animated) {
                    if ((k < 3 && (!std::isfinite(dst.local_scale[k]) || !std::isfinite(dst.local_translation[k]))) ||
                        !std::isfinite(dst.local_rotation[k]))
                        return false;
                }
            }
            for (size_t row = 0; row < 3; ++row) {
                for (size_t col = 0; col < 4; ++col) {
                    const float v = f32(inv + row * 16 + col * 4);
                    if (!std::isfinite(v)) return false;
                    dst.inv_bind_rows[row][col] = v;
                }
            }
        }
        if (cmd_table_off != 0 && cmd_table_off <= blob_bytes) {
            for (size_t d = cmd_table_off, count = 0;
                 count < 16 && blob_bytes - d >= 8; d += 8, ++count) {
                const uint16_t byte_size = u16(blob + d + 2);
                const size_t offset = u32(blob + d + 4);
                if (!byte_size || offset > blob_bytes || byte_size > blob_bytes - offset) break;
                const size_t end = offset + byte_size;
                for (size_t at = offset; end - at >= 8;) {
                    const uint16_t opcode = u16(blob + at);
                    // proto: 0329(8), 042f(10), 042f(10), 032c(8),
                    // 032d(8), 0427(10), 0328(8); yak starts with 0328.
                    // The high byte counts the u16 operands, excluding the opcode.
                    const size_t operands = opcode >> 8;
                    if (operands != 3 && operands != 4) break;
                    const size_t command_bytes = (operands + 1) * 2;
                    if (command_bytes > end - at) break;
                    if (opcode == 0x0328) {
                        const size_t records = size_t(u16(blob + at + 2)) * 4;
                        const size_t rel_off = u16(blob + at + 6);
                        if (rel_off > byte_size || records > (byte_size - rel_off) / 4) return false;
                        for (size_t r = 0; r < records; ++r) {
                            const uint8_t *rec = blob + offset + rel_off + r * 4;
                            const int32_t child = int32_t(u16(rec) >> 4) - 1;
                            const int32_t parent = int32_t(u16(rec + 2) >> 4) - 1;
                            if (child >= 0 && child < int32_t(joint_count) &&
                                (parent == -1 || (parent >= 0 && parent < int32_t(joint_count))))
                                parsed.joints[child].parent_index = parent;
                        }
                    }
                    at += command_bytes;
                }
            }
        }
        *out = std::move(parsed);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_ComputeSkinMatrices(
    const U2NativeJointHierarchyPreview &jh,
    const std::vector<std::array<float, 16>> &world_matrices,
    std::vector<std::array<float, 16>> *out_skin) {
    const size_t count=jh.num_animated_joints;
    if (!out_skin || !count || count>jh.joints.size() || world_matrices.size()<count) return false;
    try {
        std::vector<std::array<float, 16>> skin(count);
        for (size_t j=0;j<count;++j) {
            const auto &world=world_matrices[j];
            const auto &inv=jh.joints[j].inv_bind_rows;
            for (float v:world) if (!std::isfinite(v)) return false;
            for (const auto &row:inv) for (float v:row) if (!std::isfinite(v)) return false;
            for (size_t row=0;row<4;++row)
                for (size_t col=0;col<4;++col) {
                    float value=0.f;
                    for (size_t k=0;k<4;++k)
                        value+=world[row*4+k]*(k<3 ? inv[k][col] : (col==3 ? 1.f : 0.f));
                    if (!std::isfinite(value)) return false;
                    skin[j][row*4+col]=value;
                }
        }
        *out_skin=std::move(skin);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool u2_native_SkinMeshLBS(
    const U2NativeMeshPreview &mesh,
    const std::vector<std::array<float, 16>> &skin_matrices,
    std::vector<std::array<float, 3>> *out_positions,
    std::vector<std::array<float, 4>> *out_normals) {
    const size_t count=mesh.positions.size();
    const auto &indices = mesh.global_skin_indices.empty() ? mesh.skin_indices : mesh.global_skin_indices;
    const bool skin_normals = out_normals && !mesh.normals.empty();
    if (!out_positions || !count || indices.size()!=count ||
        mesh.skin_weights.size()!=count || skin_matrices.empty() ||
        (skin_normals && mesh.normals.size()!=count)) return false;
    try {
        for (const auto &matrix:skin_matrices)
            for (float v:matrix) if (!std::isfinite(v)) return false;
        std::vector<std::array<float, 3>> positions(count);
        std::vector<std::array<float, 4>> normals;
        if (skin_normals) normals.resize(count);
        for (size_t v=0;v<count;++v) {
            const auto &pos=mesh.positions[v];
            for (float value:pos) if (!std::isfinite(value)) return false;
            std::array<float,4> blended{};
            std::array<float,3> blended_n{};
            if (skin_normals) {
                for (float value:mesh.normals[v]) if (!std::isfinite(value)) return false;
            }
            for (size_t lane=0;lane<4;++lane) {
                const float w=mesh.skin_weights[v][lane];
                if (!std::isfinite(w)) return false;
                if (w==0.f) continue;
                const size_t idx=indices[v][lane];
                if (idx>=skin_matrices.size()) return false;
                const auto &matrix=skin_matrices[idx];
                for (size_t row=0;row<4;++row) {
                    const float transformed=matrix[row*4]*pos[0]+matrix[row*4+1]*pos[1]+
                        matrix[row*4+2]*pos[2]+matrix[row*4+3];
                    if (!std::isfinite(transformed)) return false;
                    blended[row]+=w*transformed;
                    if (!std::isfinite(blended[row])) return false;
                }
                if (skin_normals) {
                    const auto &nrm=mesh.normals[v];
                    for (size_t row=0;row<3;++row) {
                        const float tn=matrix[row*4]*nrm[0]+matrix[row*4+1]*nrm[1]+
                            matrix[row*4+2]*nrm[2];
                        if (!std::isfinite(tn)) return false;
                        blended_n[row]+=w*tn;
                    }
                }
            }
            std::copy_n(blended.begin(),3,positions[v].begin());
            if (skin_normals) {
                const float len=std::hypot(blended_n[0],std::hypot(blended_n[1],blended_n[2]));
                if (len>1e-8f && std::isfinite(len)) {
                    normals[v]={blended_n[0]/len,blended_n[1]/len,blended_n[2]/len,mesh.normals[v][3]};
                } else {
                    normals[v]=mesh.normals[v];
                }
            }
        }
        *out_positions=std::move(positions);
        if (skin_normals) *out_normals=std::move(normals);
        return true;
    } catch (const std::bad_alloc &) { return false; }
}

bool u2_native_SkinPositionsLBS(
    const U2NativeMeshPreview &mesh,
    const std::vector<std::array<float, 16>> &skin_matrices,
    std::vector<std::array<float, 3>> *out_positions) {
    return u2_native_SkinMeshLBS(mesh, skin_matrices, out_positions, nullptr);
}

namespace {
bool compute_world_matrices_from_srt(
    const U2NativeJointHierarchyPreview &jh,
    const std::vector<std::array<float, 3>> &scales,
    const std::vector<std::array<float, 4>> &rotations,
    const std::vector<std::array<float, 3>> &translations,
    std::vector<std::array<float, 16>> *out_world) {
    const size_t count = jh.num_animated_joints;
    if (!out_world || !count || count > jh.joints.size() ||
        scales.size() < count || rotations.size() < count || translations.size() < count)
        return false;
    try {
        std::vector<std::array<float, 16>> world(count);
        for (size_t i = 0; i < count; ++i) {
            const int32_t parent = jh.joints[i].parent_index;
            if (parent < -1 || (parent >= 0 && size_t(parent) >= i)) return false;
            const auto &s = scales[i];
            const auto &q = rotations[i];
            const auto &t = translations[i];
            for (float v : s) if (!std::isfinite(v)) return false;
            for (float v : q) if (!std::isfinite(v)) return false;
            for (float v : t) if (!std::isfinite(v)) return false;
            const float x = q[0], y = q[1], z = q[2], w = q[3];
            const std::array<float, 16> local{
                (1 - 2*y*y - 2*z*z)*s[0], (2*x*y - 2*z*w)*s[1], (2*x*z + 2*y*w)*s[2], t[0],
                (2*x*y + 2*z*w)*s[0], (1 - 2*x*x - 2*z*z)*s[1], (2*y*z - 2*x*w)*s[2], t[1],
                (2*x*z - 2*y*w)*s[0], (2*y*z + 2*x*w)*s[1], (1 - 2*x*x - 2*y*y)*s[2], t[2],
                0, 0, 0, 1};
            for (float v : local) if (!std::isfinite(v)) return false;
            if (parent < 0) {
                world[i] = local;
            } else {
                for (size_t row = 0; row < 4; ++row)
                    for (size_t col = 0; col < 4; ++col)
                        for (size_t k = 0; k < 4; ++k)
                            world[i][row*4 + col] += world[parent][row*4 + k] * local[k*4 + col];
            }
            for (float v : world[i]) if (!std::isfinite(v)) return false;
        }
        *out_world = std::move(world);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}
} // namespace

bool u2_native_ComputeJointWorldBindMatrices(
    const U2NativeJointHierarchyPreview &jh,
    std::vector<std::array<float, 16>> *out_world) {
    const size_t count = jh.num_animated_joints;
    if (!out_world || !count || count > jh.joints.size()) return false;
    try {
        std::vector<std::array<float, 3>> scales(count);
        std::vector<std::array<float, 4>> rotations(count);
        std::vector<std::array<float, 3>> translations(count);
        for (size_t i = 0; i < count; ++i) {
            const auto &joint = jh.joints[i];
            scales[i] = {joint.local_scale[0], joint.local_scale[1], joint.local_scale[2]};
            rotations[i] = joint.local_rotation;
            translations[i] = {joint.local_translation[0], joint.local_translation[1], joint.local_translation[2]};
        }
        return compute_world_matrices_from_srt(jh, scales, rotations, translations, out_world);
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_ReadAnimFrameMulti(
    U2NativeAnimClipPreview *out,
    const uint8_t *const *pages, const size_t *sizes, size_t page_count,
    size_t page_index, size_t metadata,
    uint32_t frame_index, float frac) {
    if (!out || !pages || !sizes || !page_count || page_index >= page_count || !std::isfinite(frac)) return false;
    const float t_frac = std::clamp(frac, 0.0f, 1.0f);
    const uint8_t *page = pages[page_index];
    const size_t size = sizes[page_index];
    if (!page || metadata > size || size - metadata < 0x40) return false;

    const auto u16 = [](const uint8_t *p) { uint16_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto u32 = [](const uint8_t *p) { uint32_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto u64 = [](const uint8_t *p) { uint64_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
    const auto f32 = [&u32](const uint8_t *p) { return std::bit_cast<float>(u32(p)); };
    const auto f16 = [&u16](const uint8_t *p) -> float {
        const uint16_t h = u16(p);
        const uint32_t sign = uint32_t(h & 0x8000u) << 16;
        const uint32_t exp = (h >> 10) & 0x1Fu;
        const uint32_t mant = h & 0x3FFu;
        uint32_t bits = 0;
        if (exp == 0) {
            if (mant == 0) {
                bits = sign;
            } else {
                uint32_t m = mant, e = 127 - 14;
                while ((m & 0x400u) == 0) { m <<= 1; --e; }
                bits = sign | (e << 23) | ((m & 0x3FFu) << 13);
            }
        } else if (exp == 31) {
            bits = sign | 0x7F800000u | (mant << 13);
        } else {
            bits = sign | ((exp + (127 - 15)) << 23) | (mant << 13);
        }
        return std::bit_cast<float>(bits);
    };
    const auto range = [&](uint64_t address, size_t bytes, const uint8_t *&ptr, size_t &avail) -> bool {
        if (!address) return false;
        for (size_t p = 0; p < page_count; ++p) {
            if (!pages[p]) continue;
            const auto base = reinterpret_cast<uintptr_t>(pages[p]);
            if (address >= base && address - base <= sizes[p] && bytes <= sizes[p] - (address - base)) {
                const size_t off = static_cast<size_t>(address - base);
                ptr = pages[p] + off;
                avail = sizes[p] - off;
                return true;
            }
        }
        return false;
    };

    constexpr char kAnimType[] = "ANIM";
    const uint64_t type_offset = u64(page + metadata + 0x08);
    if (type_offset > size || sizeof(kAnimType) > size - type_offset ||
        std::memcmp(page + type_offset, kAnimType, sizeof(kAnimType)) != 0)
        return false;

    const uint64_t name_offset = u64(page + metadata + 0x00);
    if (name_offset > size) return false;
    const auto *name_ptr = page + name_offset;
    const auto *name_end = static_cast<const uint8_t *>(std::memchr(name_ptr, 0, size - name_offset));
    if (!name_end) return false;

    if (u32(page + metadata + 0x14) != 0x12345u) return false;

    const uint8_t *blob = nullptr;
    size_t blob_avail = 0;
    if (!range(u64(page + metadata + 0x28), 0x50, blob, blob_avail)) return false;

    const uint32_t blob_magic = u32(blob + 0x00);
    const uint32_t hierarchy_hash = u32(blob + 0x04);
    const uint32_t blob_bytes = u32(blob + 0x08);
    const uint16_t chunk_count = u16(blob + 0x0C);
    const uint16_t frame_count = u16(blob + 0x0E);
    const float fps = f32(blob + 0x1C);
    const uint32_t first_hdr = u32(blob + 0x30);
    const uint16_t num_static = u16(blob + 0x36);
    if (blob_magic != 0x41430104u || blob_bytes < 0x50 || blob_bytes > blob_avail ||
        !chunk_count || chunk_count > 4 || frame_count == 0 ||
        !num_static || num_static > 512 ||
        !std::isfinite(fps) || fps <= 0.0f ||
        first_hdr < 0x30 + size_t(chunk_count) * 16 || first_hdr > blob_bytes)
        return false;

    try {
        U2NativeAnimClipPreview parsed;
        parsed.name.assign(reinterpret_cast<const char *>(name_ptr), size_t(name_end - name_ptr));
        parsed.hierarchy_hash = hierarchy_hash;
        parsed.frame_count = frame_count;
        parsed.fps = fps;
        std::vector<U2NativeAnimJointSamplePreview> by_joint(512);
        for (uint16_t j = 0; j < 512; ++j) {
            by_joint[j].joint_index = j;
            by_joint[j].channel_mask = 0;
        }
        uint16_t max_joint_plus_1 = 0;
        constexpr float kInvSqrt2 = 0.7071067811865475f;
        constexpr float kScale15 = kInvSqrt2 / 32768.0f;
        constexpr float kScale16 = kInvSqrt2 / 65536.0f;
        constexpr float kInv32768 = 1.0f / 32768.0f;
        constexpr uint8_t kByteSwap32[16] = {3, 2, 1, 0, 7, 6, 5, 4, 11, 10, 9, 8, 15, 14, 13, 12};

        const auto quat_mul = [](const std::array<float, 4> &a, const std::array<float, 4> &b) -> std::array<float, 4> {
            return {
                a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
                a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
                a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
                a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
            };
        };
        const auto exp_map_quat = [](const std::array<float, 4> &v) -> std::array<float, 4> {
            // ELF 0xD3DE0C..0xD3DE5B / 0xE5CFD0..0xE5D030: Taylor sinc(r) & cos(r) in r^2.
            const float r2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
            const float s = ((-0.00018759677186608315f * r2 + 0.008323054760694504f) * r2 - 0.1666666716337204f) * r2 + 1.0f;
            const float c = ((-0.001292107393965125f * r2 + 0.04157479852437973f) * r2 - 0.5f) * r2 + 1.0f;
            return {v[0] * s, v[1] * s, v[2] * s, c};
        };
        const auto u64_le = [](const uint8_t *p) { uint64_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };
        const auto i16_le = [](const uint8_t *p) { int16_t v = 0; std::memcpy(&v, p, sizeof(v)); return v; };

        const uint32_t frame_a = frame_index % frame_count;
        const uint32_t frame_b = (frame_a + 1u) % frame_count;
        const bool interp_b = (t_frac > 0.0f && frame_a != frame_b);
        const size_t key_slots = interp_b ? 2u : 1u;

        for (size_t c = 0; c < chunk_count; ++c) {
            const size_t desc_off = 0x30 + c * 16;
            const uint32_t chunk_hdr = u32(blob + desc_off + 0x00);
            const uint32_t chunk_end = u32(blob + desc_off + 0x08);
            if (chunk_hdr < first_hdr || chunk_hdr > chunk_end || chunk_end > blob_bytes)
                return false;

            std::array<std::array<std::array<uint8_t, 16>, 137>, 2> kc_raw{};
            std::array<std::array<std::array<float, 4>, 137>, 2> kc_vec{};
            bool has_any_cmd = false;

            for (size_t at = chunk_hdr, cmd = 0; cmd < 32 && chunk_end - at >= 2; ++cmd) {
                const uint16_t opcode = u16(blob + at);
                const uint8_t op_id = uint8_t(opcode & 0xFFu);
                if (op_id == 0) break;
                const size_t operands = opcode >> 8;
                if (operands < 2 || operands > 8) return false;
                const size_t cmd_bytes = (operands + 1) * 2;
                if (cmd_bytes > chunk_end - at) return false;

                if (opcode == 0x0316) {
                    const size_t param1 = u16(blob + at + 2);
                    const size_t rel_off = u16(blob + at + 6);
                    const size_t table_off = chunk_hdr + rel_off;
                    const size_t data_off = table_off + param1 * 2;
                    if (table_off > chunk_end || param1 > (chunk_end - table_off) / 2 ||
                        data_off > chunk_end || param1 * 6 > chunk_end - data_off)
                        return false;
                    for (size_t i = 0; i < param1; ++i) {
                        const uint16_t ch = u16(blob + table_off + i * 2) >> 4;
                        if (ch >= size_t(num_static) * 3u) continue;
                        const uint16_t j = uint16_t(ch / 3);
                        max_joint_plus_1 = std::max(max_joint_plus_1, uint16_t(j + 1));
                        auto &smp = by_joint[j];
                        std::array<float, 3> vals{};
                        for (size_t k = 0; k < 3; ++k) {
                            vals[k] = f16(blob + data_off + i * 6 + k * 2);
                            if (!std::isfinite(vals[k])) return false;
                        }
                        if (ch % 3 == 0) {
                            smp.channel_mask |= 1u;
                            smp.scale = vals;
                        } else if (ch % 3 == 2) {
                            smp.channel_mask |= 4u;
                            smp.translation = vals;
                        }
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x0318) {
                    const size_t param1 = u16(blob + at + 2);
                    const size_t rel_off = u16(blob + at + 6);
                    const size_t table_off = chunk_hdr + rel_off;
                    const size_t data_off = table_off + param1 * 2;
                    if (table_off > chunk_end || param1 > (chunk_end - table_off) / 2 ||
                        data_off > chunk_end || param1 * 6 > chunk_end - data_off)
                        return false;
                    for (size_t i = 0; i < param1; ++i) {
                        const uint16_t ch = u16(blob + table_off + i * 2) >> 4;
                        if (ch >= size_t(num_static) * 3u || ch % 3 != 1) continue;
                        const uint16_t j = uint16_t(ch / 3);
                        max_joint_plus_1 = std::max(max_joint_plus_1, uint16_t(j + 1));
                        auto &smp = by_joint[j];
                        smp.channel_mask |= 2u;
                        const uint8_t *r = blob + data_off + i * 6;
                        const uint16_t w0 = uint16_t((uint16_t(r[0]) << 8) | r[1]);
                        const uint16_t w1 = uint16_t((uint16_t(r[2]) << 8) | r[3]);
                        const uint16_t w2 = uint16_t((uint16_t(r[4]) << 8) | r[5]);
                        const uint32_t largest = w2 & 3u;
                        const float c0 = float(int32_t(w0 & ~1u) - 0x8000) * kScale15;
                        const float c1 = float(int32_t(w1 & ~1u) - 0x8000) * kScale15;
                        const float c2 = float(int32_t(int16_t(w2) & ~7)) * kScale16;
                        const float rem_sq = std::max(0.0f, 1.0f - (c0 * c0 + c1 * c1 + c2 * c2));
                        const float w_val = std::sqrt(rem_sq);
                        std::array<float, 4> q{c0, c1, c2, 0.0f};
                        if (largest != 3u) q[3] = q[largest];
                        q[largest] = w_val;
                        smp.rotation = q;
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x060B) {
                    // ELF 0xD3B900: bitstream unpack for frameA (slot 0) and optionally frameB (slot 1).
                    const uint16_t num_flags = u16(blob + at + 2);
                    const size_t num_items = num_flags & 0x7FFu;
                    const size_t bw_stride = (num_flags >> 15) & 1u;
                    const size_t rel_off = u16(blob + at + 6) & 0xFFFCu;
                    const size_t kc_off = u16(blob + at + 8);
                    const size_t frame_off = u16(blob + at + 10);
                    const size_t frame_stride = u16(blob + at + 12);
                    if ((kc_off & 0x1Fu) != 0) return false;
                    const size_t kc_idx = kc_off >> 5;
                    if (kc_idx + num_items > 136) return false;
                    const size_t bw_base = chunk_hdr + rel_off;
                    if (bw_base >= chunk_end || (bw_stride && num_items > chunk_end - bw_base)) return false;
                    const uint32_t frames[2] = {frame_a, frame_b};
                    for (size_t slot = 0; slot < key_slots; ++slot) {
                        const size_t stream_base = size_t(chunk_end) + frame_off + size_t(frames[slot]) * frame_stride;
                        if (stream_base >= blob_bytes) return false;
                        size_t bit_pos = 0;
                        for (size_t i = 0; i < num_items; ++i) {
                            const uint8_t bw = blob[bw_base + i * bw_stride];
                            kc_raw[slot][kc_idx + i].fill(0);
                            if (bw > 0) {
                                const size_t num_bytes = ((size_t(bw) - 1u) >> 3) + 1u;
                                if (num_bytes > 16) return false;
                                const size_t byte_start = bit_pos >> 3;
                                const unsigned shift_l = unsigned(bit_pos & 7u);
                                const unsigned shift_r = 8u - shift_l;
                                if (stream_base + byte_start + num_bytes + (shift_l ? 1u : 0u) > blob_bytes)
                                    return false;
                                for (size_t b = 0; b < num_bytes; ++b) {
                                    const uint8_t b0 = blob[stream_base + byte_start + b];
                                    const uint8_t val = shift_l
                                        ? uint8_t((uint32_t(b0) << shift_l) | (uint32_t(blob[stream_base + byte_start + b + 1]) >> shift_r))
                                        : b0;
                                    kc_raw[slot][kc_idx + i][kByteSwap32[b]] = val;
                                }
                                bit_pos += bw;
                            }
                        }
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x041B) {
                    // ELF 0xD3D9B0 + 0xD46700: dequantize 3D vectors (min + scale * q) in keyCache.
                    const uint16_t num_flags = u16(blob + at + 2);
                    const size_t num_items = num_flags & 0x7FFu;
                    const size_t desc_stride = ((num_flags >> 13) & 4u);
                    const size_t rel_off = u16(blob + at + 6) & 0xFFFCu;
                    const size_t kc_off = u16(blob + at + 8);
                    if ((kc_off & 0x1Fu) != 0) return false;
                    const size_t kc_idx = kc_off >> 5;
                    if (kc_idx + num_items > 136) return false;
                    const size_t fmt_base = chunk_hdr + rel_off;
                    const size_t desc_base = fmt_base + num_items * 16;
                    if (fmt_base > chunk_end || num_items * 16 > chunk_end - fmt_base ||
                        desc_base + (desc_stride ? num_items * 4 : 4) > chunk_end)
                        return false;
                    std::array<std::array<float, 4>, 2> prev_vec{};
                    for (size_t i = 0; i < num_items; ++i) {
                        const uint64_t q0 = u64_le(blob + fmt_base + i * 16);
                        const uint64_t q1 = u64_le(blob + fmt_base + i * 16 + 8);
                        const float sx = std::bit_cast<float>(uint32_t((q0 >> 33) & 0x7FFFFE00u));
                        const float sy = std::bit_cast<float>(uint32_t((q0 >> 11) & 0x7FFFFC00u));
                        const float sz = std::bit_cast<float>(uint32_t((q0 << 10) & 0x7FFFFC00u));
                        const float mx = std::bit_cast<float>(uint32_t((q1 >> 32) & 0xFFFFFC00u));
                        const float my = std::bit_cast<float>(uint32_t((q1 >> 10) & 0xFFFFF800u));
                        const float mz = std::bit_cast<float>(uint32_t(q1 << 11));
                        const uint32_t d = u32(blob + desc_base + i * desc_stride);
                        const unsigned bx = d & 0x3Fu;
                        const unsigned by = (d >> 8) & 0x3Fu;
                        const unsigned bz_off = (d >> 16) & 0xFFu;
                        const unsigned bz = (d >> 24) & 0x3Fu;
                        // ELF 0xD3DA62..0xD3DB33 + 0xD467EA..0xD46891: inter-item predictive channel selectors (0=none, 1..3=prev.x/y/z).
                        const unsigned px = (d >> 6) & 3u;
                        const unsigned py = (d >> 14) & 3u;
                        const unsigned pz = (d >> 30) & 3u;
                        if (bx > 31 || by > 31 || bz > 31 || bx + by > 64 || bz_off + bz > 64) return false;
                        for (size_t slot = 0; slot < key_slots; ++slot) {
                            const uint32_t w0 = u32(kc_raw[slot][kc_idx + i].data());
                            const uint32_t w1 = u32(kc_raw[slot][kc_idx + i].data() + 4);
                            const uint64_t bits = (uint64_t(w0) << 32) | uint64_t(w1);
                            const uint32_t qx = bx ? uint32_t((bits >> (64u - bx)) & ((1u << bx) - 1u)) : 0u;
                            const uint32_t qy = by ? uint32_t((bits >> (64u - bx - by)) & ((1u << by) - 1u)) : 0u;
                            const uint32_t qz = bz ? uint32_t((bits >> (64u - bz_off - bz)) & ((1u << bz) - 1u)) : 0u;
                            const auto &pv = prev_vec[slot];
                            const std::array<float, 4> vec{
                                mx + sx * float(qx) + (px ? pv[px - 1u] : 0.0f),
                                my + sy * float(qy) + (py ? pv[py - 1u] : 0.0f),
                                mz + sz * float(qz) + (pz ? pv[pz - 1u] : 0.0f),
                                0.0f,
                            };
                            if (!std::isfinite(vec[0]) || !std::isfinite(vec[1]) || !std::isfinite(vec[2])) return false;
                            prev_vec[slot] = vec;
                            kc_vec[slot][kc_idx + i] = vec;
                        }
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x041D) {
                    // ELF 0xD3DCE0: exponential map * single base quaternion (SoA pairs of int16 / 32768).
                    const size_t num_items = u16(blob + at + 2) & 0x7FFu;
                    const size_t rel_off = u16(blob + at + 6) & 0xFFFCu;
                    const size_t kc_off = u16(blob + at + 8);
                    if ((kc_off & 0x1Fu) != 0) return false;
                    const size_t kc_idx = kc_off >> 5;
                    if (kc_idx + num_items > 136) return false;
                    const size_t fmt_base = chunk_hdr + rel_off;
                    const size_t pairs = (num_items + 1u) / 2u;
                    if (fmt_base > chunk_end || pairs * 16 > chunk_end - fmt_base) return false;
                    for (size_t p = 0; p < pairs; ++p) {
                        const uint8_t *src = blob + fmt_base + p * 16;
                        for (size_t lane = 0; lane < 2; ++lane) {
                            const size_t i = p * 2 + lane;
                            if (i >= num_items) break;
                            const std::array<float, 4> q_base{
                                float(i16_le(src + (0 + lane) * 2)) * kInv32768,
                                float(i16_le(src + (2 + lane) * 2)) * kInv32768,
                                float(i16_le(src + (4 + lane) * 2)) * kInv32768,
                                float(i16_le(src + (6 + lane) * 2)) * kInv32768,
                            };
                            for (size_t slot = 0; slot < key_slots; ++slot) {
                                kc_vec[slot][kc_idx + i] = quat_mul(q_base, exp_map_quat(kc_vec[slot][kc_idx + i]));
                            }
                        }
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x041E) {
                    // ELF 0xD3DF20: q_left * exp(v) * q_right (interleaved int16 / 32768).
                    const size_t num_items = u16(blob + at + 2) & 0x7FFu;
                    const size_t rel_off = u16(blob + at + 6) & 0xFFFCu;
                    const size_t kc_off = u16(blob + at + 8);
                    if ((kc_off & 0x1Fu) != 0) return false;
                    const size_t kc_idx = kc_off >> 5;
                    if (kc_idx + num_items > 136) return false;
                    const size_t fmt_base = chunk_hdr + rel_off;
                    if (fmt_base > chunk_end || num_items * 16 > chunk_end - fmt_base) return false;
                    for (size_t i = 0; i < num_items; ++i) {
                        const uint8_t *src = blob + fmt_base + i * 16;
                        const std::array<float, 4> q_left{
                            float(i16_le(src + 0)) * kInv32768, float(i16_le(src + 4)) * kInv32768,
                            float(i16_le(src + 8)) * kInv32768, float(i16_le(src + 12)) * kInv32768,
                        };
                        const std::array<float, 4> q_right{
                            float(i16_le(src + 2)) * kInv32768, float(i16_le(src + 6)) * kInv32768,
                            float(i16_le(src + 10)) * kInv32768, float(i16_le(src + 14)) * kInv32768,
                        };
                        for (size_t slot = 0; slot < key_slots; ++slot) {
                            kc_vec[slot][kc_idx + i] = quat_mul(quat_mul(q_left, exp_map_quat(kc_vec[slot][kc_idx + i])), q_right);
                        }
                    }
                    has_any_cmd = true;
                } else if (opcode == 0x040F || opcode == 0x0410) {
                    // ELF 0xD3C540 (LERP vec) / 0xD3C6D0 (shortest-arc quat NLERP).
                    const size_t num_items = u16(blob + at + 2) & 0x7FFu;
                    const size_t rel_off = u16(blob + at + 6) & 0xFFFCu;
                    const size_t kc_off = u16(blob + at + 8);
                    if ((kc_off & 0x1Fu) != 0) return false;
                    const size_t kc_idx = kc_off >> 5;
                    if (kc_idx + num_items > 136) return false;
                    const size_t tbl_base = chunk_hdr + rel_off;
                    if (tbl_base > chunk_end || num_items * 2 > chunk_end - tbl_base) return false;
                    for (size_t i = 0; i < num_items; ++i) {
                        const uint16_t ch = u16(blob + tbl_base + i * 2) >> 4;
                        if (ch >= size_t(num_static) * 3u) continue;
                        const uint16_t j = uint16_t(ch / 3);
                        max_joint_plus_1 = std::max(max_joint_plus_1, uint16_t(j + 1));
                        auto &smp = by_joint[j];
                        const auto &va = kc_vec[0][kc_idx + i];
                        if (opcode == 0x040F) {
                            std::array<float, 3> out_v{va[0], va[1], va[2]};
                            if (interp_b) {
                                const auto &vb = kc_vec[1][kc_idx + i];
                                for (size_t k = 0; k < 3; ++k) out_v[k] = va[k] + t_frac * (vb[k] - va[k]);
                            }
                            if (ch % 3 == 0) { smp.channel_mask |= 1u; smp.scale = out_v; }
                            else if (ch % 3 == 2) { smp.channel_mask |= 4u; smp.translation = out_v; }
                        } else if (ch % 3 == 1) {
                            std::array<float, 4> out_q = va;
                            if (interp_b) {
                                const auto &vb = kc_vec[1][kc_idx + i];
                                const float dot = va[0] * vb[0] + va[1] * vb[1] + va[2] * vb[2] + va[3] * vb[3];
                                const float sign = dot < 0.0f ? -1.0f : 1.0f;
                                for (size_t k = 0; k < 4; ++k)
                                    out_q[k] = (1.0f - t_frac) * va[k] + t_frac * sign * vb[k];
                                const float len = std::sqrt(out_q[0] * out_q[0] + out_q[1] * out_q[1] +
                                                            out_q[2] * out_q[2] + out_q[3] * out_q[3]);
                                if (len > 1e-8f) for (float &v : out_q) v /= len;
                            }
                            smp.channel_mask |= 2u;
                            smp.rotation = out_q;
                        }
                    }
                    has_any_cmd = true;
                } else {
                    return false;
                }
                at += cmd_bytes;
            }
            if (!has_any_cmd) return false;
        }
        for (size_t j = 0; j < max_joint_plus_1; ++j) {
            if (by_joint[j].channel_mask) parsed.samples.push_back(by_joint[j]);
        }
        if (parsed.samples.empty()) return false;
        *out = std::move(parsed);
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_ReadAnimPreviewMulti(
    U2NativeAnimClipPreview *out,
    const uint8_t *const *pages, const size_t *sizes, size_t page_count,
    size_t page_index, size_t metadata) {
    return u2_native_ReadAnimFrameMulti(out, pages, sizes, page_count, page_index, metadata, 0u, 0.0f);
}

static bool init_pose_srt_from_clip(
    const U2NativeJointHierarchyPreview &jh,
    const U2NativeAnimClipPreview &clip,
    std::vector<std::array<float, 3>> *scales,
    std::vector<std::array<float, 4>> *rotations,
    std::vector<std::array<float, 3>> *translations) {
    const size_t count = jh.num_animated_joints;
    if (!count || count > jh.joints.size() || clip.hierarchy_hash != jh.hierarchy_hash)
        return false;
    scales->resize(count);
    rotations->resize(count);
    translations->resize(count);
    for (size_t i = 0; i < count; ++i) {
        const auto &joint = jh.joints[i];
        (*scales)[i] = {joint.local_scale[0], joint.local_scale[1], joint.local_scale[2]};
        (*rotations)[i] = joint.local_rotation;
        (*translations)[i] = {joint.local_translation[0], joint.local_translation[1], joint.local_translation[2]};
    }
    for (const auto &sample : clip.samples) {
        if (sample.joint_index >= count) return false;
        if (sample.channel_mask & 1u) (*scales)[sample.joint_index] = sample.scale;
        if (sample.channel_mask & 2u) (*rotations)[sample.joint_index] = sample.rotation;
        if (sample.channel_mask & 4u) (*translations)[sample.joint_index] = sample.translation;
    }
    return true;
}

bool u2_native_EvaluateAnimPoseWorld(
    const U2NativeJointHierarchyPreview &jh,
    const U2NativeAnimClipPreview &clip,
    std::vector<std::array<float, 16>> *out_world) {
    if (!out_world || clip.samples.empty()) return false;
    try {
        std::vector<std::array<float, 3>> scales;
        std::vector<std::array<float, 4>> rotations;
        std::vector<std::array<float, 3>> translations;
        if (!init_pose_srt_from_clip(jh, clip, &scales, &rotations, &translations))
            return false;
        return compute_world_matrices_from_srt(jh, scales, rotations, translations, out_world);
    } catch (const std::bad_alloc &) {
        return false;
    }
}

bool u2_native_EvaluateAnimPoseBlended(
    const U2NativeJointHierarchyPreview &jh,
    const U2NativeAnimClipPreview &clip_a,
    const U2NativeAnimClipPreview &clip_b,
    float alpha,
    std::vector<std::array<float, 16>> *out_world) {
    if (!out_world || !std::isfinite(alpha) || (clip_a.samples.empty() && clip_b.samples.empty()))
        return false;
    const float t = std::clamp(alpha, 0.0f, 1.0f);
    try {
        std::vector<std::array<float, 3>> s_a, s_b;
        std::vector<std::array<float, 4>> r_a, r_b;
        std::vector<std::array<float, 3>> t_a, t_b;
        if (!init_pose_srt_from_clip(jh, clip_a, &s_a, &r_a, &t_a) ||
            !init_pose_srt_from_clip(jh, clip_b, &s_b, &r_b, &t_b))
            return false;
        const size_t count = jh.num_animated_joints;
        for (size_t i = 0; i < count; ++i) {
            for (size_t k = 0; k < 3; ++k) {
                s_a[i][k] = s_a[i][k] + (s_b[i][k] - s_a[i][k]) * t;
                t_a[i][k] = t_a[i][k] + (t_b[i][k] - t_a[i][k]) * t;
            }
            const float dot = r_a[i][0] * r_b[i][0] + r_a[i][1] * r_b[i][1] +
                              r_a[i][2] * r_b[i][2] + r_a[i][3] * r_b[i][3];
            const float sign = dot < 0.0f ? -1.0f : 1.0f;
            std::array<float, 4> q{};
            for (size_t k = 0; k < 4; ++k)
                q[k] = r_a[i][k] + (sign * r_b[i][k] - r_a[i][k]) * t;
            const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            if (n > 1e-8f) {
                for (float &c : q) c /= n;
            } else {
                q = {0.0f, 0.0f, 0.0f, 1.0f};
            }
            r_a[i] = q;
        }
        return compute_world_matrices_from_srt(jh, s_a, r_a, t_a, out_world);
    } catch (const std::bad_alloc &) {
        return false;
    }
}
