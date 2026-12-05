#pragma once
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "bitmap_font_preview.h"
#include "game/menu/main_menu.h"
#include "ndlib/io/package_manager.h"
#include "ndlib/render/ngen/menu_preview.h"

namespace u2::standalone {
// Host state with ELF menu layout, text overflow and prompt rules; hit testing is host-owned.
class TitlePreview {
public:
    TitlePreview()=default;
    TitlePreview(const TitlePreview &)=delete;
    TitlePreview &operator=(const TitlePreview &)=delete;
    ~TitlePreview() { release_texture(); }
    void release_texture() {
        if(m_logo) SDL_DestroyTexture(m_logo);
        if(m_edge) SDL_DestroyTexture(m_edge);
        if(m_paper_grime) SDL_DestroyTexture(m_paper_grime);
        if(m_paint_strip_thin) SDL_DestroyTexture(m_paint_strip_thin);
        if(m_shot_chapter) SDL_DestroyTexture(m_shot_chapter);
        if(m_shot_frame) SDL_DestroyTexture(m_shot_frame);
        m_shot_chapter=nullptr;m_shot_frame=nullptr;
        m_paper_grime=nullptr;m_paint_strip_thin=nullptr;
        m_logo=nullptr;m_edge=nullptr;m_edge_w=0;m_edge_h=0;
        m_box_quads.clear();
        m_font.release_texture();m_text.clear();m_hits.clear();m_layout_ready=false;
        m_state=U2NativeMenuStateMachine{};
    }
    bool ready() const { return m_logo && m_layout_ready; }
    bool load(SDL_Renderer *renderer) {
        release_texture();
        try {
            U2NativeTexturePixels image,edge_image;
            if(!renderer || !u2_cpp_PackageMgr_LoadNativeTitleLogoPreview(&image) ||
               !m_font.load(renderer) || !u2_native_LoadPostStartMenuPreview(&m_menu) ||
               !u2_native_DetectSavedataStatus(&m_savedata) || !m_state.init(&m_menu,m_savedata)) {
                release_texture();return false;
            }
            auto upload_rgba=[&](const U2NativeTexturePixels &pixels,SDL_Texture *&out) {
                out=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,int(pixels.width),int(pixels.height));
                if(out && SDL_UpdateTexture(out,nullptr,pixels.rgba.data(),int(pixels.width*4)) &&
                   SDL_SetTextureBlendMode(out,SDL_BLENDMODE_BLEND) && SDL_SetTextureScaleMode(out,SDL_SCALEMODE_LINEAR)) return true;
                if(out) SDL_DestroyTexture(out);
                out=nullptr;return false;
            };
            if(!upload_rgba(image,m_logo) || !rebuild_layout()) {
                release_texture();return false;
            }
            if(u2_cpp_PackageMgr_LoadNativeMenuEdgePreview(&edge_image) && upload_rgba(edge_image,m_edge)) {
                m_edge_w=int(edge_image.width);m_edge_h=int(edge_image.height);
            }
            U2NativeTexturePixels grime_image,paint_image;
            if(u2_cpp_PackageMgr_LoadNativeHudPaperGrimePreview(&grime_image)) upload_rgba(grime_image,m_paper_grime);
            if(u2_cpp_PackageMgr_LoadNativeHudPaintStripThinPreview(&paint_image)) upload_rgba(paint_image,m_paint_strip_thin);
            if(m_savedata.has_campaign_save && m_savedata.title_drawable_type>=42) {
                U2NativeTexturePixels shot,frame;
                if(u2_cpp_PackageMgr_LoadNativeMenuChapterShotPreview(m_savedata.chapter_atlas_index,&shot) &&
                   u2_cpp_PackageMgr_LoadNativeMenuShotFramePreview(&frame)) {
                    if(!upload_rgba(shot,m_shot_chapter) || !upload_rgba(frame,m_shot_frame)) {
                        if(m_shot_chapter) SDL_DestroyTexture(m_shot_chapter);
                        if(m_shot_frame) SDL_DestroyTexture(m_shot_frame);
                        m_shot_chapter=nullptr;m_shot_frame=nullptr;
                    }
                }
            }
            std::printf("[native-title] state-machine initialized: page=%s (0x%08X) depth=%zu profile=%d campaign=%d\n",
                current_page()->name.c_str(),current_page()->id,stack_depth(),int(m_savedata.has_profile),int(m_savedata.has_campaign_save));
            return true;
        } catch(const std::bad_alloc &) { release_texture();return false; }
    }
    bool move_cursor(int delta) {
        const bool moved=m_state.move_cursor(delta);
        if(moved) rebuild_layout();
        return moved;
    }
    bool adjust_control(int delta) {
        const bool adjusted=m_state.adjust_control(delta) || m_state.move_cursor_column(delta);
        if(adjusted) rebuild_layout();
        return adjusted;
    }
    U2NativeMenuTransitionResult press_select() {
        auto result=m_state.press_select();rebuild_layout();return result;
    }
    U2NativeMenuTransitionResult press_back() {
        auto result=m_state.press_back();rebuild_layout();return result;
    }
    size_t stack_depth() const { return m_state.stack_depth(); }
    const U2NativeMenuPagePreview *current_page() const { return m_state.current_page(); }
    size_t current_cursor() const { return m_state.current_cursor(); }
    U2NativeMenuStateMachine &state_machine() { return m_state; }
    const U2NativeMenuStateMachine &state_machine() const { return m_state; }
    void reset_to_root() { m_state.reset_to_root();rebuild_layout(); }
    void enter_pause_menu() { m_state.enter_pause_menu();rebuild_layout(); }
    bool is_pause_menu() const { return m_state.is_pause_menu(); }
    bool hover_at(float x,float y,int w,int h) {
        if(!resize_layout(w,h)) return false;
        for(const auto &hit : m_hits) {
            if(x>=hit.rect.x && x<hit.rect.x+hit.rect.w && y>=hit.rect.y && y<hit.rect.y+hit.rect.h) {
                const size_t index=hit.index;
                if(index==current_cursor()) return true;
                if(!m_state.set_cursor(index)) return false;
                rebuild_layout();return true;
            }
        }
        return false;
    }
    U2NativeMenuTransitionResult click_at(float x,float y,int w,int h) {
        if(!hover_at(x,y,w,h)) return {};
        return press_select();
    }
    void update(float dt_sec) { m_state.tick(dt_sec); }
    void draw(SDL_Renderer *renderer) {
        if(!m_logo) return;
        u2_cpp_MenuDrawer_BeginFrame();
        int w=0,h=0;
        if(!SDL_GetCurrentRenderOutputSize(renderer,&w,&h) || !resize_layout(w,h)) return;
        const float sx=float(m_width)/1280.0f,sy=float(m_height)/720.0f;
        const float page_fade=u2_native_EvalMenuEase(U2NativeMenuEaseMode::Smoothstep,m_state.page_fade());
        auto project=[&](const U2NativeMenuRect &rect) {
            return SDL_FRect{rect.x*sx,rect.y*sy,rect.w*sx,rect.h*sy};
        };
        // C123c / ELF 0x005D1521 -> 0x005B6940 (#53 draw 1, vs 0xe2af2e3e / ps 0x5f970563):
        // fullscreen general/menu/menu-edge/Default (256x256 BC1+BC4) vignette drawn before logo2
        // with alpha forced to 1.0 (independent of page_fade) and V=1 top / V=0 bottom.
        if(m_edge && m_page_layout.show_edge_vignette) {
            SDL_SetTextureColorMod(m_edge,255,255,255);
            SDL_SetTextureAlphaModFloat(m_edge,1.0f);
            const SDL_FRect full{0.0f,0.0f,float(m_width),float(m_height)};
            const float edge_dest[4]={0.0f,0.0f,float(m_width),float(m_height)};
            u2_cpp_MenuDrawer_DrawQuad(this,edge_dest,m_edge,nullptr);
            SDL_RenderTextureRotated(renderer,m_edge,nullptr,&full,0,nullptr,SDL_FLIP_VERTICAL);
        }
        if(m_page_layout.show_logo) {
            SDL_SetTextureAlphaModFloat(m_logo,page_fade);
            const auto logo=project(m_page_layout.logo_rect);
            const float logo_dest[4]={logo.x,logo.y,logo.w,logo.h};
            u2_cpp_MenuDrawer_DrawQuad(this,logo_dest,m_logo,nullptr);
            SDL_RenderTextureRotated(renderer,m_logo,nullptr,&logo,0,nullptr,SDL_FLIP_VERTICAL);
        }
        if(m_page_layout.show_box && u2_native_BuildMenuDrawBoxQuads(m_page_layout,page_fade,0.0f,&m_box_quads)) {
            SDL_BlendMode previous_blend=SDL_BLENDMODE_NONE;
            SDL_TextureAddressMode prev_u=SDL_TEXTURE_ADDRESS_AUTO,prev_v=SDL_TEXTURE_ADDRESS_AUTO;
            const bool have_blend=SDL_GetRenderDrawBlendMode(renderer,&previous_blend);
            const bool have_addr=SDL_GetRenderTextureAddressMode(renderer,&prev_u,&prev_v);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            SDL_SetRenderTextureAddressMode(renderer,SDL_TEXTURE_ADDRESS_WRAP,SDL_TEXTURE_ADDRESS_WRAP);
            constexpr int indices[6]={0,1,2,0,2,3};
            for(const auto &q : m_box_quads) {
                SDL_Texture *tex=nullptr;
                if(q.selector==1u) tex=m_edge;
                else if(q.selector==3u) tex=m_paper_grime;
                else if(q.selector==13u) tex=m_paint_strip_thin;
                if(q.selector!=10u && !tex) continue;
                SDL_Vertex vertices[4]{};
                float min_x=q.vertices[0].x,max_x=min_x;
                float min_y=q.vertices[0].y,max_y=min_y;
                float min_u=q.vertices[0].u,max_u=min_u;
                float min_v=q.vertices[0].v,max_v=min_v;
                for(size_t i=0;i<4;++i) {
                    const auto &v=q.vertices[i];
                    vertices[i].position={v.x*sx,v.y*sy};
                    vertices[i].color={v.color.r,v.color.g,v.color.b,v.color.a};
                    vertices[i].tex_coord={v.u,v.v};
                    min_x=std::min(min_x,v.x);max_x=std::max(max_x,v.x);
                    min_y=std::min(min_y,v.y);max_y=std::max(max_y,v.y);
                    min_u=std::min(min_u,v.u);max_u=std::max(max_u,v.u);
                    min_v=std::min(min_v,v.v);max_v=std::max(max_v,v.v);
                }
                const float dest[4]={min_x*sx,min_y*sy,(max_x-min_x)*sx,(max_y-min_y)*sy};
                const float uv[4]={min_u,min_v,max_u,max_v};
                u2_cpp_MenuDrawer_DrawQuad(this,dest,tex,tex ? uv : nullptr);
                SDL_RenderGeometry(renderer,tex,vertices,4,indices,6);
            }
            if(have_addr) SDL_SetRenderTextureAddressMode(renderer,prev_u,prev_v);
            if(have_blend) SDL_SetRenderDrawBlendMode(renderer,previous_blend);
        }
        if(m_page_layout.has_title_drawable && m_shot_chapter && m_shot_frame) {
            auto shot=[&](SDL_Texture *texture,const U2NativeMenuRect &rect,bool inset) {
                const auto dest=project(rect);const auto &uv=m_page_layout.chapter_uv_rect;
                const SDL_FRect source{uv.x*1024,uv.y*512,uv.w*1024,uv.h*512};
                const float bounds[]={dest.x,dest.y,dest.w,dest.h};
                const float coords[]={inset ? uv.x : 0,inset ? uv.y : 0,inset ? uv.x+uv.w : 1,inset ? uv.y+uv.h : 1};
                SDL_SetTextureAlphaModFloat(texture,page_fade);
                u2_cpp_MenuDrawer_DrawQuad(this,bounds,texture,coords);
                SDL_RenderTexture(renderer,texture,inset ? &source : nullptr,&dest);
            };
            shot(m_shot_chapter,m_page_layout.chapter_image_rect,true);
            shot(m_shot_frame,m_page_layout.chapter_frame_rect,false);
        }
        for(const auto &item : m_text) {
            SDL_Color color=item.color;
            float shadow_offset=item.shadow_offset;
            if(item.control_index>=0) {
                const float focus=m_state.control_focus(size_t(item.control_index));
                color=to_sdl_color(u2_native_InterpolateMenuColor(
                    u2_native_MenuStyleUnselectedColor(),u2_native_MenuStyleSelectedColor(),
                    focus,U2NativeMenuEaseMode::Cosine),page_fade *
                    (current_page()->shows_title_logo() ? m_state.root_pulse_alpha() : 1.0f));
                shadow_offset=u2_native_InterpolateMenuScalar(
                    0.0f,m_page_layout.control_shadow_offset,focus,U2NativeMenuEaseMode::Cosine);
            } else {
                color.a=Uint8(float(color.a)*page_fade+0.5f);
            }
            if(item.secondary) {
                U2NativeMenuSecondaryLabel badge;
                const U2NativeMenuColor inherited{float(color.r)/255,float(color.g)/255,float(color.b)/255,float(color.a)/255};
                const auto &b=item.badge;
                if(u2_native_MenuSecondaryLabel(&badge,b.text_rect.x-25,b.text_rect.y,0,b.text_rect.h,
                                                b.text_rect.w,b.text_rect.h,inherited)) {
                    SDL_BlendMode previous_blend;
                    if(SDL_GetRenderDrawBlendMode(renderer,&previous_blend)) {
                        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
                        auto polygon=[&](const std::array<U2NativeMenuFrameVertex,6> &points,U2NativeMenuColor tint) {
                            SDL_Vertex vertices[6]{};
                            for(size_t i=0;i<6;++i) {
                                vertices[i].position={points[i].x*sx,points[i].y*sy};
                                vertices[i].color={tint.r,tint.g,tint.b,tint.a};
                            }
                            constexpr int indices[]={0,1,2,0,2,3,0,3,4,0,4,5};
                            const float dest[]={points[5].x*sx,points[0].y*sy,
                                                (points[2].x-points[5].x)*sx,(points[3].y-points[0].y)*sy};
                            // MenuDrawer accounts for the polygon's bounds; SDL submits its six vertices.
                            u2_cpp_MenuDrawer_DrawQuad(this,dest,nullptr,nullptr);
                            SDL_RenderGeometry(renderer,nullptr,vertices,6,indices,12);
                        };
                        polygon(b.shadow,badge.shadow_color);polygon(b.ribbon,badge.fill_color);
                        SDL_SetRenderDrawBlendMode(renderer,previous_blend);
                    }
                    color=to_sdl_color(badge.text_color);
                }
            } else {
                const U2NativeMenuColor norm_col{
                    float(color.r)/255.0f,float(color.g)/255.0f,float(color.b)/255.0f,float(color.a)/255.0f};
                const auto sh=u2_native_EvalMenuTextShadow(norm_col,shadow_offset);
                if(sh.visible) {
                    const SDL_Color sh_col{0,0,0,Uint8(sh.color.a*255.0f+0.5f)};
                    const float sh_dest[4]={item.x+sh.dx*sx,item.y+sh.dy*sy,item.layout.advance,item.height_px};
                    u2_cpp_MenuDrawer_DrawQuad(this,sh_dest,nullptr,nullptr);
                    m_font.draw(renderer,item.layout,item.x+sh.dx*sx,item.y+sh.dy*sy,sh_col,true);
                }
            }
            const float fg_dest[4]={item.x,item.y,item.layout.advance,item.height_px};
            u2_cpp_MenuDrawer_DrawQuad(this,fg_dest,nullptr,nullptr);
            m_font.draw(renderer,item.layout,item.x,item.y,color);
        }
    }
private:
    static SDL_Color to_sdl_color(U2NativeMenuColor c,float alpha_scale=1.0f) {
        auto ch=[](float v) -> Uint8 { return Uint8(std::clamp(v,0.0f,1.0f)*255.0f+0.5f); };
        return SDL_Color{ch(c.r),ch(c.g),ch(c.b),ch(c.a*alpha_scale)};
    }
    struct Text { U2NativeFontText layout; float x{0},y{0},height_px{0}; SDL_Color color{255,255,255,255}; float shadow_offset{0.0f}; int control_index{-1}; bool secondary{false}; U2NativeMenuSecondaryLabel badge; };
    struct Hit { SDL_FRect rect; size_t index; };
    // Keep supported UTF-8 glyphs and controller tokens from the original strings.
    std::string font_text(std::string_view value) const {
        std::string result;
        for(size_t at=0;at<value.size();) {
            if(value[at]=='|') {
                const size_t close=value.find('|',at+1);
                if(close!=std::string_view::npos && close-at<=32) {
                    const auto token=value.substr(at+1,close-at-1);
                    if(token=="ENTER" || token=="X" || token=="C" || token=="BACK" || token=="S" || token=="T") {
                        if(m_font.symbol_data()) result.append(value.substr(at,close-at+1));
                        else if(token=="ENTER") result+="[ENTREE]";
                        else if(token=="C" || token=="BACK") result+="[O]";
                        else if(token=="X") result+="[X]";
                        else if(token=="S") result+="[S]";
                        else result+="[T]";
                        at=close+1;continue;
                    }
                }
            }
            const size_t start=at;
            const uint32_t first=static_cast<unsigned char>(value[at++]);
            uint32_t code=first;
            size_t count=0;
            if(first>=0xC2 && first<=0xDF) { code=first&31;count=1; }
            else if(first>=0xE0 && first<=0xEF) { code=first&15;count=2; }
            else if(first>=0xF0 && first<=0xF4) { code=first&7;count=3; }
            else if(first>=0x80) { result+=' ';continue; }
            if(count>value.size()-at) { result+=' ';break; }
            bool valid=true;
            for(size_t i=0;i<count;++i) {
                const auto next=static_cast<unsigned char>(value[at++]);
                if((next&0xC0)!=0x80) valid=false;
                code=(code<<6)|(next&63);
            }
            if(valid && code==39 && m_font.data().glyphs.count(0x2019)) result+="\xE2\x80\x99";
            else if(valid && m_font.data().glyphs.count(code)) result.append(value.substr(start,at-start));
            else result+=' ';
        }
        return result;
    }
    bool resize_layout(int w,int h) {
        if(w<=0 || h<=0) return false;
        if(w==m_width && h==m_height && m_layout_ready) return true;
        m_width=w;m_height=h;return rebuild_layout();
    }
    bool rebuild_layout() {
        m_text.clear();m_hits.clear();m_layout_ready=false;
        const auto *page=current_page();
        if(!page || m_width<=0 || m_height<=0 ||
           !u2_native_ComputeMenuPageLayout(*page,&m_page_layout,&m_font.data(),42.0f,m_savedata.has_campaign_save)) return false;
        const float sx=float(m_width)/1280.0f,sy=float(m_height)/720.0f;
        const auto &geometry=m_page_layout;
        const auto &content=geometry.content_rect;
        const SDL_Color muted=to_sdl_color(u2_native_MenuStyleUnselectedColor());
        const SDL_Color accent=to_sdl_color(u2_native_MenuStyleSelectedColor());
        auto layout=[&](std::string_view value,float height,U2NativeFontText *out) {
            return u2_native_LayoutFontTextWithSymbols(m_font.data(),m_font.symbol_data(),font_text(value),height,out);
        };
        auto project_text=[&](U2NativeFontText &text) {
            text.advance*=sx;
            for(auto &quad : text.quads) {
                quad.x*=sx;quad.width*=sx;quad.y*=sy;quad.height*=sy;
            }
        };
        auto add=[&](std::string_view value,const U2NativeMenuRect &rect,float height,SDL_Color color,
                     float shadow_offset=-1.0f,int control_index=-1,int align=0,int valign=0) {
            Text item;
            if(shadow_offset<0.0f) shadow_offset=geometry.shadow_offset;
            if(!layout(value,height,&item.layout)) return false;
            const float fit=u2_native_MenuTextFitScale(item.layout.advance,rect.w);
            height*=fit;
            u2_native_ScaleMenuText(item.layout,fit);
            if(align<0) item.x=rect.x*sx;
            else if(align>0) item.x=(rect.x+rect.w-item.layout.advance)*sx;
            else item.x=(rect.x+(rect.w-item.layout.advance)*0.5f)*sx;
            if(valign<0) item.y=rect.y*sy;
            else if(valign>0) item.y=(rect.y+rect.h-height)*sy;
            else item.y=(rect.y+(rect.h-height)*0.5f)*sy;
            item.height_px=height*sy;
            item.color=color;item.shadow_offset=shadow_offset;item.control_index=control_index;
            project_text(item.layout);m_text.push_back(std::move(item));return true;
        };
        bool ok=true,selectable=false;
        if(geometry.has_title) {
            const auto tstyle=u2_native_MenuPageTitleStyle(page->page_flags);
            const float th=geometry.context_scale*tstyle.scale;
            if(page->page_flags & 0x800u) {
                ok=add(page->title,{geometry.panel_rect.x,geometry.panel_rect.y-10.0f,geometry.panel_rect.w,50.0f},
                       th,to_sdl_color(tstyle.color),tstyle.shadow_offset,-1,0,1);
            } else if(page->page_flags & 0x2000u) {
                ok=add(page->title,{geometry.panel_rect.x,geometry.panel_rect.y-25.0f-th,geometry.panel_rect.w,th},
                       th,to_sdl_color(tstyle.color),tstyle.shadow_offset,-1,0,-1);
            } else {
                ok=add(page->title,geometry.title_rect,th,to_sdl_color(tstyle.color),tstyle.shadow_offset,-1,1,-1);
            }
        }
        std::vector<U2NativeMenuRowLayout> rows;
        if(!u2_native_ComputeMenuPageRows(*page,geometry,current_cursor(),&rows)) return false;
        for(const auto &r : rows) {
            const auto &ctrl=page->controls[r.control_index];
            const bool added=add(m_state.display_control_label(ctrl),r.label_rect,r.font_height,
                to_sdl_color(r.color),r.shadow_offset,r.selectable ? int(r.control_index) : -1,r.label_align);
            ok=ok && added;
            const auto secondary=m_state.secondary_control_label(ctrl);
            if(added && !secondary.empty()) {
                const auto &primary=m_text.back();
                Text item;item.secondary=true;item.shadow_offset=0;item.control_index=int(r.control_index);
                const float secondary_height=geometry.context_scale*0.8f*0.7f;
                // 0x00CCA529..0x00CCA550 removes trailing ASCII spaces from measured lines;
                // retain the original string in savedata, use its measured view here.
                std::string_view measured_secondary=secondary;
                while(!measured_secondary.empty() && measured_secondary.back()==' ') measured_secondary.remove_suffix(1);
                if(!layout(measured_secondary,secondary_height,&item.layout) ||
                   !u2_native_MenuSecondaryLabel(&item.badge,primary.x/sx,r.label_rect.y,
                       primary.layout.advance/sx,r.font_height,item.layout.advance,secondary_height,r.color)) ok=false;
                else {
                    item.x=item.badge.text_rect.x*sx;item.y=item.badge.text_rect.y*sy;
                    item.height_px=item.badge.text_rect.h*sy;
                    project_text(item.layout);m_text.push_back(std::move(item));
                }
            }
            if(r.has_value) {
                const std::string val=m_state.format_control_value(ctrl);
                if(!val.empty()) {
                    ok=add(val,r.value_rect,r.font_height,r.selected ? accent : muted,
                        r.shadow_offset,int(r.control_index),1) && ok;
                }
            }
            if(r.selectable) {
                selectable=true;
                if(added) m_hits.push_back({{r.row_rect.x*sx,r.row_rect.y*sy,r.row_rect.w*sx,r.row_rect.h*sy},r.control_index});
            }
        }
        if(page->shows_title_logo()) {
            // 0x005A4272..0x005A4333 / 0x00CC9EC4..0x00CC9EDE:
            // rect={80,0,1120,640}, scale*=0.65, alpha*=0.65 (166/255), shadow+=2.0, step=copyright_height.
            const float copyright_height=geometry.font_height*geometry.copyright_scale;
            const float copyright_shadow=2.0f;
            const float step=copyright_height;
            std::vector<std::string> lines;
            std::string line;
            for(size_t at=0;at<page->subtitle.size();) {
                const size_t sp_start=at;
                while(at<page->subtitle.size() && page->subtitle[at]==' ') ++at;
                if(at==page->subtitle.size()) break;
                const std::string spaces=line.empty() ? std::string() : page->subtitle.substr(sp_start,at-sp_start);
                const size_t end=page->subtitle.find(' ',at);
                const size_t next=end==std::string::npos ? page->subtitle.size() : end;
                const std::string word=page->subtitle.substr(at,next-at);
                const std::string candidate=line.empty() ? word : line+spaces+word;
                U2NativeFontText measured;
                if(!layout(candidate,copyright_height,&measured)) { ok=false;break; }
                if(!line.empty() && measured.advance>content.w) {
                    lines.push_back(std::move(line));line=word;
                } else line=candidate;
                at=next;
            }
            if(!line.empty()) lines.push_back(std::move(line));
            const float y_start=geometry.copyright_bottom_y-float(lines.size())*step;
            for(size_t i=0;i<lines.size();++i)
                ok=add(lines[i],{content.x,y_start+float(i)*step,content.w,step},
                       copyright_height,{255,255,255,166},copyright_shadow) && ok;
        } else {
            const float note_y=content.y+content.h+12.0f;
            if(!selectable) ok=add("Liste dynamique non portee",{content.x,note_y,content.w,20},16,muted) && ok;
            if(!m_state.last_status_note().empty())
                ok=add(m_state.last_status_note(),{content.x,note_y+24,content.w,20},15,accent) && ok;
        }
        if(geometry.show_prompts) {
            const std::string select="|X| "+m_menu.select_label,back="|C| "+m_menu.back_label;
            U2NativeFontText select_text,back_text;
            // MenuHost's drawing context is white here; page fade supplies its alpha at draw time.
            const auto style=u2_native_MenuPromptStyle(geometry.context_scale,{1,1,1,1});
            if(!layout(select,style.font_height,&select_text) ||
               (m_state.can_go_back() && !layout(back,style.font_height,&back_text))) ok=false;
            else {
                float right=geometry.prompts_right_x;
                float avail_w=geometry.prompts_rect.w;
                auto prompt=[&](U2NativeFontText text) {
                    const float fit=u2_native_MenuTextFitScale(text.advance,avail_w);
                    const float h=style.font_height*fit;
                    u2_native_ScaleMenuText(text,fit);
                    const float adv=text.advance;
                    Text item;item.x=(right-adv)*sx;item.y=geometry.prompts_y*sy;item.height_px=h*sy;
                    right-=adv+style.spacing;
                    avail_w=std::max(0.0f,avail_w-adv-style.spacing);
                    item.color=to_sdl_color(style.color);item.shadow_offset=style.shadow_offset;
                    project_text(text);item.layout=std::move(text);m_text.push_back(std::move(item));
                };
                if(m_state.can_go_back()) prompt(std::move(back_text));
                prompt(std::move(select_text));
            }
        }

        m_layout_ready=ok;return ok;
    }
    SDL_Texture *m_logo{nullptr},*m_edge{nullptr},*m_paper_grime{nullptr},*m_paint_strip_thin{nullptr},*m_shot_chapter{nullptr},*m_shot_frame{nullptr};
    int m_edge_w{0},m_edge_h{0};
    std::vector<U2NativeMenuDrawBoxQuad> m_box_quads;
    BitmapFontPreview m_font;
    U2NativePostStartMenuPreview m_menu;
    U2NativeMenuPageLayout m_page_layout;
    U2NativeSavedataStatus m_savedata;
    U2NativeMenuStateMachine m_state;
    std::vector<Text> m_text;
    std::vector<Hit> m_hits;
    int m_width{1920},m_height{1080};
    bool m_layout_ready{false};
};
} // namespace u2::standalone
