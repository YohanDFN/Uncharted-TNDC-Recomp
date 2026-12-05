#include "texture_preview.h"
#include <array>
#include <algorithm>
#include <bit>
#include <cstring>
#include <cmath>
#include <fstream>
#include <new>
#include <utility>

bool u2_native_DecodeTextureMipChain(std::vector<U2NativeTexturePixels> *out,
    uint32_t format,uint32_t width,uint32_t height,uint32_t mip_count,const uint8_t *data,size_t bytes) {
    const bool bc1=format==71 || format==72,bc3=format==77 || format==78,bc4=format==80,bgra8=format==87 || format==91,bc5=format==83;
    // Match the single-level decoders' dimension bound and prevent invalid shifts.
    if(!out || !data || !width || !height || width>4096 || height>4096 || !mip_count ||
       mip_count>static_cast<uint32_t>(std::bit_width(std::max(width,height))) || !(bc1 || bc3 || bc4 || bgra8 || bc5)) return false;
    try {
        std::vector<U2NativeTexturePixels> result;
        result.reserve(mip_count);
        size_t offset=0;
        for(uint32_t mip=0;mip<mip_count;++mip) {
            const uint32_t w=std::max(1u,width>>mip),h=std::max(1u,height>>mip);
            const size_t step=bgra8 ? ((size_t(w)+7)&~size_t{7})*((size_t(h)+7)&~size_t{7})*4
                : (((size_t(w)+3)/4+7)&~size_t{7})*(((size_t(h)+3)/4+7)&~size_t{7})*((bc5 || bc3) ? 16 : 8);
            if(offset>bytes || step>bytes-offset) return false;
            auto &pixels=result.emplace_back();
            const bool ok=bc5 ? u2_native_DecodeThinBc5Preview(&pixels,data+offset,step,w,h)
                : bc3 ? u2_native_DecodeThinBc3Preview(&pixels,data+offset,step,w,h,format==78)
                : bc4 ? u2_native_DecodeThinBc4Preview(&pixels,data+offset,step,w,h)
                : bc1 ? u2_native_DecodeThinBc1Preview(&pixels,data+offset,step,w,h,format==72)
                : u2_native_DecodeThinBgra8Preview(&pixels,data+offset,step,w,h,format==91);
            if(!ok) return false;
            offset+=step;
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_ReadTextureTablePreview(std::vector<U2NativeTexturePreview> *out,
    const uint8_t *page,size_t size,size_t metadata,const uint8_t *vram,size_t vram_size) {
    if(!out || !page || !vram || metadata>size || 0x40>size-metadata || vram_size>16*1024*1024) return false;
    const auto u32=[](const uint8_t *p) { return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24); };
    const auto u64=[](const uint8_t *p) { uint64_t n=0;for(unsigned i=0;i<8;++i) n|=uint64_t(p[i])<<(8*i);return n; };
    const uint64_t type=u64(page+metadata+8);
    constexpr char expected[]="TEXTURE_TABLE";
    if(type>size || sizeof(expected)>size-type || std::memcmp(page+type,expected,sizeof(expected))) return false;
    const auto range=[&](uint64_t address,size_t bytes,size_t &offset) {
        const auto base=reinterpret_cast<uintptr_t>(page);
        if(address<base || address-base>size || bytes>size-(address-base)) return false;
        offset=size_t(address-base);return true;
    };
    size_t string_budget=size;
    const auto text=[&](uint64_t address,std::string &out_text) {
        size_t at=0;if(!range(address,1,at)) return false;
        const auto *end=static_cast<const uint8_t *>(std::memchr(page+at,0,size-at));
        if(!end || size_t(end-page-at)+1>string_budget) return false;
        string_budget-=size_t(end-page-at)+1;
        out_text.assign(reinterpret_cast<const char *>(page+at),end-page-at);return true;
    };
    // Original TEXTURE_TABLE login at 48EC43..48EC5C: count, uint32 UIDs,
    // resource-name pointers, descriptor pointers. Descriptors are 64 bytes.
    const uint32_t count=u32(page+metadata+0x20);
    size_t keys=0,names=0,descriptors=0;
    if(count>INT32_MAX || (count &&
        (!range(u64(page+metadata+0x28),0,keys) || count>(size-keys)/4 ||
         !range(u64(page+metadata+0x30),0,names) || count>(size-names)/8 ||
         !range(u64(page+metadata+0x38),0,descriptors) || count>(size-descriptors)/8))) return false;
    try {
        std::vector<U2NativeTexturePreview> result;
        result.reserve(count);
        size_t compressed_budget=vram_size,decoded_budget=16*1024*1024;
        for(size_t i=0;i<count;++i) {
            size_t descriptor=0;
            if(!range(u64(page+descriptors+i*8),64,descriptor)) return false;
            const auto *d=page+descriptor;
            U2NativeTexturePreview image;
            image.uid=u32(page+keys+i*4);
            if(!image.uid || image.uid==UINT32_MAX || image.uid!=u32(d+0x14)) return false;
            image.vram_offset=u64(d+8);
            const uint32_t bytes=u32(d+0x10);
            image.layers=u32(d+0x18);image.format=u32(d+0x1C);image.flags=u32(d+0x20);
            image.mip_count=u32(d+0x24);image.width=u32(d+0x28);image.height=u32(d+0x2C);image.layout_tag=u32(d+0x34);
            if(!bytes || bytes>compressed_budget || image.vram_offset>vram_size || bytes>vram_size-image.vram_offset ||
               !image.width || !image.height || !image.layers || !image.mip_count ||
               image.mip_count>static_cast<uint32_t>(std::bit_width(std::max(image.width,image.height))) ||
               !text(u64(page+names+i*8),image.resource_name) || !text(u64(d+0x38),image.cooked_name)) return false;
            compressed_budget-=bytes;
            image.resident_blocks.assign(vram+image.vram_offset,vram+image.vram_offset+bytes);
            // Scoped to the supported small resident Thin layouts.
            // Large tag-3 images and other formats remain compressed snapshots.
            const bool bc1=(image.format==71 && image.flags==0x01000000) ||
                           (image.format==72 && image.flags==0x010F0000);
            const bool bc3=(image.format==77 && image.flags==0x01000000) ||
                           (image.format==78 && image.flags==0x010F0000);
            const bool bc4=image.format==80 && (image.flags==0x01000000 || image.flags==0x010F0000);
            const bool bgra8=(image.format==87 && image.flags==0x01000000) ||
                             (image.format==91 && image.flags==0x010F0000);
            const bool bc5=image.format==83 && image.flags==0x01000000;
            if((bc1 || bc3 || bc4 || bgra8 || bc5) && image.layers==1 && image.layout_tag==2 && image.width<=64 && image.height<=64 &&
               std::has_single_bit(image.width) && std::has_single_bit(image.height)) {
                size_t required=0;
                for(uint32_t mip=0;mip<image.mip_count;++mip) {
                    const size_t w=std::max(1u,image.width>>mip),h=std::max(1u,image.height>>mip);
                    if(bc1 || bc3 || bc4 || bc5) required+=(((w+3)/4+7)&~size_t{7})*(((h+3)/4+7)&~size_t{7})*((bc5 || bc3) ? 16 : 8);
                    else required+=((w+7)&~size_t{7})*((h+7)&~size_t{7})*4;
                }
                const size_t pixels=size_t(image.width)*image.height;
                const bool decoded=u2_native_DecodeTextureMipChain(&image.mipmaps,image.format,image.width,image.height,
                    image.mip_count,image.resident_blocks.data(),bytes);
                if(required!=bytes || pixels>decoded_budget || !decoded) return false;
                image.pixels=image.mipmaps.front();
                decoded_budget-=pixels;
            }
            result.push_back(std::move(image));
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_FindDictionaryTextureDescriptor(U2NativeDictionaryTextureDescriptor *out,
    const uint8_t *page,size_t size,size_t root,const char *name,uint64_t vram_bytes) {
    if(!out || !page || !name || !*name || root>size || size-root<0x28) return false;
    const auto u32=[](const uint8_t *p) { uint32_t n=0;for(unsigned i=0;i<4;++i)n|=uint32_t(p[i])<<(8*i);return n; };
    const auto u64=[](const uint8_t *p) { uint64_t n=0;for(unsigned i=0;i<8;++i)n|=uint64_t(p[i])<<(8*i);return n; };
    const auto range=[&](uint64_t offset,size_t bytes) { return offset<=size && bytes<=size-offset; };
    const auto text=[&](uint64_t offset,const char *&value) {
        if(!range(offset,1) || !std::memchr(page+offset,0,size-offset)) return false;
        value=reinterpret_cast<const char*>(page+offset);return true;
    };
    const char *type=nullptr;
    if(!text(u64(page+root+8),type) || std::strcmp(type,"PAK_LOGIN_TABLE")) return false;
    const uint32_t logins=u32(page+root+0x20);
    if(logins>32 || logins>(size-root-0x28)/8) return false;
    try {
        U2NativeDictionaryTextureDescriptor result;
        bool found=false,dictionary=false;
        for(size_t item=0;item<logins;++item) {
            const auto *entry=page+root+0x28+item*8;
            const uint32_t metadata=u32(entry+4);
            if(u32(entry)!=0 || !range(metadata,0x20) || !text(u64(page+metadata+8),type)) return false;
            if(std::strcmp(type,"TEXTURE_DICTIONARY")) continue;
            if(dictionary || !range(metadata,0x40)) return false;
            dictionary=true;
            const auto *m=page+metadata;
            const uint32_t count=u32(m+0x20);
            const uint64_t keys=u64(m+0x28),names=u64(m+0x30),descriptors=u64(m+0x38);
            if(count>4096 || !range(keys,size_t(count)*4) || !range(names,size_t(count)*8) ||
               !range(descriptors,size_t(count)*8)) return false;
            size_t string_budget=size;
            for(size_t i=0;i<count;++i) {
                const char *resource=nullptr;
                if(!text(u64(page+names+i*8),resource)) return false;
                const size_t length=std::strlen(resource)+1;
                if(length>string_budget) return false;
                string_budget-=length;
                const uint64_t offset=u64(page+descriptors+i*8);
                if(!range(offset,64)) return false;
                const auto *d=page+offset;
                const char *cooked=nullptr;
                if(!text(u64(d+0x38),cooked)) return false;
                if(std::strcmp(cooked,name)) continue;
                if(found) return false;
                auto &image=result.image;
                image.uid=u32(d+0x14);image.vram_offset=u64(d+8);result.stored_bytes=u32(d+0x10);
                image.layers=u32(d+0x18);image.format=u32(d+0x1C);image.flags=u32(d+0x20);
                image.mip_count=u32(d+0x24);image.width=u32(d+0x28);image.height=u32(d+0x2C);image.layout_tag=u32(d+0x34);
                if(!image.uid || image.uid==UINT32_MAX ||
                   image.uid!=u32(page+keys+i*4) || !result.stored_bytes || result.stored_bytes>16*1024*1024 ||
                   image.vram_offset>vram_bytes || result.stored_bytes>vram_bytes-image.vram_offset ||
                   image.layers!=1 || image.layout_tag!=2 || !image.width || !image.height ||
                   image.width>2048 || image.height>2048 || !std::has_single_bit(image.width) || !std::has_single_bit(image.height) ||
                   image.mip_count!=static_cast<uint32_t>(std::bit_width(std::max(image.width,image.height))) ||
                   !((image.format==71 && image.flags==0x01000000) || (image.format==72 && image.flags==0x010F0000) ||
                     (image.format==77 && image.flags==0x01000000) || (image.format==78 && image.flags==0x010F0000) ||
                     (image.format==80 && (image.flags==0x01000000 || image.flags==0x010F0000)) || (image.format==83 && image.flags==0x01000000) ||
                     (image.format==87 && image.flags==0x01000000) || (image.format==91 && image.flags==0x010F0000))) return false;
                // menu-temple's vine color/transparency are 2048x1024 BGRA8
                // Thin chains; their mip5 blocks equal the resident 64x32 data.
                const bool bgra8=image.format==87 || image.format==91;
                size_t required=0;
                for(uint32_t mip=0;mip<image.mip_count;++mip) {
                    const size_t w=std::max(1u,image.width>>mip),h=std::max(1u,image.height>>mip);
                    required+=bgra8 ? ((w+7)&~size_t{7})*((h+7)&~size_t{7})*4
                        : (((w+3)/4+7)&~size_t{7})*(((h+3)/4+7)&~size_t{7})*((image.format==83 || image.format==77 || image.format==78) ? 16 : 8);
                }
                if(required!=result.stored_bytes) return false;
                image.resource_name=resource;image.cooked_name=cooked;found=true;
            }
        }
        if(!found) return false;
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_DecodeThinBc4Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height) {
    if(!out || !data || !width || !height || width>4096 || height>4096) return false;
    const size_t columns=(width+3)/4,rows=(height+3)/4;
    const size_t pitch=(columns+7)&~size_t{7},padded_rows=(rows+7)&~size_t{7};
    if(bytes<pitch*padded_rows*8) return false;
    try {
        U2NativeTexturePixels result;result.width=width;result.height=height;
        result.rgba.resize(size_t(width)*height);
        for(size_t y=0;y<rows;++y) for(size_t x=0;x<columns;++x) {
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const auto *s=data+(((y/8)*(pitch/8)+x/8)*64+morton)*8;
            std::array<unsigned,8> palette{s[0],s[1]};
            if(s[0]>s[1]) for(unsigned i=2;i<8;++i) palette[i]=((8-i)*s[0]+(i-1)*s[1])/7;
            else {
                for(unsigned i=2;i<6;++i) palette[i]=((6-i)*s[0]+(i-1)*s[1])/5;
                palette[6]=0;palette[7]=255;
            }
            uint64_t indices=0;for(unsigned i=0;i<6;++i) indices|=uint64_t(s[2+i])<<(8*i);
            for(unsigned by=0;by<4;++by) for(unsigned bx=0;bx<4;++bx) {
                const size_t px=x*4+bx,py=y*4+by;
                if(px>=width || py>=height) continue;
                const uint32_t value=palette[(indices>>(3*(by*4+bx)))&7];
                result.rgba[py*width+px]=value|(value<<8)|(value<<16)|0xFF000000u;
            }
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_DecodeThinBc5Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height) {
    if(!out || !data || !width || !height || width>4096 || height>4096) return false;
    const size_t columns=(width+3)/4,rows=(height+3)/4;
    const size_t pitch=(columns+7)&~size_t{7},padded_rows=(rows+7)&~size_t{7};
    if(bytes<pitch*padded_rows*16) return false;
    try {
        U2NativeTexturePixels result;result.width=width;result.height=height;
        result.rgba.resize(size_t(width)*height);
        for(size_t y=0;y<rows;++y) for(size_t x=0;x<columns;++x) {
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const auto *block=data+(((y/8)*(pitch/8)+x/8)*64+morton)*16;
            std::array<std::array<uint32_t,16>,2> channels{};
            for(size_t channel=0;channel<2;++channel) {
                const auto *s=block+channel*8;
                std::array<unsigned,8> palette{s[0],s[1]};
                if(s[0]>s[1]) for(unsigned i=2;i<8;++i) palette[i]=((8-i)*s[0]+(i-1)*s[1])/7;
                else {
                    for(unsigned i=2;i<6;++i) palette[i]=((6-i)*s[0]+(i-1)*s[1])/5;
                    palette[6]=0;palette[7]=255;
                }
                uint64_t indices=0;for(unsigned i=0;i<6;++i) indices|=uint64_t(s[2+i])<<(8*i);
                for(unsigned by=0;by<4;++by) for(unsigned bx=0;bx<4;++bx) {
                    const size_t px=x*4+bx,py=y*4+by;
                    if(px>=width || py>=height) continue;
                    const uint32_t value=palette[(indices>>(3*(by*4+bx)))&7];
                    channels[channel][by*4+bx]=value;
                }
            }
            for(unsigned by=0;by<4;++by) for(unsigned bx=0;bx<4;++bx) {
                const size_t px=x*4+bx,py=y*4+by;
                if(px>=width || py>=height) continue;
                const uint32_t r=channels[0][by*4+bx],g=channels[1][by*4+bx];
                const float nx=float(r)*(2.0f/255)-1,ny=float(g)*(2.0f/255)-1;
                const float nz=std::sqrt(std::max(0.0f,1-nx*nx-ny*ny));
                const uint32_t b=uint32_t(std::lround((nz+1)*127.5f));
                result.rgba[py*width+px]=r|(g<<8)|(b<<16)|0xFF000000u;
            }
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_BuildColorAlphaPreview(U2NativeTexturePixels *out,
    const uint8_t *color,size_t color_bytes,uint32_t color_w,uint32_t color_h,
    uint32_t alpha_format,const uint8_t *alpha,size_t alpha_bytes,
    uint32_t width,uint32_t height) {
    if(!out || !color || !alpha || !color_w || !color_h || !width || !height ||
       color_w>4096 || color_h>4096 || width>4096 || height>4096 ||
       color_w>width || color_h>height || (width%color_w)!=0 || (height%color_h)!=0 ||
       !(alpha_format==71 || alpha_format==80)) return false;
    U2NativeTexturePixels rgb,mask;
    if(!u2_native_DecodeThinBc1Preview(&rgb,color,color_bytes,color_w,color_h,false)) return false;
    const bool mask_ok = (alpha_format==80)
        ? u2_native_DecodeThinBc4Preview(&mask,alpha,alpha_bytes,width,height)
        : u2_native_DecodeThinBc1Preview(&mask,alpha,alpha_bytes,width,height,false);
    if(!mask_ok) return false;
    try {
        U2NativeTexturePixels result;
        result.width=width;result.height=height;result.srgb=false;
        result.rgba.resize(size_t(width)*height);
        for(uint32_t y=0;y<height;++y) {
            const size_t cy=size_t(y%color_h)*color_w;
            const size_t my=size_t(y)*width;
            for(uint32_t x=0;x<width;++x) {
                const uint32_t c=rgb.rgba[cy+(x%color_w)]&0xFFFFFFu;
                const uint32_t a=mask.rgba[my+x]&0xFFu;
                result.rgba[my+x]=c|(a<<24);
            }
        }
        *out=std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_BuildTitleLogoPreview(U2NativeTexturePixels *out,
    const uint8_t *color,size_t color_bytes,const uint8_t *alpha,size_t alpha_bytes,
    uint32_t width,uint32_t height) {
    return u2_native_BuildColorAlphaPreview(out,color,color_bytes,width,height,80,alpha,alpha_bytes,width,height);
}

bool u2_native_DecodeThinBc1Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height,bool srgb) {
    // Scope/budget of the viewer, not a limit of the original texture format.
    if(!out || !data || !width || !height || width>4096 || height>4096) return false;
    const size_t columns=(width+3)/4,rows=(height+3)/4;
    const size_t pitch=(columns+7)&~size_t{7},padded_rows=(rows+7)&~size_t{7};
    if(bytes<pitch*padded_rows*8) return false;
    auto u16=[](const uint8_t *p) { return uint16_t(p[0]|(uint16_t(p[1])<<8)); };
    auto color565=[](uint16_t c) {
        const unsigned r=(c>>11)&31,g=(c>>5)&63,b=c&31;
        return std::array<unsigned,4>{(r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2),255};
    };
    try {
        U2NativeTexturePixels result;
        result.width=width;result.height=height;result.srgb=srgb;
        result.rgba.resize(size_t(width)*height);
        for(size_t y=0;y<rows;++y) for(size_t x=0;x<columns;++x) {
            // Thin microtile: interleave the low three block-coordinate bits.
            // Matches ComputePixelIndexWithinMicroTile in tiling.comp, mode 1.
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);
                morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const size_t block=((y/8)*(pitch/8)+x/8)*64+morton;
            const auto *source=data+block*8;
            const uint16_t c0=u16(source),c1=u16(source+2);
            std::array<std::array<unsigned,4>,4> colors{};
            colors[0]=color565(c0);colors[1]=color565(c1);
            for(size_t channel=0;channel<3;++channel) {
                if(c0>c1) {
                    colors[2][channel]=(2*colors[0][channel]+colors[1][channel])/3;
                    colors[3][channel]=(colors[0][channel]+2*colors[1][channel])/3;
                } else colors[2][channel]=(colors[0][channel]+colors[1][channel])/2;
            }
            colors[2][3]=255;colors[3][3]=c0>c1 ? 255 : 0;
            for(unsigned by=0;by<4;++by) for(unsigned bx=0;bx<4;++bx) {
                const size_t px=x*4+bx,py=y*4+by;
                if(px>=width || py>=height) continue;
                const auto &c=colors[(source[4+by]>>(2*bx))&3];
                result.rgba[py*width+px]=uint32_t(c[0])|(uint32_t(c[1])<<8)|(uint32_t(c[2])<<16)|(uint32_t(c[3])<<24);
            }
        }
        *out=std::move(result);
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_DecodeThinBc3Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                    size_t bytes,uint32_t width,uint32_t height,bool srgb) {
    if(!out || !data || !width || !height || width>4096 || height>4096) return false;
    const size_t columns=(width+3)/4,rows=(height+3)/4;
    const size_t pitch=(columns+7)&~size_t{7},padded_rows=(rows+7)&~size_t{7};
    if(bytes<pitch*padded_rows*16) return false;
    auto u16=[](const uint8_t *p) { return uint16_t(p[0])|(uint16_t(p[1])<<8); };
    auto color565=[](uint16_t value) {
        const unsigned r=(value>>11)&31,g=(value>>5)&63,b=value&31;
        return std::array<unsigned,4>{(r<<3)|(r>>2),(g<<2)|(g>>4),(b<<3)|(b>>2),255};
    };
    try {
        U2NativeTexturePixels result;
        result.width=width;result.height=height;result.srgb=srgb;
        result.rgba.resize(size_t(width)*height);
        for(size_t y=0;y<rows;++y) for(size_t x=0;x<columns;++x) {
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const auto *block=data+(((y/8)*(pitch/8)+x/8)*64+morton)*16;
            std::array<unsigned,8> alpha_pal{block[0],block[1]};
            if(block[0]>block[1]) for(unsigned i=2;i<8;++i) alpha_pal[i]=((8-i)*block[0]+(i-1)*block[1])/7;
            else {
                for(unsigned i=2;i<6;++i) alpha_pal[i]=((6-i)*block[0]+(i-1)*block[1])/5;
                alpha_pal[6]=0;alpha_pal[7]=255;
            }
            uint64_t a_idx=0;for(unsigned i=0;i<6;++i) a_idx|=uint64_t(block[2+i])<<(8*i);

            const auto *cs=block+8;
            const uint16_t c0=u16(cs),c1=u16(cs+2);
            std::array<std::array<unsigned,4>,4> colors{};
            colors[0]=color565(c0);colors[1]=color565(c1);
            for(size_t ch=0;ch<3;++ch) {
                colors[2][ch]=(2*colors[0][ch]+colors[1][ch])/3;
                colors[3][ch]=(colors[0][ch]+2*colors[1][ch])/3;
            }
            for(unsigned by=0;by<4;++by) for(unsigned bx=0;bx<4;++bx) {
                const size_t px=x*4+bx,py=y*4+by;
                if(px>=width || py>=height) continue;
                const auto &c=colors[(cs[4+by]>>(2*bx))&3];
                const unsigned a=alpha_pal[(a_idx>>(3*(by*4+bx)))&7];
                result.rgba[py*width+px]=uint32_t(c[0])|(uint32_t(c[1])<<8)|(uint32_t(c[2])<<16)|(uint32_t(a)<<24);
            }
        }
        *out=std::move(result);
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_UnswizzleThinToLinear(std::vector<uint8_t> *out,uint32_t format,
                                     uint32_t width,uint32_t height,const uint8_t *data,size_t bytes) {
    const bool bc1=format==71 || format==72,bc3=format==77 || format==78,bc4=format==80,bc5=format==83,bgra8=format==87 || format==91;
    if(!out || !data || !width || !height || width>4096 || height>4096 || !(bc1 || bc3 || bc4 || bc5 || bgra8)) return false;
    try {
        if(bgra8) {
            const size_t pitch=(width+7)&~size_t{7},padded_rows=(height+7)&~size_t{7};
            if(bytes<pitch*padded_rows*4) return false;
            std::vector<uint8_t> lin(size_t(width)*height*4);
            for(size_t y=0;y<height;++y) for(size_t x=0;x<width;++x) {
                size_t morton=0;
                for(unsigned bit=0;bit<3;++bit) {
                    morton|=((x>>bit)&1)<<(2*bit);morton|=((y>>bit)&1)<<(2*bit+1);
                }
                const size_t idx=((y/8)*(pitch/8)+x/8)*64+morton;
                std::memcpy(lin.data()+(y*width+x)*4,data+idx*4,4);
            }
            *out=std::move(lin);
            return true;
        }
        const size_t cols=(width+3)/4,rows=(height+3)/4;
        const size_t pitch=(cols+7)&~size_t{7},padded_rows=(rows+7)&~size_t{7};
        const size_t bsz=(bc5 || bc3) ? 16 : 8;
        if(bytes<pitch*padded_rows*bsz) return false;
        std::vector<uint8_t> lin(cols*rows*bsz);
        for(size_t y=0;y<rows;++y) for(size_t x=0;x<cols;++x) {
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const size_t idx=((y/8)*(pitch/8)+x/8)*64+morton;
            std::memcpy(lin.data()+(y*cols+x)*bsz,data+idx*bsz,bsz);
        }
        *out=std::move(lin);
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_DecodeResidentTextureForExport(U2NativeTexturePreview *tex) {
    if(!tex || !tex->pixels.rgba.empty() || tex->resident_blocks.empty() ||
       !tex->width || !tex->height || tex->width>4096 || tex->height>4096) return false;
    const uint32_t fmt=tex->format;
    const bool bc1=fmt==71 || fmt==72,bc3=fmt==77 || fmt==78,bc4=fmt==80,bc5=fmt==83,bgra8=fmt==87 || fmt==91;
    if(!(bc1 || bc3 || bc4 || bc5 || bgra8)) return false;
    const size_t w=tex->width,h=tex->height;
    const size_t step=bgra8 ? ((w+7)&~size_t{7})*((h+7)&~size_t{7})*4
        : (((w+3)/4+7)&~size_t{7})*(((h+3)/4+7)&~size_t{7})*((bc5 || bc3) ? 16 : 8);
    if(tex->resident_blocks.size()<step) return false;
    U2NativeTexturePixels px;
    const bool ok=bc5 ? u2_native_DecodeThinBc5Preview(&px,tex->resident_blocks.data(),step,tex->width,tex->height)
        : bc3 ? u2_native_DecodeThinBc3Preview(&px,tex->resident_blocks.data(),step,tex->width,tex->height,fmt==78)
        : bc4 ? u2_native_DecodeThinBc4Preview(&px,tex->resident_blocks.data(),step,tex->width,tex->height)
        : bc1 ? u2_native_DecodeThinBc1Preview(&px,tex->resident_blocks.data(),step,tex->width,tex->height,fmt==72)
        : u2_native_DecodeThinBgra8Preview(&px,tex->resident_blocks.data(),step,tex->width,tex->height,fmt==91);
    if(!ok) return false;
    tex->pixels=std::move(px);
    return true;
}

bool u2_native_DecodeThinBgra8Preview(U2NativeTexturePixels *out,const uint8_t *data,
                                      size_t bytes,uint32_t width,uint32_t height,bool srgb) {
    if(!out || !data || !width || !height || width>4096 || height>4096) return false;
    const size_t pitch=(width+7)&~size_t{7},padded_rows=(height+7)&~size_t{7};
    if(bytes<pitch*padded_rows*4) return false;
    try {
        U2NativeTexturePixels result;
        result.width=width;result.height=height;result.srgb=srgb;
        result.rgba.resize(size_t(width)*height);
        for(size_t y=0;y<height;++y) for(size_t x=0;x<width;++x) {
            size_t morton=0;
            for(unsigned bit=0;bit<3;++bit) {
                morton|=((x>>bit)&1)<<(2*bit);
                morton|=((y>>bit)&1)<<(2*bit+1);
            }
            const size_t idx=((y/8)*(pitch/8)+x/8)*64+morton;
            const auto *s=data+idx*4;
            result.rgba[y*width+x]=uint32_t(s[2])|(uint32_t(s[1])<<8)|(uint32_t(s[0])<<16)|(uint32_t(s[3])<<24);
        }
        *out=std::move(result);
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

void u2_native_FlipTexturePreviewRows(U2NativeTexturePixels &image) {
    if(image.rgba.size()!=size_t(image.width)*image.height) return;
    for(size_t y=0;y<image.height/2;++y)
        std::swap_ranges(image.rgba.begin()+y*image.width,image.rgba.begin()+(y+1)*image.width,
                         image.rgba.begin()+(image.height-1-y)*image.width);
}
bool u2_native_DecodeMenuChapterCell(U2NativeTexturePixels *out,const uint8_t *blocks,size_t bytes) {
    if(!out || !blocks || bytes!=1024*512/2) return false;
    U2NativeTexturePixels result;
    if(!u2_native_DecodeThinBc1Preview(&result,blocks,bytes,1024,512,false)) return false;
    u2_native_FlipTexturePreviewRows(result);*out=std::move(result);return true;
}

bool u2_native_DecodeUncompressedDds32(std::vector<U2NativeTexturePixels> *out,
                                       const uint8_t *data,size_t bytes) {
    if(!out || !data || bytes<128) return false;
    auto rd32=[&](size_t off) -> uint32_t {
        uint32_t v=0;
        std::memcpy(&v,data+off,sizeof(v));
        return v;
    };
    if(rd32(0)!=0x20534444u || rd32(4)!=124u || rd32(76)!=32u) return false;
    const uint32_t height=rd32(12),width=rd32(16),raw_mips=rd32(28);
    const uint32_t pf_flags=rd32(80),rgb_bits=rd32(88);
    const uint32_t rmask=rd32(92),gmask=rd32(96),bmask=rd32(100),amask=rd32(104);
    constexpr uint32_t kDdpfFourCc=0x4u,kDdpfRgb=0x40u;
    if(!width || !height || width>4096 || height>4096 || rgb_bits!=32u ||
       (pf_flags & kDdpfFourCc)!=0u || (pf_flags & kDdpfRgb)==0u) return false;
    const bool bgra=(rmask==0x00ff0000u && gmask==0x0000ff00u && bmask==0x000000ffu &&
                     (amask==0xff000000u || amask==0u));
    const bool rgba=(rmask==0x000000ffu && gmask==0x0000ff00u && bmask==0x00ff0000u &&
                     (amask==0xff000000u || amask==0u));
    if(!bgra && !rgba) return false;
    const uint32_t max_mips=static_cast<uint32_t>(std::bit_width(std::max(width,height)));
    const uint32_t mip_count=(raw_mips==0u) ? 1u : raw_mips;
    if(mip_count>max_mips) return false;
    try {
        std::vector<U2NativeTexturePixels> result;
        result.reserve(mip_count);
        size_t offset=128;
        uint32_t mw=width,mh=height;
        for(uint32_t mip=0;mip<mip_count;++mip) {
            const size_t pixels=size_t(mw)*mh;
            const size_t level_bytes=pixels*4u;
            if(level_bytes>bytes-offset) return false;
            U2NativeTexturePixels level;
            level.width=mw;
            level.height=mh;
            level.srgb=false;
            level.rgba.resize(pixels);
            const uint8_t *src=data+offset;
            for(size_t i=0;i<pixels;++i) {
                const uint8_t *p=src+i*4u;
                const uint8_t r=bgra ? p[2] : p[0];
                const uint8_t g=p[1];
                const uint8_t b=bgra ? p[0] : p[2];
                const uint8_t a=(amask!=0u) ? p[3] : 0xffu;
                level.rgba[i]=uint32_t(r)|(uint32_t(g)<<8)|(uint32_t(b)<<16)|(uint32_t(a)<<24);
            }
            result.push_back(std::move(level));
            offset+=level_bytes;
            mw=std::max(1u,mw>>1u);
            mh=std::max(1u,mh>>1u);
        }
        *out=std::move(result);
        return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_LoadUncompressedDds32FromFile(std::vector<U2NativeTexturePixels> *out,
                                             const char *path) {
    if(!out || !path || !*path) return false;
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file) return false;
    const std::streamoff size=file.tellg();
    if(size<128 || size>(64*1024*1024)) return false;
    file.seekg(0,std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if(!file.read(reinterpret_cast<char *>(bytes.data()),size)) return false;
    return u2_native_DecodeUncompressedDds32(out,bytes.data(),bytes.size());
}
