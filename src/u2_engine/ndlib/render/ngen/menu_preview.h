#pragma once
#include <cstddef>
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "font_preview.h"

struct U2NativeMenuControlPreview {
    uint32_t id{0}, type{0}, subtype{0}, string_id{0}, datasource_type{0}, datasource_index{0};
    std::string name, string_name, label;
    uint32_t target_page_id{0};
    std::string target_page_name;
    // Runtime drawable flags, when known; not inferred from menu.bin type/name.
    uint32_t drawable_flags{0};
    // menu.bin +0x58 / +0x60; signed column < 0 flushes a group.
    int32_t column{0}, separator_height{0};
    bool is_selectable() const {
        return (type == 2 || type == 3 || type == 5 || type == 6) && !is_spacer() && !label.empty();
    }
    bool is_adjustable() const { return type == 3 || type == 5 || type == 6; }
    bool is_spacer() const {
        return id == 0 && type == 1 && subtype == 0 && string_id == 0 &&
               datasource_type == 0 && datasource_index == 0;
    }
};
struct U2NativeMenuPagePreview {
    uint32_t id{0}, title_string_id{0};
    uint32_t subtitle_string_id{0}, page_flags{0};
    int32_t layout_x{0}, layout_y{0};
    // Retain the legacy fields above: +0x40 is column spacing, +0x44 a datasource.
    // ELF 0x005A26AC defaults to 100 for an absent page record. The preview also
    // uses this fallback for non-positive spacing, as a host convention.
    float column_spacing() const { return layout_x > 0 ? float(layout_x) : 100.0f; }
    uint32_t title_datasource_type() const { return uint32_t(layout_y); }
    uint32_t title_datasource_arg{0}; // menu.bin +0x48
    std::string name, title_string_name, title;
    std::string subtitle_string_name, subtitle;
    std::vector<U2NativeMenuControlPreview> controls;
    bool hides_standard_prompts() const { return (page_flags & 0x1u) != 0u; }
    bool shows_title_logo() const { return id == 0x37656388u; }
    bool draws_page_box() const { return !shows_title_logo() && (page_flags & 0x81000u) == 0u; }
};
struct U2NativeMenuRect {
    float x{0}, y{0}, w{0}, h{0};
};
struct U2NativeMenuPageLayout {
    float virtual_width{1280.0f}, virtual_height{720.0f};
    bool show_logo{false}, show_box{false}, has_title{false}, show_prompts{false};
    bool show_edge_vignette{false};
    bool has_title_drawable{false}, show_inner_frames{false}, multi_column{false};
    U2NativeMenuRect title_drawable_rect, chapter_image_rect, chapter_frame_rect;
    // Local UVs of the extracted, vertically corrected chapter cell.
    U2NativeMenuRect chapter_uv_rect{1.0f/256, 1.0f/16, 1.0f-2.0f/256, 1.0f-2.0f/16};
    float title_drawable_angle{0}; // DrawPage applies no additional rotation.
    U2NativeMenuRect left_frame_rect, content_frame_rect, right_frame_rect;
    U2NativeMenuRect logo_rect, page_box_rect, draw_content_rect, title_rect, content_rect, panel_rect, prompts_rect;
    std::vector<U2NativeMenuRect> measured_controls;
    float context_scale{42.0f};
    float row_height{0}, row_step{0}, font_height{0}, selected_font_height{0};
    float shadow_offset{0}, prompts_y{0}, prompts_right_x{0}, copyright_y{0};
    float box_fade_top{24.0f}, box_fade_bottom{40.0f}, box_alpha{0.65f};
    float title_scale{1.25f}, copyright_bottom_y{640.0f}, copyright_scale{0.65f}, control_shadow_offset{3.0f};
    size_t visible_rows{0};
    bool needs_scroll{false};
};
// Host-owned font measurements; the caller supplies its drawable context scale.
bool u2_native_ComputeMenuPageLayout(const U2NativeMenuPagePreview &page, U2NativeMenuPageLayout *out,
                                    const U2NativeFontPreview *font = nullptr, float context_scale = 42.0f,
                                    bool has_save_title_drawable = false);
// 0x005BC3F2..0x005BC5A2: overflow threshold AND target width include the one-unit tolerance.
float u2_native_MenuTextFitScale(float measured_width, float available_width);
// 0x005BE33C..0x005BE46D: 20-unit ramps around the duration-unit plateau.
float u2_native_EvalMenuPulseAlpha(float time_sec, float duration = 20.0f);
void u2_native_ScaleMenuText(U2NativeFontText &text, float scale);
struct U2NativePostStartMenuPreview {
    U2NativeMenuPagePreview root_main, profile, new_profile;
    U2NativeMenuPagePreview ingame_options, bonuses, chapters, multimedals;
    std::vector<U2NativeMenuPagePreview> pages;
    std::string select_label, back_label, title_menu_label, play_label, continue_label;
};

// Verified menu.bin and big-endian .common records; host-owned results only.
// Every false return preserves *out. No guest code or guest objects are used.
bool u2_native_ReadLocalizationTable(std::map<uint32_t, std::string> *out,
                                     const uint8_t *data, size_t size);
bool u2_native_ReadPostStartMenuPreview(U2NativePostStartMenuPreview *out,
                                      const uint8_t *menu_bin, size_t menu_size,
                                      const uint8_t *common_bin, size_t common_size);
bool u2_native_LoadPostStartMenuPreview(U2NativePostStartMenuPreview *out);

struct U2NativeSavedataStatus {
    bool has_profile{false};
    bool has_campaign_save{false};
    uint32_t profile_slot_sum{0};
    uint32_t campaign_slot_sum{0};
    bool has_restore_task{false};
    uint32_t restore_task_key{0}, chapter_string_id{0}, chapter_count{0};
    uint32_t title_drawable_type{0}, chapter_atlas_index{0};
    std::string chapter_label;
};
// Atomic bounded host decoding. Plaintext includes the original 12-byte header.
bool u2_native_ReadSaveRestoreProperty(const uint8_t *plain, size_t size, uint32_t *out);
bool u2_native_DecodeSaveRestoreProperty(const uint8_t *data, size_t size, uint32_t *out);
bool u2_native_ResolveSaveChapter(U2NativeSavedataStatus *out, uint32_t key,
    const uint8_t *tasks, size_t tasks_size, const uint8_t *common, size_t common_size);
// Invalid buffers preserve out_sum; valid inactive slots report a zero sum.
bool u2_native_HasActiveSavedataSlot(const uint8_t *data, size_t size, uint32_t *out_sum = nullptr);
bool u2_native_DetectSavedataStatus(U2NativeSavedataStatus *out);

enum class U2NativeMenuTransitionState : uint32_t { Idle = 0, Push = 7, Pop = 8, Reset = 12 };
enum class U2NativeMenuActionKind : uint32_t {
    None = 0, TransitionPush, TransitionPop, TransitionReset,
    DeferredNewGame, DeferredLoadGame, DeferredContinueOrPlay, DeferredGameplayOptions,
    PauseRestartCheckpoint, PauseQuitToMenu,
};
struct U2NativeMenuStackEntry {
    const U2NativeMenuPagePreview *page{nullptr};
    uint32_t page_id{0};
    size_t cursor{0};
};
struct U2NativeMenuTransitionResult {
    bool handled{false};
    U2NativeMenuActionKind action{U2NativeMenuActionKind::None};
    uint32_t from_page_id{0};
    uint32_t to_page_id{0};
    std::string status_note;
    std::string target_level;
};
// MenuStyle ease modes from out/big2/eboot.elf (0x005C3C00).
enum class U2NativeMenuEaseMode : uint32_t {
    Cosine = 0,
    QuadIn = 1,
    QuadOut = 2,
    Linear = 3,
    Smoothstep = 4,
    Scaled02 = 5,
};
struct U2NativeMenuColor {
    float r{1.0f}, g{1.0f}, b{1.0f}, a{1.0f};
};
struct U2NativeMenuPromptStyle {
    float font_height{}, shadow_offset{2.0f}, spacing{50.0f};
    U2NativeMenuColor color{};
};
U2NativeMenuPromptStyle u2_native_MenuPromptStyle(float context_scale, U2NativeMenuColor context_color);
inline constexpr float kU2NativeMenuTransitionDurationSec = 0.2f; // 0x00E61FA0
inline constexpr U2NativeMenuColor u2_native_MenuDefaultUnselectedColor() {
    // 0x00E33210: RGBA(96, 112, 96, 176)
    return {96.0f / 255.0f, 112.0f / 255.0f, 96.0f / 255.0f, 176.0f / 255.0f};
}
inline constexpr U2NativeMenuColor u2_native_MenuDefaultSelectedColor() {
    // 0x00E33220: RGBA(128, 144, 128, 224)
    return {128.0f / 255.0f, 144.0f / 255.0f, 128.0f / 255.0f, 224.0f / 255.0f};
}
// 0x0057AD30: MenuControl::GetUnselectedStyle -> GetTextStyleById(0x0CFEEAFC, 1.0f), shadow 0.0f.
U2NativeMenuColor u2_native_MenuStyleUnselectedColor();
// 0x0057ACB0: MenuControl::GetSelectedStyle -> GetTextStyleById(0x6DA14938, 1.0f), shadow 3.0f.
inline constexpr U2NativeMenuColor u2_native_MenuStyleSelectedColor() {
    return {1.0f, 1.0f, 1.0f, 1.0f};
}
// 0x0057C277: MenuLabelControl default style -> GetTextStyleById(0xA1BEC40A, 1.0f).
U2NativeMenuColor u2_native_MenuStyleHeaderColor();
struct U2NativeMenuLabelStyle {
    float scale{0.9f}, shadow_offset{3.0f};
    U2NativeMenuColor color{};
};
// 0x0057C150..0x0057C2B7: MenuLabelControl::GetStyle by subtype flags.
U2NativeMenuLabelStyle u2_native_MenuLabelControlStyle(uint32_t subtype);
struct U2NativeMenuPageTitleStyle {
    float scale{1.25f}, shadow_offset{0.0f};
    U2NativeMenuColor color{};
};
// 0x005A48AF..0x005A4DC8: MenuPage::DrawContent page title style (0x63DF88E4 for 0x2000, else 0x8736FC45).
U2NativeMenuPageTitleStyle u2_native_MenuPageTitleStyle(uint32_t page_flags);
struct U2NativeMenuTextShadow {
    bool visible{false};
    float dx{0.0f}, dy{0.0f};
    U2NativeMenuColor color{0.0f, 0.0f, 0.0f, 0.0f};
};
// 0x005B580E..0x005B585E: vertical text shadow (dx = 0, dy = int(d + 0.5f), alpha <= 50% with dark_mul).
U2NativeMenuTextShadow u2_native_EvalMenuTextShadow(U2NativeMenuColor text_color, float shadow_offset);
// 0x005C3A4B: scalar MenuStyle interpolation (e.g. shadow_offset 0.0f -> 3.0f).
float u2_native_InterpolateMenuScalar(float unselected, float selected, float t, U2NativeMenuEaseMode mode);
struct U2NativeMenuRowLayout {
    size_t control_index{};
    U2NativeMenuRect row_rect{}, label_rect{}, value_rect{};
    U2NativeMenuColor color{};
    float font_height{}, shadow_offset{};
    int label_align{0};
    bool is_header{false};
    bool selectable{false};
    bool selected{false};
    bool has_value{false};
};
bool u2_native_ComputeMenuPageRows(const U2NativeMenuPagePreview &page,
                                   const U2NativeMenuPageLayout &layout,
                                   size_t cursor,
                                   std::vector<U2NativeMenuRowLayout> *out);
// Evaluate MenuStyle easing curve (0x005C3C00) for t in [0, 1].
float u2_native_EvalMenuEase(U2NativeMenuEaseMode mode, float t);
// Apply GetTextStyleById (0x00579EC0) saturation/gamma curve to RGB.
U2NativeMenuColor u2_native_ApplyTextStyleColorTransform(U2NativeMenuColor color);
// Float GetTextStyleById (0x00579EC0), including constructor RGB overrides.
bool u2_native_MenuDrawBoxStyleColor(uint32_t style_id, float input_alpha, U2NativeMenuColor *out);
struct U2NativeMenuFillBand {
    U2NativeMenuRect rect;
    U2NativeMenuColor left, right;
};
std::array<U2NativeMenuFillBand, 3> u2_native_MenuWarmFill(U2NativeMenuRect box,
    U2NativeMenuRect content, float alpha);
// Kind 0x16 uses packed GetTextStyleById (0x0057A090), with integer alpha multiplication.
U2NativeMenuColor u2_native_MenuInnerFrameColor(float context_alpha);
struct U2NativeMenuFrameVertex { float x{}, y{}; };
using U2NativeMenuFrameQuad = std::array<U2NativeMenuFrameVertex, 4>;
// 0x005B6465 / 0x005B5DE0: 12-point path, 5-unit corner stops, centered 10-unit stroke.
std::array<U2NativeMenuFrameQuad, 12> u2_native_MenuInnerFrameQuads(U2NativeMenuRect rect);
struct U2NativeMenuDrawVertex {
    float x{0}, y{0}, u{0}, v{0};
    U2NativeMenuColor color{};
};
struct U2NativeMenuDrawBoxQuad {
    uint32_t family{0};   // 1..13 in exact ELF 0x005B8710..0x005BB800 submission order
    uint32_t selector{0}; // 1=menu-edge, 3=paper-grime, 10=untextured, 13=paint-strip-thin
    std::array<U2NativeMenuDrawVertex, 4> vertices{}; // CW perimeter: [0]=TL, [1]=TR, [2]=BR, [3]=BL
};
// Builds all 13 DrawBox families (0x005B8710..0x005BB800) with horizontal
// trapezoid envelope clipping (0x005B7140) on families 1..11,13 and extruded
// paint-strip-thin UVs (0x005C03A0 / 0x005B5DE0) on family 12.
bool u2_native_BuildMenuDrawBoxQuads(const U2NativeMenuPageLayout &layout,
                                     float page_fade,
                                     float anim_phase,
                                     std::vector<U2NativeMenuDrawBoxQuad> *out,
                                     bool alt_exterior_fade = false);
struct U2NativeMenuSecondaryLabel {
    U2NativeMenuRect text_rect, background_rect;
    std::array<U2NativeMenuFrameVertex,6> ribbon, shadow;
    float scale{0.7f};
    U2NativeMenuColor text_color, fill_color, shadow_color;
};
bool u2_native_MenuSecondaryLabel(U2NativeMenuSecondaryLabel *out,
    float primary_x, float primary_y, float primary_w, float primary_h,
    float secondary_w, float secondary_h, U2NativeMenuColor inherited);
// Interpolate two MenuStyle colors using the given ease mode and progress t.
U2NativeMenuColor u2_native_InterpolateMenuColor(U2NativeMenuColor unselected, U2NativeMenuColor selected,
                                                 float t, U2NativeMenuEaseMode mode);
// menu must outlive this host state machine and remain at the same address.
class U2NativeMenuStateMachine {
public:
    bool init(const U2NativePostStartMenuPreview *menu, const U2NativeSavedataStatus &save);
    const U2NativeMenuPagePreview *find_page(uint32_t page_id) const;
    const U2NativeMenuPagePreview *current_page() const;
    size_t stack_depth() const { return m_stack.size(); }
    bool can_go_back() const { return m_stack.size() > 1; }
    const std::vector<U2NativeMenuStackEntry> &stack() const { return m_stack; }
    size_t current_cursor() const { return m_stack.empty() ? 0 : m_stack.back().cursor; }
    U2NativeMenuTransitionState transition_state() const { return m_transition_state; }
    const U2NativeSavedataStatus &savedata_status() const { return m_save; }
    const std::string &last_status_note() const { return m_last_status_note; }
    const std::string &status_message() const { return m_last_status_note; }
    std::string secondary_control_label(const U2NativeMenuControlPreview &ctrl) const;
    std::string display_control_label(const U2NativeMenuControlPreview &ctrl) const;
    std::string format_control_value(const U2NativeMenuControlPreview &ctrl) const;
    int control_value(const U2NativeMenuControlPreview &ctrl) const;
    bool adjust_control(int delta);
    bool set_cursor(size_t index);
    bool move_cursor(int delta);
    // Host navigation policy: nearest row in the other column of the same group.
    bool move_cursor_column(int horizontal_delta);
    // Advance page fade and per-control focus interpolation by dt_sec.
    void tick(float dt_sec);
    void snap_animations();
    float page_fade() const { return m_page_fade; }
    float root_pulse_alpha() const { return u2_native_EvalMenuPulseAlpha(m_pulse_time_sec); }
    float control_focus(size_t index) const;
    const U2NativeMenuControlPreview *selected_control() const;
    U2NativeMenuTransitionResult transition_to_page(uint32_t target_page_id, bool reset_stack);
    U2NativeMenuTransitionResult enter_pause_menu();
    bool is_pause_menu() const;
    const std::string &selected_difficulty() const { return m_selected_difficulty; }
    U2NativeMenuTransitionResult press_select();
    U2NativeMenuTransitionResult press_back();
    U2NativeMenuTransitionResult reset_to_root();
private:
    void reset_page_animation(bool snap_focus);
    const U2NativePostStartMenuPreview *m_menu{nullptr};
    U2NativeSavedataStatus m_save;
    std::vector<U2NativeMenuStackEntry> m_stack;
    U2NativeMenuTransitionState m_transition_state{U2NativeMenuTransitionState::Idle};
    std::string m_last_status_note;
    std::string m_selected_difficulty{"Normal"};
    float m_page_fade{1.0f};
    float m_pulse_time_sec{0.0f};
    std::vector<float> m_control_focus;
    std::map<uint64_t, int> m_control_values;
};
