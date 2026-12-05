#include "menu_preview.h"
#include "u2_engine.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <new>
#include <string_view>
#include <utility>

float u2_native_MenuTextFitScale(float measured_width, float available_width) {
    const float limit = std::max(0.0f, available_width + 1.0f);
    return measured_width > limit ? limit / measured_width : 1.0f;
}
void u2_native_ScaleMenuText(U2NativeFontText &text, float scale) {
    text.advance *= scale;
    for(auto &q : text.quads) {
        q.x *= scale; q.y *= scale; q.width *= scale; q.height *= scale;
    }
}
U2NativeMenuPromptStyle u2_native_MenuPromptStyle(float context_scale, U2NativeMenuColor context_color) {
    context_color.a *= 0.85f;
    return {context_scale * 0.75f * 0.8f, 2.0f, 50.0f, context_color};
}

bool u2_native_ComputeMenuPageLayout(const U2NativeMenuPagePreview &page, U2NativeMenuPageLayout *out,
                                    const U2NativeFontPreview *font, float context_scale,
                                    bool has_save_title_drawable) {
    if(!out || !std::isfinite(context_scale) || context_scale <= 0 || context_scale > 512) return false;
    if(!font) {
        static const U2NativeFontPreview main_font = [] {
            U2NativeFontPreview f;
            u2_native_LoadMainFontPreview(&f);
            return f;
        }();
        font = &main_font;
    }
    U2NativeMenuPageLayout result;
    result.context_scale = context_scale;
    result.show_logo = page.shows_title_logo();
    // 0x005D1521 -> 0x005D1A00 -> 0x005B6940 -> 0x005B4E90 (selector 1, general/menu/menu-edge/Default):
    // fullscreen vignette quad drawn before logo2 whenever (page_flags & 0x2) == 0.
    result.show_edge_vignette = (page.page_flags & 0x2u) == 0u;
    result.show_box = page.draws_page_box();
    result.has_title = !page.shows_title_logo() && !page.title.empty();
    result.has_title_drawable = !page.shows_title_logo() && page.title_datasource_type() == 34 &&
        page.title_datasource_arg != 0 && has_save_title_drawable;
    if(result.has_title_drawable) result.has_title = false;
    result.show_prompts = !page.hides_standard_prompts();
    // 0x005BC6B6 (1024x256), 0x005A6265..0x005A6273 (h_align=1, v_align=0), 0x005BE953 (+80.0f y offset).
    result.logo_rect = {128.0f, 80.0f, 1024.0f, 256.0f};
    // The preview retains its ten-record viewport; placement within it uses measured bounds.
    result.visible_rows = result.show_logo ? page.controls.size() : std::min<size_t>(page.controls.size(), 10);
    result.needs_scroll = result.visible_rows < page.controls.size();
    result.font_height = result.selected_font_height = context_scale * 0.8f;
    result.row_height = result.font_height;
    result.shadow_offset = 3.0f;
    result.control_shadow_offset = 3.0f;
    result.copyright_bottom_y = 640.0f;
    float content_w = 0, content_h = 0;
    float column_y[2]{}, column_w[2]{};
    for(size_t i = 0; i < page.controls.size(); ++i) {
        const auto &ctrl = page.controls[i];
        float h = 0, w = 0;
        if(ctrl.column < 0) {
            // 0x0057C880: group separators have a default height of 20.
            h = ctrl.type == 1 ? (ctrl.separator_height > 0 ? float(ctrl.separator_height) : 20.0f) : 0.0f;
        } else if(!ctrl.is_spacer() && !ctrl.label.empty()) {
            U2NativeFontText text;
            if(!u2_native_LayoutFontText(*font, ctrl.label, result.font_height, &text)) return false;
            w = text.advance; h = result.font_height;
        }
        const int column = ctrl.column >= 1 ? 1 : 0;
        // 0x005A29C0 flushes both lists before placing a negative-column control.
        float y = ctrl.column < 0 ? std::max(column_y[0], column_y[1]) : column_y[column];
        // PlaceControls (0x005A2110): zero-height drawables add no spacing.
        if(h != 0 && (ctrl.drawable_flags & 0x04000000u)) y += 20.0f;
        result.measured_controls.push_back({0, y, w, h});
        y += h;
        if(h != 0 && (ctrl.drawable_flags & 0x08000000u)) y += 20.0f;
        if(ctrl.column < 0) column_y[0] = column_y[1] = y;
        else column_y[column] = y;
        if(i < result.visible_rows) {
            if(ctrl.column >= 0) {
                column_w[column] = std::max(column_w[column], w);
                if(column == 1 && h != 0) result.multi_column = true;
            } else content_w = std::max(content_w, w);
            content_h = std::max(column_y[0], column_y[1]);
        }
    }
    const float second_x = column_w[0] + page.column_spacing();
    content_w = std::max(content_w, result.multi_column ? second_x + column_w[1] : column_w[0]);
    for(size_t i = 0; i < page.controls.size(); ++i) {
        auto &rect = result.measured_controls[i];
        const int column = page.controls[i].column >= 1 ? 1 : 0;
        rect.x = column == 1 && result.multi_column ? second_x : 0.0f;
        rect.w = result.multi_column && page.controls[i].column >= 0 ? column_w[column] : content_w;
    }
    // No uniform row step: retained fields describe only the drawable font height.
    result.row_step = result.font_height;
    if(page.shows_title_logo()) {
        // 0x005A2E65..0x005A2E9C (0xE61B28=480.0f, 0xE61B2C=610.0f): same vertical anchor as other logo pages.
        const float top = std::min(480.0f - content_h * 0.5f, 610.0f - content_h);
        result.content_rect = {80.0f, top, 1120.0f, content_h};
        result.panel_rect = result.page_box_rect = result.draw_content_rect = result.content_rect;
        result.copyright_y = 560.0f;
    } else {
        // 0x005A2CC3..0x005A2EC6: size and position the unpadded panel first.
        float x = (1280.0f - content_w) * 0.5f;
        float top, width = content_w, height = content_h;
        float content_top;
        if(page.page_flags & 0x800u) {
            width = std::max(content_w + 100.0f, 400.0f);
            x = (1280.0f - width) * 0.5f;
            height = content_h + (result.has_title ? 110.0f : 0.0f);
            top = (720.0f - height) * 0.5f;
            content_top = top + (result.has_title ? 60.0f : 0.0f);
        } else {
            if(content_h <= 240.0f && !(page.page_flags & (0x2000u | 0x100000u))) {
                result.show_logo = true;
                top = std::min(480.0f - content_h * 0.5f, 610.0f - content_h);
            } else {
                top = (720.0f - content_h) * 0.5f;
                if(content_h > 430.0f) top += 430.0f - content_h;
            }
            content_top = top;
        }
        result.panel_rect = {x, top, width, height};
        result.content_rect = {(1280.0f - content_w) * 0.5f, content_top, content_w, content_h};
        result.title_rect = {x, top, width, result.has_title ? context_scale * result.title_scale : 0.0f};
        if(!(page.page_flags & 0x800u)) {
            if(result.has_title || result.has_title_drawable) {
                U2NativeFontText title;
                if(result.has_title && !u2_native_LayoutFontText(*font, page.title, context_scale * result.title_scale, &title)) return false;
                const float measured = result.has_title_drawable ? 1.25f * (context_scale / 42.0f) * 409.6f : title.advance;
                const float title_w = std::min(measured, 300.0f);
                float &content_x = result.content_rect.x;
                if(title_w > content_x - 180.0f) content_x += title_w - (content_x - 180.0f);
                result.title_rect = {content_x - 60.0f - title_w, content_top, title_w, content_h};
            }
            result.panel_rect = {0.0f, content_top - 25.0f, 1280.0f, content_h + 52.0f};
        }
        // 0x005A63BA / 0x005A797B: DrawBox content rect C adds 0x00E33D80 (-25,-10,+50,+20) to Q.
        // 0x005A661F / 0x005A78D0: non-0x800, non-0x400000 pages add (0,-10,0,+20) to panel for B.
        // 0x005A636C: 0x800 popup pages call 0x005BB830 with (-25,-10,+50,+20) on panel.
        const auto &q = result.content_rect;
        result.draw_content_rect = {q.x - 25.0f, q.y - 10.0f, q.w + 50.0f, q.h + 20.0f};
        const auto &panel = result.panel_rect;
        if(page.page_flags & 0x800u) {
            result.page_box_rect = {panel.x - 25.0f, panel.y - 10.0f, panel.w + 50.0f, panel.h + 20.0f};
        } else if(page.page_flags & 0x400000u) {
            result.page_box_rect = panel;
        } else {
            result.page_box_rect = {panel.x, panel.y - 10.0f, panel.w, panel.h + 20.0f};
        }
    }
    // 0x005A6402 / 0x005BAFE5: no page_flags & 0x800 or width guard here.
    result.show_inner_frames = result.show_box && (page.page_flags & 0x400000u) == 0;
    const auto &c = result.content_rect;
    if(result.has_title_drawable) {
        const float w = std::max(0.0f, std::min({409.6f * (context_scale / 42.0f), c.x - 60.0f, c.h * 2.0f}));
        const float h = w * 0.5f;
        const float y = c.y + ((page.page_flags & 0x4u) ? (c.h-h)*0.5f : 0.0f);
        const float x = c.x - 60.0f - w;
        result.title_drawable_rect = {x,y,w,h};
        result.chapter_image_rect = {x+0.08f*w,y+0.11f*h,0.84f*w,0.78f*h};
        result.chapter_frame_rect = {x+0.05f*w,y+0.05f*h,0.90f*w,0.90f*h};
    }
    const auto &dc = result.draw_content_rect;
    const float right = dc.x + dc.w;
    result.left_frame_rect = {102.0f, dc.y + 2.0f, dc.x - 124.0f, dc.h - 4.0f};
    result.content_frame_rect = {dc.x + 2.0f, dc.y + 2.0f, dc.w - 4.0f, dc.h - 4.0f};
    result.right_frame_rect = {right + 22.0f, dc.y + 2.0f, 1156.0f - right, dc.h - 4.0f};
    // 0x005A65C7 / 0x005A50E0..0x005A514F: DrawPrompts anchors to page_box_rect B with height 100.
    const auto &box = result.page_box_rect;
    const bool inset = (page.page_flags & 0x800u) != 0;
    result.prompts_rect = {box.x + (inset ? 20.0f : 100.0f),
        box.y + box.h + (inset ? -35.0f : 15.0f),
        box.w - (inset ? 40.0f : 200.0f), 100.0f};
    result.prompts_y = result.prompts_rect.y;
    result.prompts_right_x = result.prompts_rect.x + result.prompts_rect.w;
    *out = std::move(result);
    return true;
}

bool u2_native_ComputeMenuPageRows(const U2NativeMenuPagePreview &page,
                                   const U2NativeMenuPageLayout &layout,
                                   size_t cursor,
                                   std::vector<U2NativeMenuRowLayout> *out) {
    if(!out) return false;
    out->clear();
    const size_t total = page.controls.size();
    const size_t vis = layout.visible_rows > 0 ? std::min(total, layout.visible_rows) : total;
    size_t scroll_top = 0;
    if(layout.needs_scroll && cursor >= vis && total > vis) {
        scroll_top = std::min(cursor - vis + 1, total - vis);
    }
    const size_t scroll_end = std::min(total, scroll_top + vis);
    bool has_adjustable = false;
    for(const auto &c : page.controls) if(c.is_adjustable()) { has_adjustable = true; break; }
    const auto muted = u2_native_MenuStyleUnselectedColor();
    const auto accent = u2_native_MenuStyleSelectedColor();
    out->reserve(scroll_end - scroll_top);
    if(layout.measured_controls.size() != total) return false;
    const float scroll_y = scroll_top < total ? layout.measured_controls[scroll_top].y : 0.0f;
    for(size_t i = scroll_top; i < scroll_end; ++i) {
        const auto &ctrl = page.controls[i];
        if(ctrl.is_spacer() || ctrl.label.empty()) continue;
        U2NativeMenuRowLayout row;
        row.control_index = i;
        row.row_rect = {layout.content_rect.x + layout.measured_controls[i].x,
                        layout.content_rect.y + layout.measured_controls[i].y - scroll_y,
                        layout.multi_column ? layout.measured_controls[i].w : layout.content_rect.w,
                        layout.measured_controls[i].h};
        row.is_header = (ctrl.type == 0);
        row.selectable = ctrl.is_selectable();
        row.selected = (i == cursor) && row.selectable;
        row.has_value = ctrl.is_adjustable();
        if(row.is_header) {
            const auto hs = u2_native_MenuLabelControlStyle(ctrl.subtype);
            row.color = hs.color;
            row.shadow_offset = hs.shadow_offset;
        } else if(row.selectable) {
            row.color = row.selected ? accent : muted;
            row.shadow_offset = row.selected ? layout.control_shadow_offset : 0.0f;
        } else {
            row.color = muted;
            row.shadow_offset = 0.0f;
        }
        row.font_height = layout.font_height;
        // 0x0057D999: MenuButtonControl (type 2) extracts bit 1 of control+0xB0 (menu.bin +0x14):
        // 0 = left (-1), 1 = center (0). Adjustable rows and headers on adjustable pages stay left.
        if(ctrl.type == 2u) row.label_align = ((ctrl.subtype >> 1u) & 1u) ? 0 : -1;
        else row.label_align = (ctrl.is_adjustable() || has_adjustable) ? -1 : 0;
        if(row.has_value) {
            row.label_rect = {row.row_rect.x, row.row_rect.y, row.row_rect.w * 0.62f, row.row_rect.h};
            row.value_rect = {row.row_rect.x + row.row_rect.w * 0.62f, row.row_rect.y, row.row_rect.w * 0.38f, row.row_rect.h};
        } else {
            row.label_rect = row.row_rect;
            row.value_rect = {};
        }
        out->push_back(row);
    }
    return true;
}

namespace {
constexpr size_t kBudget = 8 * 1024 * 1024;
uint64_t be(const uint8_t *p, size_t n) {
    uint64_t v = 0;
    for(size_t i = 0; i < n; ++i) v = (v << 8) | p[i];
    return v;
}
uint64_t le(const uint8_t *p, size_t n) {
    uint64_t v = 0;
    for(size_t i = 0; i < n; ++i) v |= uint64_t(p[i]) << (8 * i);
    return v;
}
bool utf8(std::string_view text) {
    for(size_t at = 0; at < text.size();) {
        const unsigned first = static_cast<unsigned char>(text[at++]);
        if(first < 0x80) continue;
        unsigned count = 0; uint32_t value = 0, minimum = 0;
        if(first >= 0xC2 && first <= 0xDF) { count = 1; value = first & 31; minimum = 0x80; }
        else if(first >= 0xE0 && first <= 0xEF) { count = 2; value = first & 15; minimum = 0x800; }
        else if(first >= 0xF0 && first <= 0xF4) { count = 3; value = first & 7; minimum = 0x10000; }
        else return false;
        if(count > text.size() - at) return false;
        for(unsigned i = 0; i < count; ++i) {
            const unsigned c = static_cast<unsigned char>(text[at++]);
            if((c & 0xC0) != 0x80) return false;
            value = (value << 6) | (c & 63);
        }
        if(value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) return false;
    }
    return true;
}
bool cstring(const uint8_t *data, size_t size, uint64_t offset, size_t minimum,
             size_t limit, std::string &out) {
    if(offset < minimum || offset >= size) return false;
    const size_t start = size_t(offset), available = std::min(size - start, limit + 1);
    const auto *end = static_cast<const uint8_t *>(std::memchr(data + start, 0, available));
    if(!end) return false;
    const std::string_view text(reinterpret_cast<const char *>(data + start), size_t(end - (data + start)));
    if(!utf8(text)) return false;
    out.assign(text); return true;
}
bool resolve(const std::map<uint32_t, std::string> &table, uint32_t id, std::string &out) {
    const auto it = table.find(id);
    if(it == table.end()) return false;
    out = it->second; return true;
}
struct File {
    int fd;
    explicit File(const char *path) : fd(int(runtime_file_open(path, 0, 0))) {}
    ~File() { if(fd >= 0) runtime_file_close(fd); }
    File(const File &) = delete;
    File &operator=(const File &) = delete;
    bool read(void *out, size_t bytes, uint64_t offset) const {
        return runtime_file_pread(fd, out, bytes, int64_t(offset)) == int64_t(bytes);
    }
};
}

bool u2_native_ReadLocalizationTable(std::map<uint32_t, std::string> *out,
                                     const uint8_t *data, size_t size) {
    if(!out || !data || size < 4 || size > kBudget) return false;
    const uint32_t count = uint32_t(be(data, 4));
    if(count == 0 || count > 65536 || 4 + size_t(count) * 8 > size) return false;
    const size_t pool = 4 + size_t(count) * 8;
    try {
        std::map<uint32_t, std::string> result;
        for(size_t i = 0; i < count; ++i) {
            const uint8_t *record = data + 4 + i * 8;
            const uint32_t id = uint32_t(be(record, 4)), rel = uint32_t(be(record + 4, 4));
            std::string text;
            if(rel >= size - pool || !cstring(data, size, pool + rel, pool, 4096, text) ||
               !result.emplace(id, std::move(text)).second) return false;
        }
        *out = std::move(result); return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_ReadPostStartMenuPreview(U2NativePostStartMenuPreview *out,
                                      const uint8_t *menu_bin, size_t menu_size,
                                      const uint8_t *common_bin, size_t common_size) {
    if(!out) return false;
    std::map<uint32_t, std::string> table;
    if(!u2_native_ReadLocalizationTable(&table, common_bin, common_size)) return false;
    if(!menu_bin || menu_size < 0x80 || menu_size > kBudget) return false;
    const uint64_t count = le(menu_bin + 0x50, 8), offset = le(menu_bin + 0x58, 8);
    if(count == 0 || count > 4096 || offset < 0x60 || offset >= menu_size ||
       count > (menu_size - offset) / 0x70) return false;
    try {
        U2NativePostStartMenuPreview result;
        if(!resolve(table, 0x68730362u, result.select_label) ||
           !resolve(table, 0xD9791B19u, result.back_label) ||
           !resolve(table, 0xFD8B6749u, result.title_menu_label) ||
           !resolve(table, 0xA947CC78u, result.play_label) ||
           !resolve(table, 0x9D39D946u, result.continue_label)) return false;
        for(size_t i = 0; i < count; ++i) {
            const uint8_t *p = menu_bin + size_t(offset) + i * 0x70;
            const uint32_t id = uint32_t(le(p + 8, 4));
            U2NativeMenuPagePreview *known = nullptr; const char *expected_name = nullptr;
            if(id == 0x37656388u) { known = &result.root_main; expected_name = "PAGE_ROOT_MAIN"; }
            else if(id == 0x82D5C00Bu) { known = &result.profile; expected_name = "PAGE_PROFILE"; }
            else if(id == 0x11FEFB39u) { known = &result.new_profile; expected_name = "PAGE_NEWPROFILE"; }
            else if(id == 0xB793B4B2u) { known = &result.ingame_options; expected_name = "PAGE_INGAME_OPTIONS"; }
            else if(id == 0x22D667C0u) { known = &result.bonuses; expected_name = "PAGE_BONUSES"; }
            else if(id == 0xBE2C8B4Bu) { known = &result.chapters; expected_name = "PAGE_CHAPTERS"; }
            else if(id == 0xACE1A9D5u) { known = &result.multimedals; expected_name = "PAGE_MULTIMEDALS"; }
            if(known && known->id != 0) return false;
            U2NativeMenuPagePreview parsed_page;
            parsed_page.id = id;
            if(!cstring(menu_bin, menu_size, le(p, 8), 0x60, 256, parsed_page.name)) return false;
            if(expected_name && parsed_page.name != expected_name) return false;
            const uint64_t title_name = le(p + 0x10, 8);
            if(title_name && !cstring(menu_bin, menu_size, title_name, 0x60, 256, parsed_page.title_string_name)) return false;
            parsed_page.title_string_id = uint32_t(le(p + 0x18, 4));
            if(parsed_page.title_string_id && !resolve(table, parsed_page.title_string_id, parsed_page.title)) {
                if(known) return false;
                parsed_page.title = parsed_page.title_string_name;
            }
            const uint64_t subtitle_name = le(p + 0x20, 8);
            if(subtitle_name && !cstring(menu_bin, menu_size, subtitle_name, 0x60, 256, parsed_page.subtitle_string_name)) return false;
            parsed_page.subtitle_string_id = uint32_t(le(p + 0x28, 4));
            if(parsed_page.subtitle_string_id && !resolve(table, parsed_page.subtitle_string_id, parsed_page.subtitle)) {
                if(known) return false;
                parsed_page.subtitle = parsed_page.subtitle_string_name;
            }
            parsed_page.page_flags = uint32_t(le(p + 0x34, 4));
            parsed_page.layout_x = int32_t(uint32_t(le(p + 0x40, 4)));
            parsed_page.layout_y = int32_t(uint32_t(le(p + 0x44, 4)));
            parsed_page.title_datasource_arg = uint32_t(le(p + 0x48, 4));
            const uint64_t header = le(p + 0x38, 8);
            if(header < 0x60 || header > menu_size - 16) return false;
            const uint64_t controls = le(menu_bin + size_t(header), 8);
            const uint64_t start = le(menu_bin + size_t(header) + 8, 8);
            if(controls > 256 || start < 0x60 || start > menu_size || controls > (menu_size - start) / 0x70) return false;
            parsed_page.controls.reserve(size_t(controls));
            for(size_t j = 0; j < controls; ++j) {
                const uint8_t *c = menu_bin + size_t(start) + j * 0x70;
                U2NativeMenuControlPreview control;
                const uint64_t control_name = le(c, 8), string_name = le(c + 0x20, 8);
                if((control_name && !cstring(menu_bin, menu_size, control_name, 0x60, 256, control.name)) ||
                   (string_name && !cstring(menu_bin, menu_size, string_name, 0x60, 256, control.string_name))) return false;
                control.id = uint32_t(le(c + 8, 4));
                control.type = uint32_t(le(c + 0x10, 4));
                control.subtype = uint32_t(le(c + 0x14, 4));
                control.string_id = uint32_t(le(c + 0x28, 4));
                control.datasource_type = uint32_t(le(c + 0x30, 4));
                control.datasource_index = uint32_t(le(c + 0x34, 4));
                const uint64_t target_name = le(c + 0x48, 8);
                if(target_name && !cstring(menu_bin, menu_size, target_name, 0x60, 256, control.target_page_name)) return false;
                control.target_page_id = uint32_t(le(c + 0x50, 4));
                control.column = int32_t(uint32_t(le(c + 0x58, 4)));
                control.separator_height = int32_t(uint32_t(le(c + 0x60, 4)));
                if(control.string_id) {
                    if(!resolve(table, control.string_id, control.label)) {
                        if(known) return false;
                        control.label = control.string_name;
                    }
                } else if(control.id == 0x161522F1u && control.datasource_type == 16 && control.datasource_index == 0) {
                    // ELF 0x005ACAB0 chooses MENU_CONTINUE or MENU_PLAY; no save state is inferred here.
                    control.label = result.continue_label + " / " + result.play_label;
                }
                parsed_page.controls.push_back(std::move(control));
            }
            if(known) *known = parsed_page;
            result.pages.push_back(std::move(parsed_page));
        }
        if(!result.root_main.id || !result.profile.id || !result.new_profile.id) return false;
        *out = std::move(result); return true;
    } catch(const std::bad_alloc &) { return false; }
}

namespace {
bool load_menu_common(std::vector<uint8_t> &common) {
        File archive("/app0/u2data/build/main/core.psarc");
        if(archive.fd < 0) return false;
        const int64_t file_size = runtime_file_lseek(archive.fd, 0, 2);
        uint8_t header[32];
        if(file_size < 32 || !archive.read(header, sizeof(header), 0) ||
           std::memcmp(header, "PSAR", 4) || std::memcmp(header + 8, "zlib", 4)) return false;
        const uint32_t toc_len = uint32_t(be(header + 12, 4)), entry_sz = uint32_t(be(header + 16, 4));
        const uint32_t entries = uint32_t(be(header + 20, 4)), block_sz = uint32_t(be(header + 24, 4));
        if(toc_len < 32 || toc_len > 16 * 1024 * 1024 || entry_sz != 30 || !entries ||
           block_sz != 65536 || uint64_t(entries) * 30 + 32 > toc_len || toc_len > uint64_t(file_size)) return false;
        std::vector<uint8_t> toc(toc_len - 32);
        if(!archive.read(toc.data(), toc.size(), 32)) return false;
        constexpr uint8_t digest[16] = {0x06,0xcf,0x8f,0x04,0x9a,0x0b,0xb7,0xd2,0x9d,0xd1,0xcf,0xe8,0xfa,0x4e,0xf9,0x00};
        const uint8_t *entry = nullptr;
        for(size_t i = 0; i < entries; ++i) {
            const uint8_t *candidate = toc.data() + i * 30;
            if(std::memcmp(candidate, digest, 16) == 0) {
                if(entry) return false;
                entry = candidate;
            }
        }
        if(!entry) return false;
        const uint64_t block_idx = be(entry + 16, 4), bytes = be(entry + 20, 5), offset = be(entry + 25, 5);
        if(!bytes || bytes > kBudget || offset < toc_len || offset > uint64_t(file_size) || bytes > uint64_t(file_size) - offset) return false;
        const size_t block_table = size_t(entries) * 30;
        const uint64_t total_blocks = (toc.size() - block_table) / 2;
        const uint64_t blocks = (bytes + block_sz - 1) / block_sz;
        if(block_idx > total_blocks || blocks > total_blocks - block_idx) return false;
        for(uint64_t k = 0; k < blocks; ++k) {
            const uint64_t rem = std::min(uint64_t(block_sz), bytes - k * block_sz);
            const uint64_t stored = be(toc.data() + block_table + size_t(block_idx + k) * 2, 2);
            if(stored != 0 && (rem == block_sz || stored != rem)) return false;
        }
        common.resize(size_t(bytes));
        if(!archive.read(common.data(), common.size(), offset)) return false;
    return true;
}
}
bool u2_native_LoadPostStartMenuPreview(U2NativePostStartMenuPreview *out) {
    if(!out) return false;
    try {
        File menu("/app0/u2data/build/main/dc1/ps4/menu.bin");
        if(menu.fd < 0) return false;
        const int64_t menu_size = runtime_file_lseek(menu.fd, 0, 2);
        if(menu_size <= 0 || uint64_t(menu_size) > kBudget) return false;
        std::vector<uint8_t> menu_bytes(size_t(menu_size), uint8_t{0});
        if(!menu.read(menu_bytes.data(), menu_bytes.size(), 0)) return false;
        std::vector<uint8_t> common;
        if(!load_menu_common(common)) return false;
        U2NativePostStartMenuPreview result;
        if(!u2_native_ReadPostStartMenuPreview(&result, menu_bytes.data(), menu_bytes.size(), common.data(), common.size()) ||
           result.ingame_options.id != 0xB793B4B2u || result.ingame_options.controls.empty() ||
           result.bonuses.id != 0x22D667C0u || result.bonuses.controls.empty() ||
           result.chapters.id != 0xBE2C8B4Bu || result.chapters.controls.empty() ||
           result.multimedals.id != 0xACE1A9D5u || result.multimedals.controls.empty()) return false;
        *out = std::move(result);return true;
    } catch(const std::bad_alloc &) { return false; }
}

bool u2_native_HasActiveSavedataSlot(const uint8_t *data, size_t size, uint32_t *out_sum) {
    if(!data || size < 0xD7u) return false;
    uint32_t sum = 0;
    for(size_t i = 0xCD; i <= 0xD6; ++i) sum += data[i];
    if(out_sum) *out_sum = sum;
    return sum != 0;
}

bool u2_native_DetectSavedataStatus(U2NativeSavedataStatus *out) {
    if(!out) return false;
    U2NativeSavedataStatus result;
    auto read_slot = [](const char *path, const char *fallback, uint32_t &sum) {
        // Host files only; read a bounded prefix, never deserialize guest objects.
        std::FILE *file = std::fopen(path, "rb");
        if(!file) file = std::fopen(fallback, "rb");
        if(!file) return false;
        uint8_t bytes[0xD7]{};
        const size_t count = std::fread(bytes, 1, sizeof(bytes), file);
        const bool valid = count == sizeof(bytes) && !std::ferror(file);
        std::fclose(file);
        return valid && u2_native_HasActiveSavedataSlot(bytes, count, &sum);
    };
    result.has_profile = read_slot("user/savedata/1/CUSA02343/SAVEDATA02P/USR-DATA",
        "../user/savedata/1/CUSA02343/SAVEDATA02P/USR-DATA", result.profile_slot_sum);
    result.has_campaign_save = read_slot("user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA",
        "../user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA", result.campaign_slot_sum);
    if(result.has_campaign_save) {
        try {
            const char *paths[]={"user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA",
                                 "../user/savedata/1/CUSA02343/SAVEDATA020/USR-DATA"};
            std::vector<uint8_t> save;
            for(const char *path:paths) {
                std::FILE *file=std::fopen(path,"rb");if(!file) continue;
                struct Close {std::FILE *f;~Close(){std::fclose(f);}} close{file};
                if(std::fseek(file,0,SEEK_END)!=0) break;
                const long n=std::ftell(file);
                if(n<32 || n>4*1024*1024 || std::fseek(file,0,SEEK_SET)!=0) break;
                save.resize(size_t(n));
                if(std::fread(save.data(),1,save.size(),file)!=save.size()) save.clear();
                break;
            }
            uint32_t key=0;
            if(u2_native_DecodeSaveRestoreProperty(save.data(),save.size(),&key)) {
                File tasks("/app0/u2data/build/main/dc1/ps4/tasks.bin");
                const int64_t n=tasks.fd<0 ? -1 : runtime_file_lseek(tasks.fd,0,2);
                if(n>0 && n<=4*1024*1024) {
                    std::vector<uint8_t> bytes(size_t(n),uint8_t{}),common;
                    if(tasks.read(bytes.data(),bytes.size(),0) && load_menu_common(common))
                        u2_native_ResolveSaveChapter(&result,key,bytes.data(),bytes.size(),common.data(),common.size());
                }
            }
        } catch(const std::bad_alloc &) { /* Optional metadata cannot erase slot presence. */ }
    }
    *out = std::move(result);return true;
}

namespace {
size_t first_selectable(const U2NativeMenuPagePreview &page) {
    for(size_t i = 0; i < page.controls.size(); ++i) if(page.controls[i].is_selectable()) return i;
    return 0;
}
uint64_t control_key(const U2NativeMenuControlPreview &ctrl) {
    return (uint64_t(ctrl.id) << 32) | uint64_t(ctrl.datasource_index ^ ctrl.string_id);
}
const std::vector<const char *> &chapter_levels() {
    static const std::vector<const char *> kLevels{
        "con-1-start", "con-2-mid", "museum-courtyard-1", "gompa-entrance", "dig-01-approach"
    };
    return kLevels;
}
const std::vector<const char *> &combo_choices(const U2NativeMenuControlPreview &ctrl,
                                               const U2NativeMenuPagePreview *page) {
    static const std::vector<const char *> kDiff{"Tres facile", "Facile", "Normal", "Difficile", "Extreme"};
    static const std::vector<const char *> kChapters{
        "Ch. 1 - con-1-start", "Ch. 2 - con-2-mid", "Ch. 2 - museum-courtyard-1",
        "Ch. 16 - gompa-entrance", "Ch. 19 - dig-01-approach"
    };
    static const std::vector<const char *> kBool{"Desactive", "Active"};
    static const std::vector<const char *> kChan{"Stereo", "5.1", "7.1"};
    static const std::vector<const char *> kDev{"HDMI", "Optique", "Casque"};
    static const std::vector<const char *> kDyn{"Normal", "Nuit", "Cinema"};
    static const std::vector<const char *> kLang{"Francais", "English"};
    static const std::vector<const char *> kDef{"Option 1", "Option 2", "Option 3"};
    if(ctrl.string_name == "MENU_DIFFICULTY") return kDiff;
    if(page && page->id == 0xBE2C8B4Bu && ctrl.type == 6) return kChapters;
    if(ctrl.string_name == "MENU_MOTIONBLUR" || ctrl.name == "COMBO_MOTIONBLUR") return kBool;
    if(ctrl.string_name == "MENU_AUDIO_CHANNELS") return kChan;
    if(ctrl.string_name == "MENU_AUDIO_DEVICE") return kDev;
    if(ctrl.string_name == "MENU_AUDIO_DYNAMIC_RANGE") return kDyn;
    if(ctrl.string_name == "MENU_TEXTLANGUAGE" || ctrl.string_name == "MENU_SUBTITLESLANGUAGE" ||
       ctrl.string_name == "MENU_SPEECHLANGUAGE") return kLang;
    return kDef;
}
}

bool U2NativeMenuStateMachine::init(const U2NativePostStartMenuPreview *menu, const U2NativeSavedataStatus &save) {
    if(!menu || !menu->root_main.id) return false;
    std::vector<U2NativeMenuStackEntry> initial{{&menu->root_main, menu->root_main.id, first_selectable(menu->root_main)}};
    m_stack = std::move(initial);m_menu = menu;m_save = save;
    m_transition_state = U2NativeMenuTransitionState::Reset;m_last_status_note.clear();
    m_control_values.clear();
    m_pulse_time_sec = 0.0f;
    reset_page_animation(true);return true;
}
const U2NativeMenuPagePreview *U2NativeMenuStateMachine::find_page(uint32_t id) const {
    if(!m_menu || !id) return nullptr;
    for(const auto *page : {&m_menu->root_main, &m_menu->profile, &m_menu->new_profile,
                           &m_menu->ingame_options, &m_menu->bonuses, &m_menu->chapters, &m_menu->multimedals}) {
        if(page->id == id) return page;
    }
    for(const auto &page : m_menu->pages) {
        if(page.id == id) return &page;
    }
    return nullptr;
}
const U2NativeMenuPagePreview *U2NativeMenuStateMachine::current_page() const {
    return m_stack.empty() ? nullptr : m_stack.back().page;
}
std::string U2NativeMenuStateMachine::display_control_label(const U2NativeMenuControlPreview &ctrl) const {
    if(m_menu && ctrl.id == 0x161522F1u) {
        const auto &label = m_save.has_campaign_save ? m_menu->continue_label : m_menu->play_label;
        if(!label.empty()) return label;
    }
    return ctrl.label;
}
int U2NativeMenuStateMachine::control_value(const U2NativeMenuControlPreview &ctrl) const {
    const auto it = m_control_values.find(control_key(ctrl));
    if(it != m_control_values.end()) return it->second;
    if(ctrl.type == 5) return 5;
    if(ctrl.type == 3 && (ctrl.string_name == "MENU_SUBTITLES" || ctrl.string_name == "MENU_HINTS")) return 1;
    return 0;
}
std::string U2NativeMenuStateMachine::format_control_value(const U2NativeMenuControlPreview &ctrl) const {
    const int val = control_value(ctrl);
    if(ctrl.type == 3) return val ? "< Oui >" : "< Non >";
    if(ctrl.type == 5) return std::to_string(std::clamp(val, 0, 10) * 10) + "%";
    if(ctrl.type == 6) {
        const auto &choices = combo_choices(ctrl, current_page());
        const size_t idx = choices.empty() ? 0 : size_t(std::clamp(val, 0, int(choices.size()) - 1));
        return choices.empty() ? "" : (std::string("< ") + choices[idx] + " >");
    }
    return "";
}
bool U2NativeMenuStateMachine::adjust_control(int delta) {
    const auto *ctrl = selected_control();
    if(!ctrl || !ctrl->is_adjustable() || delta == 0) return false;
    const uint64_t key = control_key(*ctrl);
    const int cur = control_value(*ctrl);
    int next = cur;
    if(ctrl->type == 3) {
        next = cur ? 0 : 1;
    } else if(ctrl->type == 5) {
        next = std::clamp(cur + (delta > 0 ? 1 : -1), 0, 10);
    } else if(ctrl->type == 6) {
        const int n = int(combo_choices(*ctrl, current_page()).size());
        if(n <= 0) return false;
        next = (cur + (delta > 0 ? 1 : n - 1)) % n;
    }
    m_control_values[key] = next;
    return true;
}
bool U2NativeMenuStateMachine::set_cursor(size_t index) {
    const auto *page = current_page();
    if(!page || index >= page->controls.size() || !page->controls[index].is_selectable()) return false;
    m_stack.back().cursor = index;return true;
}
bool U2NativeMenuStateMachine::move_cursor(int delta) {
    const auto *page = current_page();
    if(!page || delta == 0) return false;
    size_t count = 0;
    for(const auto &ctrl : page->controls) if(ctrl.is_selectable()) ++count;
    if(!count) return false;
    // Widen before negation so INT_MIN remains defined. Reduce full revolutions.
    const int64_t wide = delta;
    const size_t steps = size_t(wide < 0 ? -wide : wide) % count;
    size_t cursor = current_cursor();
    for(size_t step = 0; step < steps; ++step) {
        do {
            cursor = delta > 0 ? (cursor + 1) % page->controls.size() :
                (cursor == 0 ? page->controls.size() - 1 : cursor - 1);
        } while(!page->controls[cursor].is_selectable());
    }
    return set_cursor(cursor);
}
bool U2NativeMenuStateMachine::move_cursor_column(int horizontal_delta) {
    const auto *page = current_page();
    const auto *selected = selected_control();
    if(!page || !selected || selected->is_adjustable() || selected->column < 0 || horizontal_delta == 0) return false;
    const int from = selected->column >= 1 ? 1 : 0;
    const int to = from + (horizontal_delta > 0 ? 1 : -1);
    if(to < 0 || to > 1) return false;
    const size_t cursor = current_cursor();
    size_t begin = cursor, end = cursor + 1;
    while(begin > 0 && page->controls[begin - 1].column >= 0) --begin;
    while(end < page->controls.size() && page->controls[end].column >= 0) ++end;
    // This input mapping is a host policy, not a claim about ELF input handling.
    // Match selectable row ordinal; clamp to the last row of a shorter column.
    size_t row = 0;
    for(size_t i = begin; i < cursor; ++i)
        if(page->controls[i].is_selectable() && (page->controls[i].column >= 1 ? 1 : 0) == from) ++row;
    size_t target = page->controls.size();
    for(size_t i = begin; i < end; ++i) {
        if(!page->controls[i].is_selectable() || (page->controls[i].column >= 1 ? 1 : 0) != to) continue;
        target = i;
        if(row == 0) break;
        --row;
    }
    return target < page->controls.size() && set_cursor(target);
}
const U2NativeMenuControlPreview *U2NativeMenuStateMachine::selected_control() const {
    const auto *page = current_page();
    return page && current_cursor() < page->controls.size() && page->controls[current_cursor()].is_selectable()
        ? &page->controls[current_cursor()] : nullptr;
}
U2NativeMenuTransitionResult U2NativeMenuStateMachine::transition_to_page(uint32_t id, bool reset_stack) {
    const uint32_t from = current_page() ? current_page()->id : 0;
    const auto *target = find_page(id);
    if(!target) return {false, U2NativeMenuActionKind::None, from, from, "", ""};
    U2NativeMenuActionKind action;
    if(reset_stack) {
        std::vector<U2NativeMenuStackEntry> initial{{target, id, first_selectable(*target)}};
        m_stack = std::move(initial);
        m_transition_state = U2NativeMenuTransitionState::Reset;action = U2NativeMenuActionKind::TransitionReset;
    } else {
        const auto found = std::find_if(m_stack.begin(), m_stack.end(), [id](const auto &entry) { return entry.page_id == id; });
        if(found != m_stack.end()) {
            m_stack.erase(found + 1, m_stack.end());
            m_transition_state = U2NativeMenuTransitionState::Pop;action = U2NativeMenuActionKind::TransitionPop;
        } else {
            m_stack.push_back({target, id, first_selectable(*target)});
            m_transition_state = U2NativeMenuTransitionState::Push;action = U2NativeMenuActionKind::TransitionPush;
        }
    }
    m_last_status_note.clear();reset_page_animation(true);return {true, action, from, id, "", ""};
}
U2NativeMenuTransitionResult U2NativeMenuStateMachine::press_select() {
    const uint32_t id = current_page() ? current_page()->id : 0;
    const auto *ctrl = selected_control();
    if(!ctrl) return {false, U2NativeMenuActionKind::None, id, id, "", ""};
    if(ctrl->type == 3 || ctrl->type == 6) {
        adjust_control(1);
        m_last_status_note.clear();
        return {true, U2NativeMenuActionKind::None, id, id, "", ""};
    }
    U2NativeMenuTransitionResult result{true, U2NativeMenuActionKind::None, id, id, "", ""};
    if(ctrl->target_page_id) {
        if(find_page(ctrl->target_page_id)) return transition_to_page(ctrl->target_page_id, false);
        result.status_note = "Sous-menu non porte : " + (ctrl->target_page_name.empty() ? std::to_string(ctrl->target_page_id) : ctrl->target_page_name);
    } else if(ctrl->name.find("RESET") != std::string::npos && current_page()) {
        for(const auto &c : current_page()->controls) m_control_values.erase(control_key(c));
        result.status_note = "Parametres par defaut restaures";
    } else if(ctrl->name == "BUTTON_BONUSES" || ctrl->name == "BUTTON_BONUSES_IN_GAME") {
        if(find_page(0x22D667C0u)) return transition_to_page(0x22D667C0u, false);
        result.handled = false;
    } else if(ctrl->name == "BUTTON_MULTIMEDALS") {
        if(find_page(0xACE1A9D5u)) return transition_to_page(0xACE1A9D5u, false);
        result.handled = false;
    } else if(ctrl->name == "BUTTON_SAVEGAME") {
        result.status_note = "Sauvegarde automatique active (savedata host)";
    } else if(ctrl->name == "BUTTON_GAMEROOT_RESTART") {
        result.action = U2NativeMenuActionKind::PauseRestartCheckpoint;
        result.status_note = "Rechargement du point de controle";
    } else if(ctrl->name == "BUTTON_GAMEROOT_QUIT") {
        result.action = U2NativeMenuActionKind::PauseQuitToMenu;
        result.target_level = "menu-temple";
        result.status_note = "Retour au menu principal";
    } else if(ctrl->name == "BP_BUTTON_NEWGAME_ULTRAEASY" || ctrl->name == "BUTTON_NEWGAME_EASY" ||
              ctrl->name == "BUTTON_NEWGAME_NORMAL" || ctrl->name == "BUTTON_NEWGAME_HARD" ||
              ctrl->name == "BUTTON_NEWGAME_ULTRAHARD" || ctrl->name == "BP_BUTTON_NEWGAME_ULTRA_ULTRAHARD") {
        m_selected_difficulty = ctrl->label.empty() ? "Normal" : ctrl->label;
        result.action = U2NativeMenuActionKind::DeferredNewGame;
        result.target_level = "con-1-start";
        result.status_note = "Chargement niveau : con-1-start (" + m_selected_difficulty + ")";
    } else {
        switch(ctrl->id) {
        case 0x2BBBB5C5u: return transition_to_page(m_save.has_profile ? 0x82D5C00Bu : 0x11FEFB39u, false);
        case 0xFA872AA5u:
            if(find_page(0xB793B4B2u)) return transition_to_page(0xB793B4B2u, false);
            [[fallthrough]];
        case 0xC79A65B5u:
            if(find_page(0x8917D4ADu)) return transition_to_page(0x8917D4ADu, false);
            result.action = U2NativeMenuActionKind::DeferredGameplayOptions;
            result.status_note = "Action differee : Options de jeu";break;
        case 0xB861A261u:
            if(find_page(0x85BFFFF6u)) return transition_to_page(0x85BFFFF6u, false);
            result.action = U2NativeMenuActionKind::DeferredNewGame;
            result.target_level = "con-1-start";
            result.status_note = "Chargement niveau : con-1-start (Nouvelle partie)";break;
        case 0xF7A5B490u:
            result.action = U2NativeMenuActionKind::DeferredLoadGame;
            if(m_save.has_campaign_save) {
                result.target_level = "con-1-start";
                result.status_note = "Chargement sauvegarde : con-1-start";
            } else {
                result.status_note = "Aucune sauvegarde campagne detectee";
            }
            break;
        case 0x161522F1u:
            result.action = U2NativeMenuActionKind::DeferredContinueOrPlay;
            result.target_level = "con-1-start";
            result.status_note = "Chargement niveau : con-1-start (Continuer)";break;
        case 0x131BA09Bu: {
            result.action = U2NativeMenuActionKind::DeferredContinueOrPlay;
            const auto &levels = chapter_levels();
            size_t chapter_idx = 0;
            if(const auto *page = current_page()) {
                for(const auto &c : page->controls) {
                    if(c.type == 6 && c.string_name != "MENU_DIFFICULTY") {
                        chapter_idx = size_t(std::clamp(control_value(c), 0, int(levels.size()) - 1));
                        break;
                    }
                }
            }
            result.target_level = levels[chapter_idx];
            result.status_note = std::string("Chargement niveau : ") + result.target_level + " (Chapitre)";
            break;
        }
        default: result.handled = false;break;
        }
    }
    m_last_status_note = result.status_note;return result;
}
U2NativeMenuTransitionResult U2NativeMenuStateMachine::press_back() {
    const uint32_t from = current_page() ? current_page()->id : 0;
    if(m_stack.size() <= 1) return {false, U2NativeMenuActionKind::None, from, from, "", ""};
    m_stack.pop_back();m_transition_state = U2NativeMenuTransitionState::Pop;m_last_status_note.clear();
    reset_page_animation(true);
    return {true, U2NativeMenuActionKind::TransitionPop, from, current_page()->id, "", ""};
}
U2NativeMenuTransitionResult U2NativeMenuStateMachine::reset_to_root() {
    return transition_to_page(m_menu ? m_menu->root_main.id : 0, true);
}
U2NativeMenuTransitionResult U2NativeMenuStateMachine::enter_pause_menu() {
    return transition_to_page(0xF05CD578u, true);
}
bool U2NativeMenuStateMachine::is_pause_menu() const {
    return !m_stack.empty() && m_stack.front().page_id == 0xF05CD578u;
}

float u2_native_EvalMenuPulseAlpha(float time_sec, float duration) {
    const float phase = std::fmod(std::max(0.0f, time_sec) * 20.0f, duration + 40.0f);
    if(phase < 20.0f) return phase * 0.05f;
    if(phase <= duration + 20.0f) return 1.0f;
    return (duration + 40.0f - phase) * 0.05f;
}

float u2_native_EvalMenuEase(U2NativeMenuEaseMode mode, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    switch(mode) {
    case U2NativeMenuEaseMode::Cosine: {
        constexpr float kPi = 3.14159265358979323846f;
        return 0.5f * std::cos(kPi * clamped + kPi) + 0.5f;
    }
    case U2NativeMenuEaseMode::QuadIn: return clamped * clamped;
    case U2NativeMenuEaseMode::QuadOut: return 1.0f - (1.0f - clamped) * (1.0f - clamped);
    case U2NativeMenuEaseMode::Linear: return clamped;
    case U2NativeMenuEaseMode::Smoothstep: return clamped * clamped * (3.0f - 2.0f * clamped);
    case U2NativeMenuEaseMode::Scaled02: return std::clamp(t / kU2NativeMenuTransitionDurationSec, 0.0f, 1.0f);
    }
    return clamped;
}

U2NativeMenuColor u2_native_ApplyTextStyleColorTransform(U2NativeMenuColor color) {
    const float lum = (color.r + color.g + color.b) / 3.0f;
    auto xform = [lum](float c) {
        const float boosted = std::clamp(lum + (c - lum) * 1.5f, 0.0f, 1.0f);
        return std::pow(boosted, 0.9f);
    };
    return {xform(color.r), xform(color.g), xform(color.b), std::clamp(color.a, 0.0f, 1.0f)};
}

bool u2_native_MenuDrawBoxStyleColor(uint32_t style_id, float input_alpha, U2NativeMenuColor *out) {
    if(!out || !std::isfinite(input_alpha)) return false;
    // Constructor 0x005796B0: immediate RGB writes override the rodata vectors.
    auto f = [](uint32_t bits) { return std::bit_cast<float>(bits); };
    U2NativeMenuColor c;
    switch(style_id) {
    case 0x6C8FFEEFu: c = {1.0f, 1.0f, 1.0f, 1.0f}; break;
    case 0xDD1ABA30u: c = {f(0x3E86BED7u), f(0x3E147394u), f(0x3DD43E1Du), f(0x3F7BFBFDu)}; break;
    case 0x18848035u: c = {f(0x3F25431Eu), f(0x3EE54F54u), f(0x3E849F3Cu), 0}; break;
    case 0x6E77EFC9u: c = {f(0x3B724D62u), f(0x3C364A2Cu), f(0x3DC5272Cu), f(0x3ECCCCCEu)}; break;
    case 0xFCEC3A28u: c = {f(0x3E02972Cu), f(0x3DEEBF4Au), f(0x3DC5272Cu), f(0x3F1C9C9Du)}; break;
    case 0xF82D279Fu: c = {f(0x3E178CCDu), f(0x3DDEA3F4u), f(0x3D4A7ABEu), 1.0f}; break;
    case 0xF56E0146u: c = {f(0x3DC041FEu), f(0x3D7D92B2u), f(0x3CF7DC87u), f(0x3EFCFCFEu)}; break;
    case 0xF1AF1CF1u: c = {0.0f, f(0x3B724D62u), f(0x3C364A2Cu), f(0x3F0C8C8Du)}; break;
    case 0x73B75F68u: c = {f(0x3F111A73u), f(0x3EBA2A4Bu), f(0x3E60C9C8u), 1}; break;
    case 0xB9F73E49u: c = {f(0x3DB6AB16u), f(0x3D301327u), f(0x3D301327u), f(0x3F64E4E6u)}; break;
    case 0x6DA14938u: c = {1.0f, 1.0f, 1.0f, 1.0f}; break;
    case 0x0CFEEAFCu: c = {f(0x3F0F7CE1u), f(0x3EDA1043u), f(0x3E9AB032u), f(0x3F3EBEBFu)}; break;
    case 0x8736FC45u: c = {f(0x3ECC702Du), f(0x3F078ED6u), f(0x3F016406u), f(0x3F1E9E9Fu)}; break;
    case 0x63DF88E4u: c = {f(0x3F111A73u), f(0x3F0C494Fu), f(0x3EF0DD8Cu), f(0x3F4CCCCEu)}; break;
    case 0xA1BEC40Au: c = {f(0x3ECC702Du), f(0x3F078ED6u), f(0x3F016406u), f(0x3F1E9E9Fu)}; break;
    default: return false;
    }
    c.a *= input_alpha;
    *out = u2_native_ApplyTextStyleColorTransform(c);
    return true;
}

U2NativeMenuColor u2_native_MenuStyleUnselectedColor() {
    U2NativeMenuColor c{};
    u2_native_MenuDrawBoxStyleColor(0x0CFEEAFCu, 1.0f, &c);
    return c;
}

U2NativeMenuColor u2_native_MenuStyleHeaderColor() {
    U2NativeMenuColor c{};
    u2_native_MenuDrawBoxStyleColor(0xA1BEC40Au, 1.0f, &c);
    return c;
}

U2NativeMenuLabelStyle u2_native_MenuLabelControlStyle(uint32_t subtype) {
    // 0x0057C150..0x0057C2B7: MenuLabelControl::GetStyle.
    U2NativeMenuLabelStyle s{};
    uint32_t packed = 0;
    if(subtype & 0x01u) {
        s.scale = 1.125f;
    } else if(subtype & 0x02u) {
        s.scale = 0.9f;
        packed = 0xB0B0B0B0u;
    } else if(subtype & 0x04u) {
        s.scale = 1.0f;
        packed = 0xD0D2C095u;
    } else if(subtype & 0x20u) {
        s.scale = 1.2f;
        // 0x0057C1B6..0x0057C1C0 -> 0x0057A090(0x0CFEEAFC, 0xFF): packed +0x1C8 = 0xBE8E6C4D.
        auto c = u2_native_ApplyTextStyleColorTransform(
            {float(0x8Eu) / 255.0f, float(0x6Cu) / 255.0f, float(0x4Du) / 255.0f,
             float((0xBEu * 0xFFu) >> 8) / 255.0f});
        const uint32_t r = uint32_t(c.r * 255.0f) & 0xFFu;
        const uint32_t g = uint32_t(c.g * 255.0f) & 0xFFu;
        const uint32_t b = uint32_t(c.b * 255.0f) & 0xFFu;
        const uint32_t a = (0xBEu * 0xFFu) >> 8;
        packed = (a << 24) | (r << 16) | (g << 8) | b;
    } else {
        s.scale = 0.9f;
    }
    if(subtype & 0x08u) s.scale *= 0.7f;
    if(subtype & 0x10u) s.scale *= 1.4f;
    if(packed != 0u) {
        s.color = {
            float((packed >> 16) & 0xFFu) / 255.0f,
            float((packed >> 8) & 0xFFu) / 255.0f,
            float(packed & 0xFFu) / 255.0f,
            float((packed >> 24) & 0xFFu) / 255.0f
        };
        s.shadow_offset = 0.0f;
    } else {
        s.color = u2_native_MenuStyleHeaderColor();
        s.shadow_offset = 3.0f;
    }
    return s;
}

U2NativeMenuPageTitleStyle u2_native_MenuPageTitleStyle(uint32_t page_flags) {
    // 0x005A48AF..0x005A4DC8: 0x2000 banner pages (when not 0x800) use 0x63DF88E4, scale 1.75, shadow +4;
    // 0x800 popups and standard side-title pages use 0x8736FC45, scale 1.25, base context shadow 0.
    U2NativeMenuPageTitleStyle s{};
    if((page_flags & 0x800u) == 0u && (page_flags & 0x2000u) != 0u) {
        s.scale = 1.75f;
        s.shadow_offset = 4.0f;
        u2_native_MenuDrawBoxStyleColor(0x63DF88E4u, 1.0f, &s.color);
    } else {
        s.scale = 1.25f;
        s.shadow_offset = 0.0f;
        u2_native_MenuDrawBoxStyleColor(0x8736FC45u, 1.0f, &s.color);
    }
    return s;
}

U2NativeMenuTextShadow u2_native_EvalMenuTextShadow(U2NativeMenuColor text_color, float shadow_offset) {
    // 0x005B580E..0x005B585E: skip when shadow_offset <= 0.001f (0x00E61CC4).
    if(!std::isfinite(shadow_offset) || shadow_offset <= 0.001f ||
       !std::isfinite(text_color.r) || !std::isfinite(text_color.g) ||
       !std::isfinite(text_color.b) || !std::isfinite(text_color.a) || text_color.a <= 0.0f) {
        return {};
    }
    const float a = std::clamp(text_color.a, 0.0f, 1.0f);
    const float dark_mul = (text_color.r < 0.15f && text_color.g < 0.15f && text_color.b < 0.15f) ? 0.5f : 1.0f;
    const float ramp = std::min(0.5f * shadow_offset, 1.0f);
    const int alpha_byte = std::clamp(int((0.5f * a) * ramp * dark_mul * 255.0f), 0, 255);
    if(alpha_byte <= 0) return {};
    const float dy = float(int(shadow_offset + 0.5f));
    return {true, 0.0f, dy, {0.0f, 0.0f, 0.0f, float(alpha_byte) / 255.0f}};
}

float u2_native_InterpolateMenuScalar(float unselected, float selected, float t, U2NativeMenuEaseMode mode) {
    const float w = u2_native_EvalMenuEase(mode, t);
    return unselected + (selected - unselected) * w;
}

std::array<U2NativeMenuFillBand, 3> u2_native_MenuWarmFill(U2NativeMenuRect box,
    U2NativeMenuRect content, float alpha) {
    U2NativeMenuColor solid{}, transparent{};
    u2_native_MenuDrawBoxStyleColor(0xDD1ABA30u, alpha, &solid);
    u2_native_MenuDrawBoxStyleColor(0x18848035u, alpha, &transparent);
    // 0x005B8EAF..0x005B8F3D -> 0x005B6DF5: ramp width is C.x.
    const float left = box.x + 50.0f, right = box.x + box.w - 50.0f;
    return {{{{left, box.y, content.x, box.h}, transparent, solid},
             {{right - content.x, box.y, content.x, box.h}, solid, transparent},
             {{left + content.x, box.y, right - left - 2.0f * content.x, box.h}, solid, solid}}};
}

U2NativeMenuColor u2_native_MenuInnerFrameColor(float context_alpha) {
    if(!std::isfinite(context_alpha)) return {0,0,0,0};
    // 0x005B5700 truncates context alpha*255; 0x0057A110..135 multiplies
    // packed style alpha (0xE4) by that byte, then shifts by 8.
    const unsigned input = unsigned(std::clamp(context_alpha, 0.0f, 1.0f) * 255.0f);
    auto c = u2_native_ApplyTextStyleColorTransform({22.0f/255, 10.0f/255, 10.0f/255,
                                                   float((228u * input) >> 8) / 255});
    // Packed GetTextStyleById truncates transformed RGB to bytes as well.
    c.r = float(unsigned(c.r * 255)) / 255;
    c.g = float(unsigned(c.g * 255)) / 255;
    c.b = float(unsigned(c.b * 255)) / 255;
    return c;
}

std::array<U2NativeMenuFrameQuad, 12> u2_native_MenuInnerFrameQuads(U2NativeMenuRect r) {
    const float right = r.x + r.w, bottom = r.y + r.h;
    // 0x005B6465..65E6: point followed by extrusion direction. No positive
    // width/height guard in this path, including crossed paths for narrow frames.
    struct Point { float x, y, nx, ny; };
    const Point path[]{
        {right,r.y,1,-1}, {right-5,r.y,0,-1}, {r.x+5,r.y,0,-1}, {r.x,r.y,-1,-1},
        {r.x,r.y+5,-1,0}, {r.x,bottom-5,-1,0}, {r.x,bottom,-1,1},
        {r.x+5,bottom,0,1}, {right-5,bottom,0,1}, {right,bottom,1,1},
        {right,bottom-5,1,0}, {right,r.y+5,1,0}
    };
    std::array<U2NativeMenuFrameQuad, 12> quads{};
    for(size_t i = 0; i < quads.size(); ++i) {
        const auto &a = path[i], &b = path[(i + 1) % quads.size()];
        // 0x005B5F4D..5FE2: 10 * .5, applied to both sides of each path point.
        quads[i] = {{{a.x+5*a.nx,a.y+5*a.ny}, {b.x+5*b.nx,b.y+5*b.ny},
                     {a.x-5*a.nx,a.y-5*a.ny}, {b.x-5*b.nx,b.y-5*b.ny}}};
    }
    return quads;
}

bool u2_native_BuildMenuDrawBoxQuads(const U2NativeMenuPageLayout &layout,
                                     float page_fade,
                                     float anim_phase,
                                     std::vector<U2NativeMenuDrawBoxQuad> *out,
                                     bool alt_exterior_fade) {
    auto finite_rect = [](const U2NativeMenuRect &r) {
        return std::isfinite(r.x) && std::isfinite(r.y) && std::isfinite(r.w) && std::isfinite(r.h);
    };
    if(!out || !std::isfinite(page_fade) || !std::isfinite(anim_phase) ||
       !finite_rect(layout.page_box_rect) || !finite_rect(layout.draw_content_rect) ||
       (layout.show_inner_frames && (!finite_rect(layout.left_frame_rect) ||
                                     !finite_rect(layout.right_frame_rect) ||
                                     !finite_rect(layout.content_frame_rect)))) {
        return false;
    }
    if(!layout.show_box) {
        out->clear();
        return true;
    }
    try {
        std::vector<U2NativeMenuDrawBoxQuad> result;
        result.reserve(128);

        const auto &B = layout.page_box_rect;
        const auto &C = layout.draw_content_rect;
        const float bx = B.x, by = B.y, bw = B.w, bh = B.h, br = bx + bw, bb = by + bh;
        const float cx = C.x, cy = C.y, cw = C.w, ch = C.h, cr = cx + cw, cb = cy + ch;
        const float a = std::clamp(page_fade, 0.0f, 1.0f);
        const float t = anim_phase;
        auto f = [](uint32_t bits) { return std::bit_cast<float>(bits); };
        auto style = [](uint32_t id, float alpha_in) {
            U2NativeMenuColor col{};
            u2_native_MenuDrawBoxStyleColor(id, alpha_in, &col);
            return col;
        };
        auto lerp_v = [](const U2NativeMenuDrawVertex &va, const U2NativeMenuDrawVertex &vb,
                         float s, float env_w) -> U2NativeMenuDrawVertex {
            const float inv = 1.0f - s;
            return {
                inv * va.x + s * vb.x,
                inv * va.y + s * vb.y,
                inv * va.u + s * vb.u,
                inv * va.v + s * vb.v,
                {
                    inv * va.color.r + s * vb.color.r,
                    inv * va.color.g + s * vb.color.g,
                    inv * va.color.b + s * vb.color.b,
                    (inv * va.color.a + s * vb.color.a) * env_w
                }
            };
        };

        float ramp = 0.0f, shift = 0.0f;
        // 0x005B7140: horizontal trapezoid envelope clipper (active non-zero intervals 1..3 of 0x00DEF0E0).
        auto emit_clipped = [&](uint32_t family, uint32_t selector,
                                const std::array<U2NativeMenuDrawVertex, 4> &q) {
            const float b1 = 0.1f * ramp;
            const float b2 = ramp;
            const float min_r = ramp + 1.0f;
            const float b3 = std::max(1280.0f + shift - ramp, min_r);
            const float b4 = std::max(1280.0f + shift - 0.1f * ramp, min_r);
            const struct { float lo, hi, w0, w1; } spans[3] = {
                {b1, b2, 0.0f, 1.0f},
                {b2, b3, 1.0f, 1.0f},
                {b3, b4, 1.0f, 0.0f},
            };
            const float x_min = std::min(q[0].x, q[1].x);
            const float x_max = std::max(q[0].x, q[1].x);
            if(x_max <= x_min) return;
            for(const auto &sp : spans) {
                if(sp.hi <= sp.lo || x_min >= sp.hi || x_max <= sp.lo) continue;
                const float c0 = std::max(x_min, sp.lo);
                const float c1 = std::min(x_max, sp.hi);
                if(c1 <= c0) continue;
                const float u0 = (c0 - sp.lo) / (sp.hi - sp.lo);
                const float u1 = (c1 - sp.lo) / (sp.hi - sp.lo);
                const float env0 = (1.0f - u0) * sp.w0 + u0 * sp.w1;
                const float env1 = (1.0f - u1) * sp.w0 + u1 * sp.w1;
                const float s0 = (c0 - x_min) / (x_max - x_min);
                const float s1 = (c1 - x_min) / (x_max - x_min);
                U2NativeMenuDrawBoxQuad sliced{family, selector, {}};
                if(q[0].x <= q[1].x) {
                    sliced.vertices[0] = lerp_v(q[0], q[1], s0, env0);
                    sliced.vertices[1] = lerp_v(q[0], q[1], s1, env1);
                    sliced.vertices[2] = lerp_v(q[3], q[2], s1, env1);
                    sliced.vertices[3] = lerp_v(q[3], q[2], s0, env0);
                } else {
                    sliced.vertices[0] = lerp_v(q[1], q[0], s0, env0);
                    sliced.vertices[1] = lerp_v(q[1], q[0], s1, env1);
                    sliced.vertices[2] = lerp_v(q[2], q[3], s1, env1);
                    sliced.vertices[3] = lerp_v(q[2], q[3], s0, env0);
                }
                result.push_back(sliced);
            }
        };

        auto emit_rect = [&](uint32_t family, uint32_t selector,
                             float x0, float y0, float x1, float y1,
                             float u0, float v0, float u1, float v1,
                             U2NativeMenuColor c_tl, U2NativeMenuColor c_tr,
                             U2NativeMenuColor c_br, U2NativeMenuColor c_bl) {
            emit_clipped(family, selector, {{
                {x0, y0, u0, v0, c_tl},
                {x1, y0, u1, v0, c_tr},
                {x1, y1, u1, v1, c_br},
                {x0, y1, u0, v1, c_bl},
            }});
        };

        // 0x005B6AB0: 3-band horizontal gradient helper preserving exact corner diagonals.
        auto emit_grad_rect = [&](uint32_t family, U2NativeMenuRect r, float rw,
                                  U2NativeMenuColor c_rcx, U2NativeMenuColor c_r8,
                                  U2NativeMenuColor c_r9, U2NativeMenuColor c_stk, bool flag) {
            const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
            if(flag) {
                emit_clipped(family, 10u, {{{x0, y0, 0, 0, c_rcx}, {x0 + rw, y0, 0, 0, c_r8},
                                            {x0 + rw, y1, 0, 0, c_r9}, {x0, y1, 0, 0, c_stk}}});
                emit_clipped(family, 10u, {{{x1, y0, 0, 0, c_rcx}, {x1 - rw, y0, 0, 0, c_r8},
                                            {x1 - rw, y1, 0, 0, c_r9}, {x1, y1, 0, 0, c_stk}}});
                emit_clipped(family, 10u, {{{x0 + rw, y0, 0, 0, c_r8}, {x1 - rw, y0, 0, 0, c_r8},
                                            {x1 - rw, y1, 0, 0, c_r9}, {x0 + rw, y1, 0, 0, c_r9}}});
            } else {
                emit_clipped(family, 10u, {{{x0, y1, 0, 0, c_stk}, {x0 + rw, y1, 0, 0, c_r9},
                                            {x0 + rw, y0, 0, 0, c_r8}, {x0, y0, 0, 0, c_rcx}}});
                emit_clipped(family, 10u, {{{x1, y1, 0, 0, c_stk}, {x1 - rw, y1, 0, 0, c_r9},
                                            {x1 - rw, y0, 0, 0, c_r8}, {x1, y0, 0, 0, c_rcx}}});
                emit_clipped(family, 10u, {{{x0 + rw, y0, 0, 0, c_r8}, {x1 - rw, y0, 0, 0, c_r8},
                                            {x1 - rw, y1, 0, 0, c_r9}, {x0 + rw, y1, 0, 0, c_r9}}});
            }
        };

        const float one_minus_a = 1.0f - a;
        const float sq_1ma = one_minus_a * one_minus_a;

        // Family 1 (0x005B8767..0x005B8DCE): exterior top & bottom border shadows.
        ramp = one_minus_a * cx;
        shift = -1000.0f * sq_1ma * one_minus_a;
        const U2NativeMenuColor kZero{0.0f, 0.0f, 0.0f, 0.0f};
        if(alt_exterior_fade) {
            const U2NativeMenuColor kAlt{0.0f, 0.0f, 0.0f, 0.65f * a};
            emit_rect(1u, 10u, bx, by - 104.0f, br, by - 4.0f, 0, 0, 0, 0, kAlt, kAlt, kZero, kZero);
            emit_rect(1u, 10u, bx, by - 104.0f, br, by - 4.0f, 0, 0, 0, 0, kZero, kZero, kAlt, kAlt);
            emit_rect(1u, 10u, bx, bb + 4.0f, br, bb + 104.0f, 0, 0, 0, 0, kAlt, kAlt, kZero, kZero);
            emit_rect(1u, 10u, bx, bb + 4.0f, br, bb + 104.0f, 0, 0, 0, 0, kZero, kZero, kAlt, kAlt);
        } else {
            const U2NativeMenuColor kEdge{0.0f, 0.0f, 0.0f, a};
            emit_rect(1u, 1u, bx, by - 24.0f, br, by - 4.0f, 0.0f, 0.25f, 1.0f, 0.0f, kZero, kZero, kEdge, kEdge);
            emit_rect(1u, 1u, bx, bb + 4.0f, br, bb + 44.0f, 0.0f, 0.0f, 1.0f, 0.25f, kEdge, kEdge, kZero, kZero);
        }

        // Families 2..5 share ramp = cx, shift = -1000 * (1 - a)^2 (0x005B8DE5..0x005B8DF3).
        ramp = cx;
        shift = -1000.0f * sq_1ma;

        // Family 2 (0x005B8E3D..0x005B8F3D): 3-band warm bronze fill.
        const auto s_warm0 = style(0x18848035u, a);
        const auto s_warm1 = style(0xDD1ABA30u, a);
        emit_grad_rect(2u, {bx + 50.0f, by, bw - 100.0f, bh}, cx, s_warm0, s_warm1, s_warm1, s_warm0, false);

        // Family 3 (0x005B8FD0..0x005B99C4): 6 paper-grime margin & gutter strips (0xF1AF1CF1).
        auto s_grime_margin = style(0xF1AF1CF1u, f(0x3F733333u));
        s_grime_margin.a *= a;
        const float k3 = f(0x3C666667u); // 0.0140625f = 9 / 640
        auto emit_grime3 = [&](float x0, float y0, float x1, float y1) {
            emit_rect(3u, 3u, x0, y0, x1, y1, x0 * k3 + t, y0 * k3, x1 * k3 + t, y1 * k3,
                      s_grime_margin, s_grime_margin, s_grime_margin, s_grime_margin);
        };
        emit_grime3(bx, by, br, cy);
        emit_grime3(bx, cb, br, bb);
        emit_grime3(bx, cy, 100.0f, cb);
        emit_grime3(cx - 20.0f, cy, cx, cb);
        emit_grime3(cr, cy, cr + 20.0f, cb);
        emit_grime3(1180.0f, cy, br, cb);

        // Family 4 (0x005B99C9..0x005B9BF6): 100-unit interior warm top & cyan bottom tints.
        const U2NativeMenuColor kWarmTop{1.0f, 1.0f, 0.8f, 0.10f * a};
        const U2NativeMenuColor kCyanBot{0.0f, 1.0f, 1.0f, 0.05f * a};
        emit_rect(4u, 10u, bx, by, br, by + 100.0f, 0, 0, 0, 0, kWarmTop, kWarmTop, kZero, kZero);
        emit_rect(4u, 10u, bx, bb - 100.0f, br, bb, 0, 0, 0, 0, kZero, kZero, kCyanBot, kCyanBot);

        // Family 5 (0x005B9BFB..0x005BA05A): 4 lateral mid-band cyan highlights outside C.
        const float mid_y = by + 0.5f * bh;
        const float half_d = std::min(0.4f * bh, 150.0f);
        const U2NativeMenuColor kMidPeak{0.0f, 1.0f, 1.0f, 0.08f * a};
        const U2NativeMenuColor kMidZero{0.0f, 1.0f, 1.0f, 0.0f};
        emit_rect(5u, 10u, bx, mid_y - half_d, cx, mid_y, 0, 0, 0, 0, kMidZero, kMidZero, kMidPeak, kMidPeak);
        emit_rect(5u, 10u, bx, mid_y, cx, mid_y + half_d, 0, 0, 0, 0, kMidPeak, kMidPeak, kMidZero, kMidZero);
        emit_rect(5u, 10u, cr, mid_y - half_d, br, mid_y, 0, 0, 0, 0, kMidZero, kMidZero, kMidPeak, kMidPeak);
        emit_rect(5u, 10u, cr, mid_y, br, mid_y + half_d, 0, 0, 0, 0, kMidPeak, kMidPeak, kMidZero, kMidZero);

        // Families 6..8 use ramp = 0.4 * cx (0x005BA067), spanning [by - 4, bb + 4].
        ramp = 0.4f * cx;
        const float yt = by - 4.0f, yb = bb + 4.0f;

        // Family 6 (0x005BA05F..0x005BA581): 3 paper-grime parchment wash quads (0xFCEC3A28, k = 1/256).
        const auto s6 = style(0xFCEC3A28u, a);
        const U2NativeMenuColor s6_0{s6.r, s6.g, s6.b, 0.0f};
        constexpr float k6 = 1.0f / 256.0f;
        emit_rect(6u, 3u, bx, yt, bx + 300.0f, yb, bx * k6 + t, yt * k6, (bx + 300.0f) * k6 + t, yb * k6, s6_0, s6, s6, s6_0);
        emit_rect(6u, 3u, bx + 300.0f, yt, br - 300.0f, yb, (bx + 300.0f) * k6 + t, yt * k6, (br - 300.0f) * k6 + t, yb * k6, s6, s6, s6, s6);
        emit_rect(6u, 3u, br - 300.0f, yt, br, yb, (br - 300.0f) * k6 + t, yt * k6, br * k6 + t, yb * k6, s6, s6_0, s6_0, s6);

        // Family 7 (0x005BA586..0x005BA8CB): 2 paper-grime lateral 500u washes (0xF82D279F, k = 1/512).
        const auto s7 = style(0xF82D279Fu, a);
        const U2NativeMenuColor s7_0{s7.r, s7.g, s7.b, 0.0f};
        constexpr float k7 = 1.0f / 512.0f;
        emit_rect(7u, 3u, bx, yt, bx + 500.0f, yb, bx * k7 + t, yt * k7, (bx + 500.0f) * k7 + t, yb * k7, s7, s7_0, s7_0, s7);
        emit_rect(7u, 3u, br - 500.0f, yt, br, yb, (br - 500.0f) * k7 + t, yt * k7, br * k7 + t, yb * k7, s7_0, s7, s7, s7_0);

        // Family 8 (0x005BA8D0..0x005BAC2D): 2 paper-grime top & bottom edge washes (0xF56E0146).
        const auto s8 = style(0xF56E0146u, a);
        const U2NativeMenuColor s8_0{s8.r, s8.g, s8.b, 0.0f};
        const float k8 = f(0x3BB33333u); // 0.00546875f = 7 / 1280
        const float e8 = std::min(0.25f * (bh + 8.0f), 150.0f);
        emit_rect(8u, 3u, bx, yt, br, yt + e8, bx * k8 + t, yt * k8, br * k8 + t, (yt + e8) * k8, s8, s8, s8_0, s8_0);
        emit_rect(8u, 3u, bx, yb - e8, br, yb, bx * k8 + t, (yb - e8) * k8, br * k8 + t, yb * k8, s8_0, s8_0, s8, s8);

        // Families 9..11 restore ramp = cx (0x005BAC32).
        ramp = cx;

        // Family 9 (0x005BAC32..0x005BAEE4): 2 untextured cool edge fades (0x6E77EFC9).
        const auto s9 = style(0x6E77EFC9u, a);
        const U2NativeMenuColor s9_0{s9.r, s9.g, s9.b, 0.0f};
        emit_rect(9u, 10u, bx, yt, bx + 300.0f, yb, 0, 0, 0, 0, s9, s9_0, s9_0, s9);
        emit_rect(9u, 10u, br - 300.0f, yt, br, yb, 0, 0, 0, 0, s9_0, s9, s9, s9_0);

        // Family 10 (0x005BAEE9..0x005BAF87 -> 0x005B7F60): 8-quad outer drop shadow around C.
        const float reach = 10.0f * std::clamp(0.5f * (1.0f + std::sin(6.28318548f * t)), 0.0f, 1.0f);
        const U2NativeMenuColor kShad{0.0f, 0.0f, 0.0f, 0.25f * a};
        const float c_bot1 = cy + ch - 1.0f;
        emit_rect(10u, 10u, cx - reach, cy, cx, c_bot1, 0, 0, 1, 1, kZero, kShad, kShad, kZero);
        emit_rect(10u, 10u, cr - 1.0f, cy, cr - 1.0f + reach, c_bot1, 0, 0, 1, 1, kShad, kZero, kZero, kShad);
        emit_grad_rect(10u, {cx - reach, c_bot1, cw + 2.0f * reach, reach}, reach, kZero, kShad, kZero, kZero, true);
        emit_grad_rect(10u, {cx - reach, cy - reach, cw + 2.0f * reach, reach}, reach, kZero, kZero, kShad, kZero, false);

        // Family 11 (0x005BAF8C..0x005BAFE0 -> 0x005B78C0): 4 mitered paper-grime inset trapezoids inside C.
        constexpr float d11 = 20.0f, k11 = 1.0f / 128.0f;
        const U2NativeMenuColor s11{1.0f, 0.8f, 0.8f, 0.025f * a};
        const U2NativeMenuColor s11_0{1.0f, 0.8f, 0.8f, 0.0f};
        auto v11 = [&](float px, float py, U2NativeMenuColor col) -> U2NativeMenuDrawVertex {
            return {px, py, px * k11, py * k11, col};
        };
        emit_clipped(11u, 3u, {{v11(cx, cy, s11), v11(cx + d11, cy + d11, s11_0),
                                v11(cx + d11, cb - d11, s11_0), v11(cx, cb, s11)}});
        emit_clipped(11u, 3u, {{v11(cx, cy, s11), v11(cr, cy, s11),
                                v11(cr - d11, cy + d11, s11_0), v11(cx + d11, cy + d11, s11_0)}});
        emit_clipped(11u, 3u, {{v11(cr - d11, cy + d11, s11_0), v11(cr, cy, s11),
                                v11(cr, cb, s11), v11(cr - d11, cb - d11, s11_0)}});
        emit_clipped(11u, 3u, {{v11(cr - d11, cb - d11, s11_0), v11(cr, cb, s11),
                                v11(cx, cb, s11), v11(cx + d11, cb - d11, s11_0)}});

        // Family 12 (0x005BAFE5..0x005BB494 -> 0x005C03A0 -> 0x005B5DE0):
        // 3 extruded 12-segment paint-strip-thin inner frames (direct 0x00BDD130 submission, unclipped by ramp).
        if(layout.show_inner_frames) {
            const float u_seed_k = f(0x3703126Fu); // 0x00E61EC8 (7.8125e-6f)
            const float u_scale = f(0x3AE00000u);  // 0.001708984375f (7 / 4096)
            auto emit_frame = [&](U2NativeMenuRect r, float frame_alpha) {
                const auto tint = u2_native_MenuInnerFrameColor(frame_alpha);
                const float right_x = r.x + r.w, bot_y = r.y + r.h;
                struct Pt { float x, y, nx, ny; };
                const Pt path[12] = {
                    {right_x, r.y, 1, -1}, {right_x - 5, r.y, 0, -1}, {r.x + 5, r.y, 0, -1}, {r.x, r.y, -1, -1},
                    {r.x, r.y + 5, -1, 0}, {r.x, bot_y - 5, -1, 0}, {r.x, bot_y, -1, 1},
                    {r.x + 5, bot_y, 0, 1}, {right_x - 5, bot_y, 0, 1}, {right_x, bot_y, 1, 1},
                    {right_x, bot_y - 5, 1, 0}, {right_x, r.y + 5, 1, 0}
                };
                const float u0 = r.x * r.y * u_seed_k;
                float dist = 0.0f;
                for(size_t i = 0; i < 12; ++i) {
                    const auto &pa = path[i];
                    const auto &pb = path[(i + 1) % 12];
                    const float seg = std::hypot(pa.x - pb.x, pa.y - pb.y);
                    const float ua = u0 + dist * u_scale;
                    dist += seg;
                    const float ub = u0 + dist * u_scale;
                    result.push_back({12u, 13u, {{
                        {pa.x + 5.0f * pa.nx, pa.y + 5.0f * pa.ny, ua, 0.0f, tint},
                        {pb.x + 5.0f * pb.nx, pb.y + 5.0f * pb.ny, ub, 0.0f, tint},
                        {pb.x - 5.0f * pb.nx, pb.y - 5.0f * pb.ny, ub, 1.0f, tint},
                        {pa.x - 5.0f * pa.nx, pa.y - 5.0f * pa.ny, ua, 1.0f, tint},
                    }}});
                }
            };
            emit_frame(layout.left_frame_rect, 0.5f * a * 0.75f);
            emit_frame(layout.right_frame_rect, 0.5f * a * 0.75f);
            emit_frame(layout.content_frame_rect, 0.5f * a);
        }

        // Family 13 (0x005BB4A3..0x005BB7F8): 2 paint-strip-thin top & bottom outer edge strips (ramp = 0.5 * cx).
        ramp = 0.5f * cx;
        const auto edge = style(0x73B75F68u, 0.5f * a);
        const U2NativeMenuColor edge_bot{edge.r * 0.85f, edge.g * 0.85f, edge.b * 0.85f, edge.a};
        emit_rect(13u, 13u, bx, by - 5.0f, br, by + 5.0f, t, 0.0f, t + 2.1875f, 1.0f, edge, edge, edge, edge);
        emit_rect(13u, 13u, bx, bb - 5.0f, br, bb + 5.0f, t + 0.5f, 1.0f, t + 2.6875f, 0.0f,
                  edge_bot, edge_bot, edge_bot, edge_bot);

        *out = std::move(result);
        return true;
    } catch(const std::bad_alloc &) {
        return false;
    }
}

U2NativeMenuColor u2_native_InterpolateMenuColor(U2NativeMenuColor unselected, U2NativeMenuColor selected,
                                                 float t, U2NativeMenuEaseMode mode) {
    const float w = u2_native_EvalMenuEase(mode, t);
    auto lerp = [w](float a, float b) { return a + (b - a) * w; };
    return {lerp(unselected.r, selected.r), lerp(unselected.g, selected.g),
            lerp(unselected.b, selected.b), lerp(unselected.a, selected.a)};
}

void U2NativeMenuStateMachine::reset_page_animation(bool snap_focus) {
    m_page_fade = 0.0f;
    const auto *page = current_page();
    m_control_focus.assign(page ? page->controls.size() : 0, 0.0f);
    if(snap_focus && page && current_cursor() < m_control_focus.size() && page->controls[current_cursor()].is_selectable())
        m_control_focus[current_cursor()] = 1.0f;
}

void U2NativeMenuStateMachine::tick(float dt_sec) {
    if(!(dt_sec > 0.0f) || !std::isfinite(dt_sec)) return;
    m_pulse_time_sec += dt_sec;
    const float step = dt_sec / kU2NativeMenuTransitionDurationSec;
    m_page_fade = std::min(1.0f, m_page_fade + step);
    const auto *page = current_page();
    if(!page) return;
    if(m_control_focus.size() != page->controls.size()) m_control_focus.assign(page->controls.size(), 0.0f);
    const size_t cursor = current_cursor();
    for(size_t i = 0; i < page->controls.size(); ++i) {
        const bool active = (i == cursor) && page->controls[i].is_selectable();
        m_control_focus[i] = active ? std::min(1.0f, m_control_focus[i] + step)
                                    : std::max(0.0f, m_control_focus[i] - step);
    }
}

void U2NativeMenuStateMachine::snap_animations() {
    m_page_fade = 1.0f;
    const auto *page = current_page();
    if(!page) { m_control_focus.clear(); return; }
    m_control_focus.assign(page->controls.size(), 0.0f);
    const size_t cursor = current_cursor();
    if(cursor < m_control_focus.size() && page->controls[cursor].is_selectable()) m_control_focus[cursor] = 1.0f;
}

float U2NativeMenuStateMachine::control_focus(size_t index) const {
    return index < m_control_focus.size() ? m_control_focus[index] : 0.0f;
}


namespace {
// Standard Blowfish pi words, verified byte-for-byte at ELF VA DF3550 (P),
// DF2550..DF354F (S); initializer references CF005B..CF00C6. Data only.
constexpr uint32_t save_bf_initial[] = {
    0x243F6A88u,0x85A308D3u,0x13198A2Eu,0x03707344u,0xA4093822u,0x299F31D0u,0x082EFA98u,0xEC4E6C89u,
    0x452821E6u,0x38D01377u,0xBE5466CFu,0x34E90C6Cu,0xC0AC29B7u,0xC97C50DDu,0x3F84D5B5u,0xB5470917u,
    0x9216D5D9u,0x8979FB1Bu,0xD1310BA6u,0x98DFB5ACu,0x2FFD72DBu,0xD01ADFB7u,0xB8E1AFEDu,0x6A267E96u,
    0xBA7C9045u,0xF12C7F99u,0x24A19947u,0xB3916CF7u,0x0801F2E2u,0x858EFC16u,0x636920D8u,0x71574E69u,
    0xA458FEA3u,0xF4933D7Eu,0x0D95748Fu,0x728EB658u,0x718BCD58u,0x82154AEEu,0x7B54A41Du,0xC25A59B5u,
    0x9C30D539u,0x2AF26013u,0xC5D1B023u,0x286085F0u,0xCA417918u,0xB8DB38EFu,0x8E79DCB0u,0x603A180Eu,
    0x6C9E0E8Bu,0xB01E8A3Eu,0xD71577C1u,0xBD314B27u,0x78AF2FDAu,0x55605C60u,0xE65525F3u,0xAA55AB94u,
    0x57489862u,0x63E81440u,0x55CA396Au,0x2AAB10B6u,0xB4CC5C34u,0x1141E8CEu,0xA15486AFu,0x7C72E993u,
    0xB3EE1411u,0x636FBC2Au,0x2BA9C55Du,0x741831F6u,0xCE5C3E16u,0x9B87931Eu,0xAFD6BA33u,0x6C24CF5Cu,
    0x7A325381u,0x28958677u,0x3B8F4898u,0x6B4BB9AFu,0xC4BFE81Bu,0x66282193u,0x61D809CCu,0xFB21A991u,
    0x487CAC60u,0x5DEC8032u,0xEF845D5Du,0xE98575B1u,0xDC262302u,0xEB651B88u,0x23893E81u,0xD396ACC5u,
    0x0F6D6FF3u,0x83F44239u,0x2E0B4482u,0xA4842004u,0x69C8F04Au,0x9E1F9B5Eu,0x21C66842u,0xF6E96C9Au,
    0x670C9C61u,0xABD388F0u,0x6A51A0D2u,0xD8542F68u,0x960FA728u,0xAB5133A3u,0x6EEF0B6Cu,0x137A3BE4u,
    0xBA3BF050u,0x7EFB2A98u,0xA1F1651Du,0x39AF0176u,0x66CA593Eu,0x82430E88u,0x8CEE8619u,0x456F9FB4u,
    0x7D84A5C3u,0x3B8B5EBEu,0xE06F75D8u,0x85C12073u,0x401A449Fu,0x56C16AA6u,0x4ED3AA62u,0x363F7706u,
    0x1BFEDF72u,0x429B023Du,0x37D0D724u,0xD00A1248u,0xDB0FEAD3u,0x49F1C09Bu,0x075372C9u,0x80991B7Bu,
    0x25D479D8u,0xF6E8DEF7u,0xE3FE501Au,0xB6794C3Bu,0x976CE0BDu,0x04C006BAu,0xC1A94FB6u,0x409F60C4u,
    0x5E5C9EC2u,0x196A2463u,0x68FB6FAFu,0x3E6C53B5u,0x1339B2EBu,0x3B52EC6Fu,0x6DFC511Fu,0x9B30952Cu,
    0xCC814544u,0xAF5EBD09u,0xBEE3D004u,0xDE334AFDu,0x660F2807u,0x192E4BB3u,0xC0CBA857u,0x45C8740Fu,
    0xD20B5F39u,0xB9D3FBDBu,0x5579C0BDu,0x1A60320Au,0xD6A100C6u,0x402C7279u,0x679F25FEu,0xFB1FA3CCu,
    0x8EA5E9F8u,0xDB3222F8u,0x3C7516DFu,0xFD616B15u,0x2F501EC8u,0xAD0552ABu,0x323DB5FAu,0xFD238760u,
    0x53317B48u,0x3E00DF82u,0x9E5C57BBu,0xCA6F8CA0u,0x1A87562Eu,0xDF1769DBu,0xD542A8F6u,0x287EFFC3u,
    0xAC6732C6u,0x8C4F5573u,0x695B27B0u,0xBBCA58C8u,0xE1FFA35Du,0xB8F011A0u,0x10FA3D98u,0xFD2183B8u,
    0x4AFCB56Cu,0x2DD1D35Bu,0x9A53E479u,0xB6F84565u,0xD28E49BCu,0x4BFB9790u,0xE1DDF2DAu,0xA4CB7E33u,
    0x62FB1341u,0xCEE4C6E8u,0xEF20CADAu,0x36774C01u,0xD07E9EFEu,0x2BF11FB4u,0x95DBDA4Du,0xAE909198u,
    0xEAAD8E71u,0x6B93D5A0u,0xD08ED1D0u,0xAFC725E0u,0x8E3C5B2Fu,0x8E7594B7u,0x8FF6E2FBu,0xF2122B64u,
    0x8888B812u,0x900DF01Cu,0x4FAD5EA0u,0x688FC31Cu,0xD1CFF191u,0xB3A8C1ADu,0x2F2F2218u,0xBE0E1777u,
    0xEA752DFEu,0x8B021FA1u,0xE5A0CC0Fu,0xB56F74E8u,0x18ACF3D6u,0xCE89E299u,0xB4A84FE0u,0xFD13E0B7u,
    0x7CC43B81u,0xD2ADA8D9u,0x165FA266u,0x80957705u,0x93CC7314u,0x211A1477u,0xE6AD2065u,0x77B5FA86u,
    0xC75442F5u,0xFB9D35CFu,0xEBCDAF0Cu,0x7B3E89A0u,0xD6411BD3u,0xAE1E7E49u,0x00250E2Du,0x2071B35Eu,
    0x226800BBu,0x57B8E0AFu,0x2464369Bu,0xF009B91Eu,0x5563911Du,0x59DFA6AAu,0x78C14389u,0xD95A537Fu,
    0x207D5BA2u,0x02E5B9C5u,0x83260376u,0x6295CFA9u,0x11C81968u,0x4E734A41u,0xB3472DCAu,0x7B14A94Au,
    0x1B510052u,0x9A532915u,0xD60F573Fu,0xBC9BC6E4u,0x2B60A476u,0x81E67400u,0x08BA6FB5u,0x571BE91Fu,
    0xF296EC6Bu,0x2A0DD915u,0xB6636521u,0xE7B9F9B6u,0xFF34052Eu,0xC5855664u,0x53B02D5Du,0xA99F8FA1u,
    0x08BA4799u,0x6E85076Au,0x4B7A70E9u,0xB5B32944u,0xDB75092Eu,0xC4192623u,0xAD6EA6B0u,0x49A7DF7Du,
    0x9CEE60B8u,0x8FEDB266u,0xECAA8C71u,0x699A17FFu,0x5664526Cu,0xC2B19EE1u,0x193602A5u,0x75094C29u,
    0xA0591340u,0xE4183A3Eu,0x3F54989Au,0x5B429D65u,0x6B8FE4D6u,0x99F73FD6u,0xA1D29C07u,0xEFE830F5u,
    0x4D2D38E6u,0xF0255DC1u,0x4CDD2086u,0x8470EB26u,0x6382E9C6u,0x021ECC5Eu,0x09686B3Fu,0x3EBAEFC9u,
    0x3C971814u,0x6B6A70A1u,0x687F3584u,0x52A0E286u,0xB79C5305u,0xAA500737u,0x3E07841Cu,0x7FDEAE5Cu,
    0x8E7D44ECu,0x5716F2B8u,0xB03ADA37u,0xF0500C0Du,0xF01C1F04u,0x0200B3FFu,0xAE0CF51Au,0x3CB574B2u,
    0x25837A58u,0xDC0921BDu,0xD19113F9u,0x7CA92FF6u,0x94324773u,0x22F54701u,0x3AE5E581u,0x37C2DADCu,
    0xC8B57634u,0x9AF3DDA7u,0xA9446146u,0x0FD0030Eu,0xECC8C73Eu,0xA4751E41u,0xE238CD99u,0x3BEA0E2Fu,
    0x3280BBA1u,0x183EB331u,0x4E548B38u,0x4F6DB908u,0x6F420D03u,0xF60A04BFu,0x2CB81290u,0x24977C79u,
    0x5679B072u,0xBCAF89AFu,0xDE9A771Fu,0xD9930810u,0xB38BAE12u,0xDCCF3F2Eu,0x5512721Fu,0x2E6B7124u,
    0x501ADDE6u,0x9F84CD87u,0x7A584718u,0x7408DA17u,0xBC9F9ABCu,0xE94B7D8Cu,0xEC7AEC3Au,0xDB851DFAu,
    0x63094366u,0xC464C3D2u,0xEF1C1847u,0x3215D908u,0xDD433B37u,0x24C2BA16u,0x12A14D43u,0x2A65C451u,
    0x50940002u,0x133AE4DDu,0x71DFF89Eu,0x10314E55u,0x81AC77D6u,0x5F11199Bu,0x043556F1u,0xD7A3C76Bu,
    0x3C11183Bu,0x5924A509u,0xF28FE6EDu,0x97F1FBFAu,0x9EBABF2Cu,0x1E153C6Eu,0x86E34570u,0xEAE96FB1u,
    0x860E5E0Au,0x5A3E2AB3u,0x771FE71Cu,0x4E3D06FAu,0x2965DCB9u,0x99E71D0Fu,0x803E89D6u,0x5266C825u,
    0x2E4CC978u,0x9C10B36Au,0xC6150EBAu,0x94E2EA78u,0xA5FC3C53u,0x1E0A2DF4u,0xF2F74EA7u,0x361D2B3Du,
    0x1939260Fu,0x19C27960u,0x5223A708u,0xF71312B6u,0xEBADFE6Eu,0xEAC31F66u,0xE3BC4595u,0xA67BC883u,
    0xB17F37D1u,0x018CFF28u,0xC332DDEFu,0xBE6C5AA5u,0x65582185u,0x68AB9802u,0xEECEA50Fu,0xDB2F953Bu,
    0x2AEF7DADu,0x5B6E2F84u,0x1521B628u,0x29076170u,0xECDD4775u,0x619F1510u,0x13CCA830u,0xEB61BD96u,
    0x0334FE1Eu,0xAA0363CFu,0xB5735C90u,0x4C70A239u,0xD59E9E0Bu,0xCBAADE14u,0xEECC86BCu,0x60622CA7u,
    0x9CAB5CABu,0xB2F3846Eu,0x648B1EAFu,0x19BDF0CAu,0xA02369B9u,0x655ABB50u,0x40685A32u,0x3C2AB4B3u,
    0x319EE9D5u,0xC021B8F7u,0x9B540B19u,0x875FA099u,0x95F7997Eu,0x623D7DA8u,0xF837889Au,0x97E32D77u,
    0x11ED935Fu,0x16681281u,0x0E358829u,0xC7E61FD6u,0x96DEDFA1u,0x7858BA99u,0x57F584A5u,0x1B227263u,
    0x9B83C3FFu,0x1AC24696u,0xCDB30AEBu,0x532E3054u,0x8FD948E4u,0x6DBC3128u,0x58EBF2EFu,0x34C6FFEAu,
    0xFE28ED61u,0xEE7C3C73u,0x5D4A14D9u,0xE864B7E3u,0x42105D14u,0x203E13E0u,0x45EEE2B6u,0xA3AAABEAu,
    0xDB6C4F15u,0xFACB4FD0u,0xC742F442u,0xEF6ABBB5u,0x654F3B1Du,0x41CD2105u,0xD81E799Eu,0x86854DC7u,
    0xE44B476Au,0x3D816250u,0xCF62A1F2u,0x5B8D2646u,0xFC8883A0u,0xC1C7B6A3u,0x7F1524C3u,0x69CB7492u,
    0x47848A0Bu,0x5692B285u,0x095BBF00u,0xAD19489Du,0x1462B174u,0x23820E00u,0x58428D2Au,0x0C55F5EAu,
    0x1DADF43Eu,0x233F7061u,0x3372F092u,0x8D937E41u,0xD65FECF1u,0x6C223BDBu,0x7CDE3759u,0xCBEE7460u,
    0x4085F2A7u,0xCE77326Eu,0xA6078084u,0x19F8509Eu,0xE8EFD855u,0x61D99735u,0xA969A7AAu,0xC50C06C2u,
    0x5A04ABFCu,0x800BCADCu,0x9E447A2Eu,0xC3453484u,0xFDD56705u,0x0E1E9EC9u,0xDB73DBD3u,0x105588CDu,
    0x675FDA79u,0xE3674340u,0xC5C43465u,0x713E38D8u,0x3D28F89Eu,0xF16DFF20u,0x153E21E7u,0x8FB03D4Au,
    0xE6E39F2Bu,0xDB83ADF7u,0xE93D5A68u,0x948140F7u,0xF64C261Cu,0x94692934u,0x411520F7u,0x7602D4F7u,
    0xBCF46B2Eu,0xD4A20068u,0xD4082471u,0x3320F46Au,0x43B7D4B7u,0x500061AFu,0x1E39F62Eu,0x97244546u,
    0x14214F74u,0xBF8B8840u,0x4D95FC1Du,0x96B591AFu,0x70F4DDD3u,0x66A02F45u,0xBFBC09ECu,0x03BD9785u,
    0x7FAC6DD0u,0x31CB8504u,0x96EB27B3u,0x55FD3941u,0xDA2547E6u,0xABCA0A9Au,0x28507825u,0x530429F4u,
    0x0A2C86DAu,0xE9B66DFBu,0x68DC1462u,0xD7486900u,0x680EC0A4u,0x27A18DEEu,0x4F3FFEA2u,0xE887AD8Cu,
    0xB58CE006u,0x7AF4D6B6u,0xAACE1E7Cu,0xD3375FECu,0xCE78A399u,0x406B2A42u,0x20FE9E35u,0xD9F385B9u,
    0xEE39D7ABu,0x3B124E8Bu,0x1DC9FAF7u,0x4B6D1856u,0x26A36631u,0xEAE397B2u,0x3A6EFA74u,0xDD5B4332u,
    0x6841E7F7u,0xCA7820FBu,0xFB0AF54Eu,0xD8FEB397u,0x454056ACu,0xBA489527u,0x55533A3Au,0x20838D87u,
    0xFE6BA9B7u,0xD096954Bu,0x55A867BCu,0xA1159A58u,0xCCA92963u,0x99E1DB33u,0xA62A4A56u,0x3F3125F9u,
    0x5EF47E1Cu,0x9029317Cu,0xFDF8E802u,0x04272F70u,0x80BB155Cu,0x05282CE3u,0x95C11548u,0xE4C66D22u,
    0x48C1133Fu,0xC70F86DCu,0x07F9C9EEu,0x41041F0Fu,0x404779A4u,0x5D886E17u,0x325F51EBu,0xD59BC0D1u,
    0xF2BCC18Fu,0x41113564u,0x257B7834u,0x602A9C60u,0xDFF8E8A3u,0x1F636C1Bu,0x0E12B4C2u,0x02E1329Eu,
    0xAF664FD1u,0xCAD18115u,0x6B2395E0u,0x333E92E1u,0x3B240B62u,0xEEBEB922u,0x85B2A20Eu,0xE6BA0D99u,
    0xDE720C8Cu,0x2DA2F728u,0xD0127845u,0x95B794FDu,0x647D0862u,0xE7CCF5F0u,0x5449A36Fu,0x877D48FAu,
    0xC39DFD27u,0xF33E8D1Eu,0x0A476341u,0x992EFF74u,0x3A6F6EABu,0xF4F8FD37u,0xA812DC60u,0xA1EBDDF8u,
    0x991BE14Cu,0xDB6E6B0Du,0xC67B5510u,0x6D672C37u,0x2765D43Bu,0xDCD0E804u,0xF1290DC7u,0xCC00FFA3u,
    0xB5390F92u,0x690FED0Bu,0x667B9FFBu,0xCEDB7D9Cu,0xA091CF0Bu,0xD9155EA3u,0xBB132F88u,0x515BAD24u,
    0x7B9479BFu,0x763BD6EBu,0x37392EB3u,0xCC115979u,0x8026E297u,0xF42E312Du,0x6842ADA7u,0xC66A2B3Bu,
    0x12754CCCu,0x782EF11Cu,0x6A124237u,0xB79251E7u,0x06A1BBE6u,0x4BFB6350u,0x1A6B1018u,0x11CAEDFAu,
    0x3D25BDD8u,0xE2E1C3C9u,0x44421659u,0x0A121386u,0xD90CEC6Eu,0xD5ABEA2Au,0x64AF674Eu,0xDA86A85Fu,
    0xBEBFE988u,0x64E4C3FEu,0x9DBC8057u,0xF0F7C086u,0x60787BF8u,0x6003604Du,0xD1FD8346u,0xF6381FB0u,
    0x7745AE04u,0xD736FCCCu,0x83426B33u,0xF01EAB71u,0xB0804187u,0x3C005E5Fu,0x77A057BEu,0xBDE8AE24u,
    0x55464299u,0xBF582E61u,0x4E58F48Fu,0xF2DDFDA2u,0xF474EF38u,0x8789BDC2u,0x5366F9C3u,0xC8B38E74u,
    0xB475F255u,0x46FCD9B9u,0x7AEB2661u,0x8B1DDF84u,0x846A0E79u,0x915F95E2u,0x466E598Eu,0x20B45770u,
    0x8CD55591u,0xC902DE4Cu,0xB90BACE1u,0xBB8205D0u,0x11A86248u,0x7574A99Eu,0xB77F19B6u,0xE0A9DC09u,
    0x662D09A1u,0xC4324633u,0xE85A1F02u,0x09F0BE8Cu,0x4A99A025u,0x1D6EFE10u,0x1AB93D1Du,0x0BA5A4DFu,
    0xA186F20Fu,0x2868F169u,0xDCB7DA83u,0x573906FEu,0xA1E2CE9Bu,0x4FCD7F52u,0x50115E01u,0xA70683FAu,
    0xA002B5C4u,0x0DE6D027u,0x9AF88C27u,0x773F8641u,0xC3604C06u,0x61A806B5u,0xF0177A28u,0xC0F586E0u,
    0x006058AAu,0x30DC7D62u,0x11E69ED7u,0x2338EA63u,0x53C2DD94u,0xC2C21634u,0xBBCBEE56u,0x90BCB6DEu,
    0xEBFC7DA1u,0xCE591D76u,0x6F05E409u,0x4B7C0188u,0x39720A3Du,0x7C927C24u,0x86E3725Fu,0x724D9DB9u,
    0x1AC15BB4u,0xD39EB8FCu,0xED545578u,0x08FCA5B5u,0xD83D7CD3u,0x4DAD0FC4u,0x1E50EF5Eu,0xB161E6F8u,
    0xA28514D9u,0x6C51133Cu,0x6FD5C7E7u,0x56E14EC4u,0x362ABFCEu,0xDDC6C837u,0xD79A3234u,0x92638212u,
    0x670EFA8Eu,0x406000E0u,0x3A39CE37u,0xD3FAF5CFu,0xABC27737u,0x5AC52D1Bu,0x5CB0679Eu,0x4FA33742u,
    0xD3822740u,0x99BC9BBEu,0xD5118E9Du,0xBF0F7315u,0xD62D1C7Eu,0xC700C47Bu,0xB78C1B6Bu,0x21A19045u,
    0xB26EB1BEu,0x6A366EB4u,0x5748AB2Fu,0xBC946E79u,0xC6A376D2u,0x6549C2C8u,0x530FF8EEu,0x468DDE7Du,
    0xD5730A1Du,0x4CD04DC6u,0x2939BBDBu,0xA9BA4650u,0xAC9526E8u,0xBE5EE304u,0xA1FAD5F0u,0x6A2D519Au,
    0x63EF8CE2u,0x9A86EE22u,0xC089C2B8u,0x43242EF6u,0xA51E03AAu,0x9CF2D0A4u,0x83C061BAu,0x9BE96A4Du,
    0x8FE51550u,0xBA645BD6u,0x2826A2F9u,0xA73A3AE1u,0x4BA99586u,0xEF5562E9u,0xC72FEFD3u,0xF752F7DAu,
    0x3F046F69u,0x77FA0A59u,0x80E4A915u,0x87B08601u,0x9B09E6ADu,0x3B3EE593u,0xE990FD5Au,0x9E34D797u,
    0x2CF0B7D9u,0x022B8B51u,0x96D5AC3Au,0x017DA67Du,0xD1CF3ED6u,0x7C7D2D28u,0x1F9F25CFu,0xADF2B89Bu,
    0x5AD6B472u,0x5A88F54Cu,0xE029AC71u,0xE019A5E6u,0x47B0ACFDu,0xED93FA9Bu,0xE8D3C48Du,0x283B57CCu,
    0xF8D56629u,0x79132E28u,0x785F0191u,0xED756055u,0xF7960E44u,0xE3D35E8Cu,0x15056DD4u,0x88F46DBAu,
    0x03A16125u,0x0564F0BDu,0xC3EB9E15u,0x3C9057A2u,0x97271AECu,0xA93A072Au,0x1B3F6D9Bu,0x1E6321F5u,
    0xF59C66FBu,0x26DCF319u,0x7533D928u,0xB155FDF5u,0x03563482u,0x8ABA3CBBu,0x28517711u,0xC20AD9F8u,
    0xABCC5167u,0xCCAD925Fu,0x4DE81751u,0x3830DC8Eu,0x379D5862u,0x9320F991u,0xEA7A90C2u,0xFB3E7BCEu,
    0x5121CE64u,0x774FBE32u,0xA8B6E37Eu,0xC3293D46u,0x48DE5369u,0x6413E680u,0xA2AE0810u,0xDD6DB224u,
    0x69852DFDu,0x09072166u,0xB39A460Au,0x6445C0DDu,0x586CDECFu,0x1C20C8AEu,0x5BBEF7DDu,0x1B588D40u,
    0xCCD2017Fu,0x6BB4E3BBu,0xDDA26A7Eu,0x3A59FF45u,0x3E350A44u,0xBCB4CDD5u,0x72EACEA8u,0xFA6484BBu,
    0x8D6612AEu,0xBF3C6F47u,0xD29BE463u,0x542F5D9Eu,0xAEC2771Bu,0xF64E6370u,0x740E0D8Du,0xE75B1357u,
    0xF8721671u,0xAF537D5Du,0x4040CB08u,0x4EB4E2CCu,0x34D2466Au,0x0115AF84u,0xE1B00428u,0x95983A1Du,
    0x06B89FB4u,0xCE6EA048u,0x6F3F3B82u,0x3520AB82u,0x011A1D4Bu,0x277227F8u,0x611560B1u,0xE7933FDCu,
    0xBB3A792Bu,0x344525BDu,0xA08839E1u,0x51CE794Bu,0x2F32C9B7u,0xA01FBAC9u,0xE01CC87Eu,0xBCC7D1F6u,
    0xCF0111C3u,0xA1E8AAC7u,0x1A908749u,0xD44FBD9Au,0xD0DADECBu,0xD50ADA38u,0x0339C32Au,0xC6913667u,
    0x8DF9317Cu,0xE0B12B4Fu,0xF79E59B7u,0x43F5BB3Au,0xF2D519FFu,0x27D9459Cu,0xBF97222Cu,0x15E6FC2Au,
    0x0F91FC71u,0x9B941525u,0xFAE59361u,0xCEB69CEBu,0xC2A86459u,0x12BAA8D1u,0xB6C1075Eu,0xE3056A0Cu,
    0x10D25065u,0xCB03A442u,0xE0EC6E0Eu,0x1698DB3Bu,0x4C98A0BEu,0x3278E964u,0x9F1F9532u,0xE0D392DFu,
    0xD3A0342Bu,0x8971F21Eu,0x1B0A7441u,0x4BA3348Cu,0xC5BE7120u,0xC37632D8u,0xDF359F8Du,0x9B992F2Eu,
    0xE60B6F47u,0x0FE3F11Du,0xE54CDA54u,0x1EDAD891u,0xCE6279CFu,0xCD3E7E6Fu,0x1618B166u,0xFD2C1D05u,
    0x848FD2C5u,0xF6FB2299u,0xF523F357u,0xA6327623u,0x93A83531u,0x56CCCD02u,0xACF08162u,0x5A75EBB5u,
    0x6E163697u,0x88D273CCu,0xDE966292u,0x81B949D0u,0x4C50901Bu,0x71C65614u,0xE6C6C7BDu,0x327A140Au,
    0x45E1D006u,0xC3F27B9Au,0xC9AA53FDu,0x62A80F00u,0xBB25BFE2u,0x35BDD2F6u,0x71126905u,0xB2040222u,
    0xB6CBCF7Cu,0xCD769C2Bu,0x53113EC0u,0x1640E3D3u,0x38ABBD60u,0x2547ADF0u,0xBA38209Cu,0xF746CE76u,
    0x77AFA1C5u,0x20756060u,0x85CBFE4Eu,0x8AE88DD8u,0x7AAAF9B0u,0x4CF9AA7Eu,0x1948C25Cu,0x02FB8A8Cu,
    0x01C36AE4u,0xD6EBE1F9u,0x90D4F869u,0xA65CDEA0u,0x3F09252Du,0xC208E69Fu,0xB74E6132u,0xCE77E25Bu,
    0x578FDFE3u,0x3AC372E6u
};
constexpr uint8_t save_keys[] = {0x28,0x53,0x48,0x5b,0x40,0x32,0x3e,0x72,0x36,0x32,0x25,0x35,0x2b,0x51,0x4b,0x70,0x79,0x7c,0x67,0x36,0x78,0x4d,0x3b,0x36,0x58,0x25,0x2f,0x70,0x5e,0x4c,0x2f,0x3a,0x7d,0x2d,0x35,0x51,0x6f,0x41,0x2b,0x4b,0x38,0x3a,0x46,0x2a,0x4d,0x21,0x7e,0x73,0x62,0x28,0x57,0x4b,0x3c,0x45,0x25,0x36,0x73,0x57,0x5f,0x75,0x6e,0x30,0x61,0x5b,0x37,0x47,0x6d,0x36,0x2c,0x28,0x29,0x6b,0x48,0x6f,0x58,0x59,0x2b,0x79,0x49,0x2f,0x73,0x3b,0x42,0x61};
uint32_t save_le32(const uint8_t *p) { return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24; }
void save_put32(uint8_t *p,uint32_t v) { for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i)); }
struct SaveBlowfish {
    std::array<uint32_t,1042> t{};
    uint32_t f(uint32_t x) const { return ((t[18+(x>>24)]+t[274+((x>>16)&255)])^t[530+((x>>8)&255)])+t[786+(x&255)]; }
    void crypt(uint32_t &l,uint32_t &r,bool decrypt) const {
        for(int i=0;i<16;++i) { l^=t[decrypt ? 17-i : i];r^=f(l);std::swap(l,r); }
        std::swap(l,r);r^=t[decrypt ? 1 : 16];l^=t[decrypt ? 0 : 17];
    }
    SaveBlowfish() {
        std::copy(std::begin(save_bf_initial),std::end(save_bf_initial),t.begin());
        size_t k=0;
        for(size_t i=0;i<18;++i) { uint32_t v=0;for(int j=0;j<4;++j) {v=(v<<8)|save_keys[k];k=(k+1)%20;}t[i]^=v; }
        uint32_t l=0,r=0;
        for(size_t i=0;i<t.size();i+=2) {crypt(l,r,false);t[i]=l;t[i+1]=r;}
    }
};
std::array<uint8_t,20> save_sha1(const uint8_t *data,size_t size) {
    uint32_t h[5]={0x67452301,0xEFCDAB89,0x98BADCFE,0x10325476,0xC3D2E1F0};
    const size_t padded=(size+9+63)&~size_t(63);
    for(size_t at=0;at<padded;at+=64) {
        uint32_t w[80]{};
        for(size_t j=0;j<64;++j) {
            const size_t pos=at+j;
            const uint8_t b=pos<size ? data[pos] : pos==size ? 0x80 : pos>=padded-8 ? uint8_t((uint64_t(size)*8)>>(8*(padded-1-pos))) : 0;
            w[j/4]|=uint32_t(b)<<(24-8*(j%4));
        }
        for(int j=16;j<80;++j) w[j]=std::rotl(w[j-3]^w[j-8]^w[j-14]^w[j-16],1);
        uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
        for(int j=0;j<80;++j) {
            const uint32_t f=j<20 ? (b&c)|(~b&d) : j<40 ? b^c^d : j<60 ? (b&c)|(b&d)|(c&d) : b^c^d;
            const uint32_t k=j<20 ? 0x5A827999 : j<40 ? 0x6ED9EBA1 : j<60 ? 0x8F1BBCDC : 0xCA62C1D6;
            const uint32_t temp=std::rotl(a,5)+f+e+k+w[j];e=d;d=c;c=std::rotl(b,30);b=a;a=temp;
        }
        h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;
    }
    std::array<uint8_t,20> out{};
    for(size_t j=0;j<20;++j)out[j]=uint8_t(h[j/4]>>(24-8*(j%4)));
    return out;
}
std::array<uint8_t,20> save_hmac(const uint8_t *data,size_t size) {
    std::vector<uint8_t> inner(size+64);
    for(size_t i=0;i<64;++i)inner[i]=save_keys[20+i]^0x36;
    std::copy_n(data,size,inner.data()+64);
    const auto digest=save_sha1(inner.data(),inner.size());
    std::array<uint8_t,84> outer{};
    for(size_t i=0;i<64;++i)outer[i]=save_keys[20+i]^0x5c;
    std::copy(digest.begin(),digest.end(),outer.begin()+64);
    return save_sha1(outer.data(),outer.size());
}
uint32_t save_crc(const uint8_t *p,size_t n) {
    uint32_t crc=~0u;
    for(size_t i=0;i<n;++i) {crc^=p[i];for(int b=0;b<8;++b)crc=(crc>>1)^(0xEDB88320u&uint32_t(-int32_t(crc&1)));}
    return ~crc;
}
}
bool u2_native_ReadSaveRestoreProperty(const uint8_t *plain,size_t size,uint32_t *out) {
    if(!out || !plain || size<0x58C+0x414 || size>4*1024*1024 || save_le32(plain)!=0xEA82) return false;
    const auto *b=plain+0x58C;const uint32_t n=save_le32(b+4),count=save_le32(b+12);
    if(n<0x414 || n>size-0x58C || save_le32(b+8)!=18 || count>(n-0x414)/8 || save_crc(b+4,n-4)!=save_le32(b)) return false;
    bool found=false;uint32_t value=0;
    for(size_t i=0;i<count;++i) if(save_le32(b+0x414+i*8)==0xE498E69A) {
        if(found) return false;
        found=true;value=save_le32(b+0x418+i*8);
    }
    if(!found) return false;
    *out=value;return true;
}
bool u2_native_DecodeSaveRestoreProperty(const uint8_t *data,size_t size,uint32_t *out) {
    if(!out || !data || size<32 || size>4*1024*1024 || save_le32(data)!=0xEA82) return false;
    // D18279 supplies the declared crypt region, stored in the final LE32,
    // rather than the total file length. The remaining footer is not ciphertext.
    const size_t encrypted=save_le32(data+size-4);
    if(encrypted<24 || (encrypted&7) || encrypted>0x39FFF || encrypted>size-16 || save_le32(data+8)!=9) return false;
    try {
        std::vector<uint8_t> plain(data,data+12+encrypted);
        static const SaveBlowfish bf;
        for(size_t at=12;at<plain.size();at+=8) {
            uint32_t l=save_le32(plain.data()+at),r=save_le32(plain.data()+at+4);
            bf.crypt(l,r,true);save_put32(plain.data()+at,l);save_put32(plain.data()+at+4,r);
        }
        const auto mac=save_hmac(plain.data()+12,encrypted-20);
        unsigned diff=0;for(size_t i=0;i<20;++i)diff|=mac[i]^plain[12+encrypted-20+i];
        if(diff) return false;
        return u2_native_ReadSaveRestoreProperty(plain.data(),plain.size()-20,out);
    } catch(const std::bad_alloc &) {return false;}
}

namespace {
struct TaskReadFailure {};
struct TaskReader {
    const uint8_t *data;size_t size;
    mutable size_t edge_budget{16384};
    void range(uint64_t p,size_t n) const { if(p>size || n>size-p) throw TaskReadFailure{}; }
    uint32_t u32(size_t p) const {range(p,4);return save_le32(data+p);}
    size_t ptr(size_t p,size_t n) const {
        range(p,8);const uint64_t v=le(data+p,8);
        if(!v || (v&3)) throw TaskReadFailure{};
        range(v,n);return size_t(v);
    }
    std::vector<std::pair<uint32_t,size_t>> map(size_t at) const {
        const uint32_t n=u32(at);if(n>4096) throw TaskReadFailure{};
        std::vector<std::pair<uint32_t,size_t>> out;
        if(!n) return out;
        const size_t entries=ptr(at+8,size_t(n)*16);
        for(size_t i=0;i<n;++i) {
            const size_t e=entries+i*16;const uint32_t id=u32(e);
            if(i && id<=out.back().first) throw TaskReadFailure{};
            out.emplace_back(id,ptr(e+8,0x40));
        }
        return out;
    }
    std::map<uint32_t,std::vector<uint32_t>> reverse_edges(size_t at) const {
        const uint32_t n=u32(at);if(n>edge_budget) throw TaskReadFailure{};
        edge_budget-=n;
        std::map<uint32_t,std::vector<uint32_t>> out;
        if(!n) return out;
        const size_t entries=ptr(at+8,size_t(n)*8);
        for(size_t i=0;i<n;++i)out[u32(entries+i*8+4)].push_back(u32(entries+i*8));
        return out;
    }
};
}
bool u2_native_ResolveSaveChapter(U2NativeSavedataStatus *out,uint32_t key,
    const uint8_t *tasks,size_t tasks_size,const uint8_t *common,size_t common_size) {
    if(!out || !tasks || tasks_size<0x40 || tasks_size>4*1024*1024) return false;
    try {
        TaskReader r{tasks,tasks_size};
        if(r.u32(0)!=0x44433030 || r.u32(4)!=1) return false;
        const size_t end=r.ptr(8,0);r.size=end;
        const uint32_t exports=r.u32(0x24);if(exports>4096) return false;
        r.range(0x28,size_t(exports)*16);
        size_t graph=0;
        for(size_t i=0;i<exports;++i)if(r.u32(0x28+i*16)==0x6E51B48F) {
            if(graph) return false;
            graph=r.ptr(0x30+i*16,16);
        }
        if(!graph) return false;
        const auto roots=r.map(r.ptr(graph,16));
        const auto root_edges=r.reverse_edges(r.ptr(graph+8,16));
        struct Root {size_t at;std::map<uint32_t,size_t> nodes;std::map<uint32_t,std::vector<uint32_t>> edges;};
        std::map<uint32_t,Root> all;
        uint32_t restore_root=0,restore_local=0;bool found=false;size_t budget=4096;
        for(const auto &[id,at]:roots) {
            if(r.u32(at+8)!=id) return false;
            Root root{at,{},r.reverse_edges(r.ptr(at+0x38,16))};
            for(const auto &[local,node]:r.map(r.ptr(at+0x30,16))) {
                if(!budget--) return false;
                r.range(node,0x50);
                if(r.u32(node+8)!=local) return false;
                root.nodes.emplace(local,node);
                if(r.u32(node+0x30)==key) {
                    if(found) return false;
                    found=true;restore_root=id;restore_local=local;
                }
            }
            all.emplace(id,std::move(root));
        }
        if(!found) return false;
        auto visit_local=[&](const Root &root,uint32_t start,bool stop,uint32_t &label,uint32_t &count) {
            std::vector<uint32_t> stack{start};std::map<uint32_t,bool> seen;
            while(!stack.empty()) {
                const uint32_t id=stack.back();stack.pop_back();
                if(seen[id]) continue;
                seen[id]=true;
                const auto node=root.nodes.find(id);
                // Graph entry/exit IDs need not have a subnode record. The ELF
                // callback returns false for these and traversal still follows edges.
                if(node!=root.nodes.end() && (r.u32(node->second+0x48)&0x40)) {
                    ++count;if(stop) {label=r.u32(node->second+0x18);return;}
                }
                const auto edges=root.edges.find(id);
                if(edges!=root.edges.end()) for(auto i=edges->second.rbegin();i!=edges->second.rend();++i)stack.push_back(*i);
            }
        };
        uint32_t label=0,ignored=0,count=0;
        visit_local(all.at(restore_root),restore_local,true,label,ignored);
        if(!label) return false;
        std::vector<uint32_t> stack{restore_root};std::map<uint32_t,bool> seen;
        while(!stack.empty()) {
            const uint32_t id=stack.back();stack.pop_back();
            if(seen[id]) continue;
            seen[id]=true;
            const auto root=all.find(id);
            if(root!=all.end()) visit_local(root->second,id==restore_root ? restore_local : 0xB02F292D,false,ignored,count);
            const auto e=root_edges.find(id);
            if(e!=root_edges.end())for(auto i=e->second.rbegin();i!=e->second.rend();++i)stack.push_back(*i);
        }
        if(count==0 || count>32) return false;
        std::map<uint32_t,std::string> strings;
        if(!u2_native_ReadLocalizationTable(&strings,common,common_size)) return false;
        const auto text=strings.find(label);if(text==strings.end() || text->second.empty()) return false;
        auto result=*out;
        result.has_restore_task=true;result.restore_task_key=key;result.chapter_string_id=label;
        result.chapter_label=text->second;result.chapter_count=count;
        result.title_drawable_type=0x29+count;result.chapter_atlas_index=count-1;
        *out=std::move(result);return true;
    } catch(const TaskReadFailure &) {return false;} catch(const std::bad_alloc &) {return false;}
}
std::string U2NativeMenuStateMachine::secondary_control_label(const U2NativeMenuControlPreview &ctrl) const {
    return ctrl.id==0x161522F1 && m_save.has_campaign_save ? m_save.chapter_label : std::string{};
}
bool u2_native_MenuSecondaryLabel(U2NativeMenuSecondaryLabel *out,
    float x,float y,float wp,float hp,float ws,float hs,U2NativeMenuColor inherited) {
    const float values[]={x,y,wp,hp,ws,hs,inherited.r,inherited.g,inherited.b,inherited.a};
    for(float v:values)if(!std::isfinite(v)) return false;
    if(!out || wp<0 || hp<0 || ws<0 || hs<0) return false;
    U2NativeMenuSecondaryLabel result;
    const float xs=x+wp+25,ys=y+(hp-hs)*0.5f,bx=xs-4,bw=ws+8;
    result.text_rect={xs,ys,ws,hs};result.background_rect={bx,ys,bw,hs};
    result.ribbon={{{bx,ys},{bx+bw,ys},{bx+bw+hs/2,ys+hs/2},{bx+bw,ys+hs},{bx,ys+hs},{bx-hs/2,ys+hs/2}}};
    result.shadow=result.ribbon;for(auto &p:result.shadow)p.y+=4;
    for(const auto &p:result.shadow) if(!std::isfinite(p.x) || !std::isfinite(p.y)) return false;
    result.text_color={inherited.r*(120.0f/255),inherited.g*(90.0f/255),inherited.b*(40.0f/255),inherited.a};
    // BBE2: inherited packed alpha multiplied by descriptor 255, then >>8.
    const uint32_t a=uint32_t(std::clamp(inherited.a,0.0f,1.0f)*255.0f);
    const uint32_t fill=(a*255)>>8;
    // BEBE9..BE BFC: exact unsigned division by 255 and byte extraction.
    const uint32_t shadow=uint32_t((uint64_t(fill<<6)*0x80808081u)>>32)>>7;
    result.fill_color={0,0,0,float(fill)/255};
    result.shadow_color={0,0,0,float(shadow)/255};
    *out=result;return true;
}
