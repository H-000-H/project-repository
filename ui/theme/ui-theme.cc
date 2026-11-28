/**
 * @file ui-theme.cc
 * @author H-000-H
 * @brief LVGL 现代卡片主题引擎实现 (将第一方设计令牌映射到 LVGL 样式与控件)
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "ui-theme.hh"
#include <new>

namespace
{
alignas(ui::Theme) unsigned char g_theme_storage[sizeof(ui::Theme)];
ui::Theme* g_theme = nullptr;

/* C++23 下不同枚举按位或会触发 -Wdeprecated-enum-enum-conversion, 统一显式组合 */
constexpr lv_style_selector_t sel(lv_part_t part) noexcept
{
    return static_cast<lv_style_selector_t>(part);
}

constexpr lv_style_selector_t sel(lv_state_t state) noexcept
{
    return static_cast<lv_style_selector_t>(state);
}

constexpr lv_style_selector_t sel(lv_part_t part, lv_state_t state) noexcept
{
    return static_cast<lv_style_selector_t>(part) | static_cast<lv_style_selector_t>(state);
}

constexpr lv_style_selector_t sel(lv_part_t part, lv_state_t s1, lv_state_t s2) noexcept
{
    return static_cast<lv_style_selector_t>(part) | static_cast<lv_style_selector_t>(s1)
           | static_cast<lv_style_selector_t>(s2);
}

constexpr lv_style_selector_t sel(lv_state_t s1, lv_state_t s2) noexcept
{
    return static_cast<lv_style_selector_t>(s1) | static_cast<lv_style_selector_t>(s2);
}

inline lv_color_t hex(std::uint32_t rgb) noexcept
{
    return lv_color_hex(rgb);
}

constexpr std::int32_t to_lv_radius(std::int32_t radius_token) noexcept
{
    return (radius_token == ui::kRadiusFull) ? LV_RADIUS_CIRCLE : radius_token;
}

constexpr lv_opa_t to_lv_opa(std::uint8_t opa_token) noexcept
{
    return static_cast<lv_opa_t>(opa_token);
}

inline std::uint32_t mix_hex(std::uint32_t fg, std::uint32_t bg, lv_opa_t ratio) noexcept
{
    const lv_color_t mixed = lv_color_mix(lv_color_hex(fg), lv_color_hex(bg), ratio);
    return lv_color_to_u32(mixed) & 0x00FFFFFFU;
}

static const lv_style_prop_t kTransProps[] = {
    LV_STYLE_BG_OPA,
    LV_STYLE_BG_COLOR,
    LV_STYLE_BORDER_COLOR,
    LV_STYLE_TEXT_COLOR,
    LV_STYLE_TRANSFORM_WIDTH,
    LV_STYLE_TRANSFORM_HEIGHT,
    LV_STYLE_RECOLOR_OPA,
    LV_STYLE_RECOLOR,
    LV_STYLE_PROP_INV,
};
} // namespace

namespace ui
{
/* ---------------------------------------------------------------------------------------------------------------------------- */
Theme::Theme(const Config& config)
    : disp_((config.display != nullptr) ? config.display : lv_display_get_default()),
      style_(config.style),
      mode_(config.mode),
      accent_override_(config.accent_override & 0x00FFFFFFU),
      shadow_enabled_(config.enable_shadow),
      anim_enabled_(config.enable_anim),
      font_small_((config.font_small != nullptr) ? config.font_small : LV_FONT_DEFAULT),
      font_normal_((config.font_normal != nullptr) ? config.font_normal : LV_FONT_DEFAULT),
      font_large_((config.font_large != nullptr) ? config.font_large : LV_FONT_DEFAULT)
{
    g_theme = this;

    if(disp_ == nullptr)
        return;

    prev_theme_ = lv_display_get_theme(disp_);
    theme_      = lv_theme_create();
    if(theme_ == nullptr)
        return;

    resolve_palette();
    refresh_metrics();

    sync_lv_theme_metadata();
    rebuild_styles();

    lv_display_set_theme(disp_, theme_);
    lv_display_add_event_cb(disp_, &Theme::resolution_changed_cb, LV_EVENT_RESOLUTION_CHANGED, this);

    if(config.apply_existing)
    {
        lv_obj_t* scr = lv_display_get_screen_active(disp_);
        if(scr != nullptr)
            reapply_recursive(scr);
    }
}

Theme::~Theme()
{
    if(disp_ != nullptr)
    {
        lv_display_remove_event_cb_with_user_data(disp_, &Theme::resolution_changed_cb, this);
        if((theme_ != nullptr) && (lv_display_get_theme(disp_) == theme_))
            lv_display_set_theme(disp_, prev_theme_);
    }

    if(theme_ != nullptr)
    {
        lv_theme_delete(theme_);
        theme_ = nullptr;
    }

    if(styles_inited_)
    {
        auto reset_one = [](lv_style_t& s) { lv_style_reset(&s); };
        reset_one(styles_.scr);
        reset_one(styles_.page);
        reset_one(styles_.card);
        reset_one(styles_.card_elevated);
        reset_one(styles_.nav_bar);
        reset_one(styles_.nav_item);
        reset_one(styles_.nav_item_active);
        reset_one(styles_.section_title);
        reset_one(styles_.title);
        reset_one(styles_.subtitle);
        reset_one(styles_.caption);
        reset_one(styles_.row);
        reset_one(styles_.divider);
        reset_one(styles_.badge);

        reset_one(styles_.scrollbar);
        reset_one(styles_.scrollbar_scrolled);
        reset_one(styles_.pressed);
        reset_one(styles_.disabled);
        reset_one(styles_.focus_ring);
        reset_one(styles_.edited_ring);
        reset_one(styles_.circle);
        reset_one(styles_.no_radius);
        reset_one(styles_.clip_corner);
        reset_one(styles_.pad_zero);
        reset_one(styles_.pad_tiny);
        reset_one(styles_.pad_small);
        reset_one(styles_.pad_normal);
        reset_one(styles_.pad_gap);
        reset_one(styles_.line_space_large);
        reset_one(styles_.text_align_center);
        reset_one(styles_.bg_primary);
        reset_one(styles_.bg_primary_soft);
        reset_one(styles_.bg_surface);
        reset_one(styles_.bg_subtle);
        reset_one(styles_.bg_track);
        reset_one(styles_.trans_normal);
        reset_one(styles_.anim_normal);
        reset_one(styles_.anim_fast);

        reset_one(styles_.btn_base);
        reset_one(styles_.btn_primary);
        reset_one(styles_.btn_tinted);
        reset_one(styles_.btn_secondary);
        reset_one(styles_.btn_destructive);
        reset_one(styles_.btn_plain);
        reset_one(styles_.btn_grow);

        reset_one(styles_.switch_main);
        reset_one(styles_.switch_indic_checked);
        reset_one(styles_.switch_knob);
        reset_one(styles_.slider_main);
        reset_one(styles_.slider_indic);
        reset_one(styles_.slider_knob);
        reset_one(styles_.bar_main);
        reset_one(styles_.bar_indic);

        reset_one(styles_.arc_main);
        reset_one(styles_.arc_indic);
        reset_one(styles_.arc_knob);
        reset_one(styles_.cb_marker);
        reset_one(styles_.cb_marker_checked);
        reset_one(styles_.input_field);
        reset_one(styles_.ta_cursor);
        reset_one(styles_.ta_placeholder);
        reset_one(styles_.dropdown_list);
        reset_one(styles_.roller_main);
        reset_one(styles_.roller_selected);

        reset_one(styles_.tab_bar);
        reset_one(styles_.tab_btn);
        reset_one(styles_.tab_btn_checked);
        reset_one(styles_.list_bg);
        reset_one(styles_.list_text);
        reset_one(styles_.list_btn);
        reset_one(styles_.menu_bg);
        reset_one(styles_.menu_sidebar);
        reset_one(styles_.menu_cont);
        reset_one(styles_.menu_header);
        reset_one(styles_.menu_header_btn);
        reset_one(styles_.menu_section);
        reset_one(styles_.msgbox_card);
        reset_one(styles_.msgbox_backdrop);
        reset_one(styles_.msgbox_header);
        reset_one(styles_.msgbox_footer);
        reset_one(styles_.keyboard_bg);
        reset_one(styles_.keyboard_key);
        reset_one(styles_.keyboard_key_alt);
        reset_one(styles_.table_cell);
        reset_one(styles_.chart_bg);
        reset_one(styles_.chart_series);
        reset_one(styles_.chart_indic);
        reset_one(styles_.calendar_day);
        reset_one(styles_.calendar_header);
        reset_one(styles_.line);
        reset_one(styles_.led);
        reset_one(styles_.scale);
        styles_inited_ = false;
    }

    if(g_theme == this)
        g_theme = nullptr;
}

Theme* Theme::create(const Config& config) noexcept
{
    if(g_theme == nullptr)
        g_theme = new (g_theme_storage) Theme(config);
    return g_theme;
}

Theme* Theme::get() noexcept
{
    return g_theme;
}

void Theme::destroy() noexcept
{
    if((g_theme != nullptr) && (static_cast<void*>(g_theme) == static_cast<void*>(g_theme_storage)))
        g_theme->~Theme();
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void Theme::set_style(ThemeStyle style)
{
    if(style_ == style)
        return;
    style_ = style;
    if(!is_ready())
        return;

    resolve_palette();
    refresh_metrics();
    sync_lv_theme_metadata();
    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::set_mode(ThemeMode mode)
{
    if(mode_ == mode)
        return;
    mode_ = mode;
    if(!is_ready())
        return;

    resolve_palette();
    sync_lv_theme_metadata();
    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::toggle_mode()
{
    set_mode(is_dark() ? ThemeMode::Light : ThemeMode::Dark);
}

void Theme::set_accent(std::uint32_t rgb_hex)
{
    const std::uint32_t masked = rgb_hex & 0x00FFFFFFU;
    if(accent_override_ == masked)
        return;
    accent_override_ = masked;
    if(!is_ready())
        return;

    resolve_palette();
    sync_lv_theme_metadata();
    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::set_fonts(const lv_font_t* normal, const lv_font_t* small, const lv_font_t* large)
{
    font_normal_ = (normal != nullptr) ? normal : LV_FONT_DEFAULT;
    font_small_  = (small != nullptr) ? small : font_normal_;
    font_large_  = (large != nullptr) ? large : font_normal_;
    if(!is_ready())
        return;

    sync_lv_theme_metadata();
    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::set_shadow_enabled(bool enabled)
{
    if(shadow_enabled_ == enabled)
        return;
    shadow_enabled_ = enabled;
    if(!is_ready())
        return;

    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::set_anim_enabled(bool enabled)
{
    if(anim_enabled_ == enabled)
        return;
    anim_enabled_ = enabled;
    if(!is_ready())
        return;

    rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::reapply(lv_obj_t* root) const
{
    if(!is_ready())
        return;
    lv_obj_t* target = (root != nullptr) ? root : lv_display_get_screen_active(disp_);
    if(target != nullptr)
        reapply_recursive(target);
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void Theme::resolve_palette()
{
    palette_ = palette_of(style_, mode_);
    if(accent_override_ != 0U)
    {
        palette_.accent      = accent_override_;
        palette_.accent_soft = mix_hex(accent_override_, palette_.surface, is_dark() ? LV_OPA_30 : LV_OPA_20);
        if(style_ == ThemeStyle::Soft)
            palette_.switch_active = accent_override_;
    }
}

void Theme::refresh_metrics()
{
    const std::int32_t hor = (disp_ != nullptr) ? lv_display_get_horizontal_resolution(disp_) : 320;
    const std::int32_t ver = (disp_ != nullptr) ? lv_display_get_vertical_resolution(disp_) : 240;
    metrics_               = metrics_for(style_, hor, ver);
}

void Theme::sync_lv_theme_metadata()
{
    if((theme_ == nullptr) || (disp_ == nullptr))
        return;

#if LV_USE_THEME_DEFAULT
    /* 借用默认主题已存在的实例同步 color_primary / color_secondary / font_* 元数据, 不产生额外堆分配 */
    lv_theme_t* seed = lv_theme_default_init(disp_, hex(palette_.accent), hex(palette_.switch_active), is_dark(),
                                             font_normal_);
    if(seed != nullptr)
        lv_theme_copy(theme_, seed);
#else
    if(lv_theme_t* current = lv_display_get_theme(disp_); current != nullptr)
        lv_theme_copy(theme_, current);
#endif

    lv_theme_set_parent(theme_, nullptr);
    lv_theme_set_apply_cb(theme_, &Theme::apply_cb);
    lv_theme_set_user_data(theme_, this);
}

void Theme::init_or_reset_style(lv_style_t& style)
{
    if(styles_inited_)
        lv_style_reset(&style);
    else
        lv_style_init(&style);
}

void Theme::rebuild_styles()
{
    const ThemePalette& p             = palette_;
    const ThemeMetrics& m             = metrics_;
    const bool          dark          = is_dark();
    const bool          do_shadow     = shadow_enabled_ && !dark;
    const std::int32_t  btn_radius    = to_lv_radius(m.radius_button);
    const std::int32_t  cb_radius     = to_lv_radius(m.radius_checkbox);
    const lv_opa_t      card_shad_opa = to_lv_opa(m.shadow_opa);

    /* ---------------- 动效与过渡 ---------------- */
    init_or_reset_style(styles_.trans_normal);
    if(anim_enabled_ && (m.transition_ms > 0U))
    {
        lv_style_transition_dsc_init(&trans_dsc_, kTransProps, lv_anim_path_ease_out, m.transition_ms, 0U, nullptr);
        lv_style_set_transition(&styles_.trans_normal, &trans_dsc_);
    }

    init_or_reset_style(styles_.anim_normal);
    lv_style_set_anim_duration(&styles_.anim_normal, anim_enabled_ ? 220U : 0U);

    init_or_reset_style(styles_.anim_fast);
    lv_style_set_anim_duration(&styles_.anim_fast, anim_enabled_ ? 140U : 0U);

    /* ---------------- 屏幕 / 页面 / 表面 ---------------- */
    init_or_reset_style(styles_.scr);
    lv_style_set_bg_opa(&styles_.scr, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.scr, hex(p.canvas));
    lv_style_set_text_color(&styles_.scr, hex(p.text_primary));
    lv_style_set_text_font(&styles_.scr, font_normal_);
    lv_style_set_border_width(&styles_.scr, 0);
    lv_style_set_radius(&styles_.scr, 0);
    lv_style_set_pad_all(&styles_.scr, 0);
    lv_style_set_pad_row(&styles_.scr, m.pad_gap);
    lv_style_set_pad_column(&styles_.scr, m.pad_gap);

    init_or_reset_style(styles_.page);
    lv_style_set_bg_opa(&styles_.page, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.page, hex(p.canvas));
    lv_style_set_text_color(&styles_.page, hex(p.text_primary));
    lv_style_set_text_font(&styles_.page, font_normal_);
    lv_style_set_border_width(&styles_.page, 0);
    lv_style_set_radius(&styles_.page, 0);
    lv_style_set_pad_all(&styles_.page, 0);

    init_or_reset_style(styles_.card);
    lv_style_set_bg_opa(&styles_.card, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.card, hex(p.surface));
    lv_style_set_text_color(&styles_.card, hex(p.text_primary));
    lv_style_set_radius(&styles_.card, to_lv_radius(m.radius_card));
    lv_style_set_border_width(&styles_.card, m.border_width);
    lv_style_set_border_color(&styles_.card, hex(p.separator));
    lv_style_set_border_opa(&styles_.card, dark ? LV_OPA_70 : LV_OPA_50);
    lv_style_set_pad_all(&styles_.card, m.pad_card);
    lv_style_set_pad_row(&styles_.card, m.pad_gap);
    lv_style_set_pad_column(&styles_.card, m.pad_gap);
    if(do_shadow)
    {
        lv_style_set_shadow_color(&styles_.card, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.card, m.shadow_width);
        lv_style_set_shadow_offset_y(&styles_.card, m.shadow_ofs_y);
        lv_style_set_shadow_opa(&styles_.card, card_shad_opa);
    }

    init_or_reset_style(styles_.card_elevated);
    lv_style_set_bg_opa(&styles_.card_elevated, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.card_elevated, hex(p.surface_elevated));
    lv_style_set_text_color(&styles_.card_elevated, hex(p.text_primary));
    lv_style_set_radius(&styles_.card_elevated, to_lv_radius(m.radius_card));
    lv_style_set_border_width(&styles_.card_elevated, m.border_width);
    lv_style_set_border_color(&styles_.card_elevated, hex(p.separator));
    lv_style_set_border_opa(&styles_.card_elevated, dark ? LV_OPA_80 : LV_OPA_40);
    lv_style_set_pad_all(&styles_.card_elevated, m.pad_card);
    lv_style_set_pad_row(&styles_.card_elevated, m.pad_gap);
    lv_style_set_pad_column(&styles_.card_elevated, m.pad_gap);
    if(do_shadow)
    {
        lv_style_set_shadow_color(&styles_.card_elevated, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.card_elevated, m.shadow_width + 4);
        lv_style_set_shadow_offset_y(&styles_.card_elevated, m.shadow_ofs_y + 1);
        lv_style_set_shadow_opa(&styles_.card_elevated, LV_OPA_20);
    }

    init_or_reset_style(styles_.nav_bar);
    lv_style_set_bg_opa(&styles_.nav_bar, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.nav_bar, hex(p.nav_bar));
    lv_style_set_text_color(&styles_.nav_bar, hex(p.text_primary));
    lv_style_set_radius(&styles_.nav_bar, to_lv_radius(m.radius_control));
    lv_style_set_border_width(&styles_.nav_bar, m.border_width);
    lv_style_set_border_color(&styles_.nav_bar, hex(p.separator));
    lv_style_set_border_opa(&styles_.nav_bar, LV_OPA_60);
    lv_style_set_pad_hor(&styles_.nav_bar, m.pad_small);
    lv_style_set_pad_ver(&styles_.nav_bar, m.pad_tiny);
    lv_style_set_pad_gap(&styles_.nav_bar, m.pad_tiny);

    init_or_reset_style(styles_.nav_item);
    lv_style_set_bg_opa(&styles_.nav_item, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.nav_item, hex(p.text_secondary));
    lv_style_set_radius(&styles_.nav_item, to_lv_radius(m.radius_control));
    lv_style_set_border_width(&styles_.nav_item, 0);
    lv_style_set_shadow_width(&styles_.nav_item, 0);
    lv_style_set_pad_hor(&styles_.nav_item, m.pad_small);
    lv_style_set_pad_ver(&styles_.nav_item, m.pad_tiny + 2);

    init_or_reset_style(styles_.nav_item_active);
    lv_style_set_bg_opa(&styles_.nav_item_active, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.nav_item_active, hex(p.accent_soft));
    lv_style_set_text_color(&styles_.nav_item_active, hex(p.accent));

    /* ---------------- 排版与分组行 ---------------- */
    init_or_reset_style(styles_.section_title);
    lv_style_set_text_color(&styles_.section_title, hex(p.text_secondary));
    lv_style_set_text_font(&styles_.section_title, font_small_);
    lv_style_set_pad_hor(&styles_.section_title, m.pad_small);
    lv_style_set_pad_top(&styles_.section_title, m.pad_small);
    lv_style_set_pad_bottom(&styles_.section_title, m.pad_tiny);

    init_or_reset_style(styles_.title);
    lv_style_set_text_color(&styles_.title, hex(p.text_primary));
    lv_style_set_text_font(&styles_.title, font_large_);

    init_or_reset_style(styles_.subtitle);
    lv_style_set_text_color(&styles_.subtitle, hex(p.text_secondary));
    lv_style_set_text_font(&styles_.subtitle, font_normal_);

    init_or_reset_style(styles_.caption);
    lv_style_set_text_color(&styles_.caption, hex(p.text_tertiary));
    lv_style_set_text_font(&styles_.caption, font_small_);

    init_or_reset_style(styles_.row);
    lv_style_set_bg_opa(&styles_.row, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.row, hex(p.text_primary));
    lv_style_set_radius(&styles_.row, 0);
    lv_style_set_border_width(&styles_.row, m.border_width);
    lv_style_set_border_side(&styles_.row, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_color(&styles_.row, hex(p.separator));
    lv_style_set_border_opa(&styles_.row, LV_OPA_70);
    lv_style_set_pad_hor(&styles_.row, m.pad_small);
    lv_style_set_pad_ver(&styles_.row, m.pad_small);
    lv_style_set_pad_column(&styles_.row, m.pad_gap);

    init_or_reset_style(styles_.divider);
    lv_style_set_bg_opa(&styles_.divider, LV_OPA_70);
    lv_style_set_bg_color(&styles_.divider, hex(p.separator));
    lv_style_set_border_width(&styles_.divider, 0);
    lv_style_set_radius(&styles_.divider, 0);
    lv_style_set_height(&styles_.divider, 1);

    init_or_reset_style(styles_.badge);
    lv_style_set_radius(&styles_.badge, LV_RADIUS_CIRCLE);
    lv_style_set_bg_opa(&styles_.badge, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.badge, hex(p.accent_soft));
    lv_style_set_text_color(&styles_.badge, hex(p.accent));
    lv_style_set_text_font(&styles_.badge, font_small_);
    lv_style_set_border_width(&styles_.badge, 0);
    lv_style_set_pad_hor(&styles_.badge, m.pad_small);
    lv_style_set_pad_ver(&styles_.badge, m.pad_tiny);

    /* ---------------- 通用工具样式 ---------------- */
    init_or_reset_style(styles_.scrollbar);
    lv_style_set_bg_color(&styles_.scrollbar, hex(p.text_tertiary));
    lv_style_set_bg_opa(&styles_.scrollbar, LV_OPA_30);
    lv_style_set_radius(&styles_.scrollbar, LV_RADIUS_CIRCLE);
    lv_style_set_width(&styles_.scrollbar, m.scrollbar_width);
    lv_style_set_pad_all(&styles_.scrollbar, 3);

    init_or_reset_style(styles_.scrollbar_scrolled);
    lv_style_set_bg_opa(&styles_.scrollbar_scrolled, LV_OPA_70);

    init_or_reset_style(styles_.pressed);
    lv_style_set_recolor(&styles_.pressed, dark ? lv_color_white() : lv_color_black());
    lv_style_set_recolor_opa(&styles_.pressed, dark ? LV_OPA_20 : LV_OPA_10);

    init_or_reset_style(styles_.disabled);
    lv_style_set_opa(&styles_.disabled, LV_OPA_50);

    init_or_reset_style(styles_.focus_ring);
    lv_style_set_outline_color(&styles_.focus_ring, hex(p.accent));
    lv_style_set_outline_width(&styles_.focus_ring, m.outline_width);
    lv_style_set_outline_pad(&styles_.focus_ring, 2);
    lv_style_set_outline_opa(&styles_.focus_ring, LV_OPA_60);

    init_or_reset_style(styles_.edited_ring);
    lv_style_set_outline_color(&styles_.edited_ring, hex(p.switch_active));
    lv_style_set_outline_width(&styles_.edited_ring, m.outline_width);
    lv_style_set_outline_pad(&styles_.edited_ring, 2);
    lv_style_set_outline_opa(&styles_.edited_ring, LV_OPA_70);

    init_or_reset_style(styles_.circle);
    lv_style_set_radius(&styles_.circle, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.no_radius);
    lv_style_set_radius(&styles_.no_radius, 0);

    init_or_reset_style(styles_.clip_corner);
    lv_style_set_clip_corner(&styles_.clip_corner, true);
    lv_style_set_border_post(&styles_.clip_corner, true);

    init_or_reset_style(styles_.pad_zero);
    lv_style_set_pad_all(&styles_.pad_zero, 0);
    lv_style_set_pad_row(&styles_.pad_zero, 0);
    lv_style_set_pad_column(&styles_.pad_zero, 0);

    init_or_reset_style(styles_.pad_tiny);
    lv_style_set_pad_all(&styles_.pad_tiny, m.pad_tiny);
    lv_style_set_pad_row(&styles_.pad_tiny, m.pad_tiny);
    lv_style_set_pad_column(&styles_.pad_tiny, m.pad_tiny);

    init_or_reset_style(styles_.pad_small);
    lv_style_set_pad_all(&styles_.pad_small, m.pad_small);
    lv_style_set_pad_row(&styles_.pad_small, m.pad_small);
    lv_style_set_pad_column(&styles_.pad_small, m.pad_small);

    init_or_reset_style(styles_.pad_normal);
    lv_style_set_pad_all(&styles_.pad_normal, m.pad_card);
    lv_style_set_pad_row(&styles_.pad_normal, m.pad_gap);
    lv_style_set_pad_column(&styles_.pad_normal, m.pad_gap);

    init_or_reset_style(styles_.pad_gap);
    lv_style_set_pad_row(&styles_.pad_gap, m.pad_gap);
    lv_style_set_pad_column(&styles_.pad_gap, m.pad_gap);

    init_or_reset_style(styles_.line_space_large);
    lv_style_set_text_line_space(&styles_.line_space_large, m.pad_small + 4);

    init_or_reset_style(styles_.text_align_center);
    lv_style_set_text_align(&styles_.text_align_center, LV_TEXT_ALIGN_CENTER);

    init_or_reset_style(styles_.bg_primary);
    lv_style_set_bg_opa(&styles_.bg_primary, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bg_primary, hex(p.accent));
    lv_style_set_text_color(&styles_.bg_primary, hex(p.text_on_accent));

    init_or_reset_style(styles_.bg_primary_soft);
    lv_style_set_bg_opa(&styles_.bg_primary_soft, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bg_primary_soft, hex(p.accent_soft));
    lv_style_set_text_color(&styles_.bg_primary_soft, hex(p.accent));

    init_or_reset_style(styles_.bg_surface);
    lv_style_set_bg_opa(&styles_.bg_surface, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bg_surface, hex(p.surface));
    lv_style_set_text_color(&styles_.bg_surface, hex(p.text_primary));

    init_or_reset_style(styles_.bg_subtle);
    lv_style_set_bg_opa(&styles_.bg_subtle, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bg_subtle, hex(p.surface_subtle));
    lv_style_set_text_color(&styles_.bg_subtle, hex(p.text_primary));

    init_or_reset_style(styles_.bg_track);
    lv_style_set_bg_opa(&styles_.bg_track, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bg_track, hex(p.track));
    lv_style_set_text_color(&styles_.bg_track, hex(p.text_primary));

    /* ---------------- 按钮族 ---------------- */
    init_or_reset_style(styles_.btn_base);
    lv_style_set_radius(&styles_.btn_base, btn_radius);
    lv_style_set_bg_opa(&styles_.btn_base, LV_OPA_COVER);
    lv_style_set_border_width(&styles_.btn_base, 0);
    lv_style_set_pad_hor(&styles_.btn_base, m.pad_btn_hor);
    lv_style_set_pad_ver(&styles_.btn_base, m.pad_btn_ver);
    lv_style_set_pad_column(&styles_.btn_base, m.pad_tiny + 2);
    lv_style_set_pad_row(&styles_.btn_base, m.pad_tiny);

    init_or_reset_style(styles_.btn_primary);
    lv_style_set_bg_opa(&styles_.btn_primary, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.btn_primary, hex(p.accent));
    lv_style_set_text_color(&styles_.btn_primary, hex(p.text_on_accent));
    lv_style_set_radius(&styles_.btn_primary, btn_radius);

    init_or_reset_style(styles_.btn_tinted);
    lv_style_set_bg_opa(&styles_.btn_tinted, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.btn_tinted, hex(p.accent_soft));
    lv_style_set_text_color(&styles_.btn_tinted, hex(p.accent));
    lv_style_set_radius(&styles_.btn_tinted, btn_radius);

    init_or_reset_style(styles_.btn_secondary);
    lv_style_set_bg_opa(&styles_.btn_secondary, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.btn_secondary, hex(p.surface_subtle));
    lv_style_set_text_color(&styles_.btn_secondary, hex(p.text_primary));
    lv_style_set_radius(&styles_.btn_secondary, btn_radius);

    init_or_reset_style(styles_.btn_destructive);
    lv_style_set_bg_opa(&styles_.btn_destructive, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.btn_destructive, hex(p.danger));
    lv_style_set_text_color(&styles_.btn_destructive, hex(p.text_on_accent));
    lv_style_set_radius(&styles_.btn_destructive, btn_radius);

    init_or_reset_style(styles_.btn_plain);
    lv_style_set_bg_opa(&styles_.btn_plain, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.btn_plain, hex(p.accent));
    lv_style_set_border_width(&styles_.btn_plain, 0);
    lv_style_set_shadow_width(&styles_.btn_plain, 0);
    lv_style_set_pad_hor(&styles_.btn_plain, m.pad_small);
    lv_style_set_pad_ver(&styles_.btn_plain, m.pad_tiny + 1);

    init_or_reset_style(styles_.btn_grow);
    lv_style_set_transform_width(&styles_.btn_grow, 1);
    lv_style_set_transform_height(&styles_.btn_grow, 1);

    /* ---------------- 开关 (胶囊轨道 + 内缩纯白圆钮) ---------------- */
    init_or_reset_style(styles_.switch_main);
    lv_style_set_bg_opa(&styles_.switch_main, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.switch_main, hex(p.track));
    lv_style_set_radius(&styles_.switch_main, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.switch_indic_checked);
    lv_style_set_bg_opa(&styles_.switch_indic_checked, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.switch_indic_checked, hex(p.switch_active));
    lv_style_set_radius(&styles_.switch_indic_checked, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.switch_knob);
    lv_style_set_bg_opa(&styles_.switch_knob, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.switch_knob, hex(p.knob));
    lv_style_set_radius(&styles_.switch_knob, LV_RADIUS_CIRCLE);
    lv_style_set_pad_all(&styles_.switch_knob, m.switch_knob_inset);
    if(shadow_enabled_)
    {
        lv_style_set_shadow_color(&styles_.switch_knob, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.switch_knob, 6);
        lv_style_set_shadow_offset_y(&styles_.switch_knob, 1);
        lv_style_set_shadow_opa(&styles_.switch_knob, dark ? LV_OPA_40 : LV_OPA_20);
    }

    /* ---------------- 滑块 (圆角轨道 + 纯白悬浮圆钮) ---------------- */
    init_or_reset_style(styles_.slider_main);
    lv_style_set_bg_opa(&styles_.slider_main, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.slider_main, hex(p.track));
    lv_style_set_radius(&styles_.slider_main, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.slider_indic);
    lv_style_set_bg_opa(&styles_.slider_indic, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.slider_indic, hex(p.accent));
    lv_style_set_radius(&styles_.slider_indic, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.slider_knob);
    lv_style_set_bg_opa(&styles_.slider_knob, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.slider_knob, hex(p.knob));
    lv_style_set_radius(&styles_.slider_knob, LV_RADIUS_CIRCLE);
    lv_style_set_pad_all(&styles_.slider_knob, m.knob_pad);
    lv_style_set_border_width(&styles_.slider_knob, m.border_width);
    lv_style_set_border_color(&styles_.slider_knob, hex(p.separator));
    lv_style_set_border_opa(&styles_.slider_knob, dark ? LV_OPA_30 : LV_OPA_50);
    if(shadow_enabled_)
    {
        lv_style_set_shadow_color(&styles_.slider_knob, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.slider_knob, 8);
        lv_style_set_shadow_offset_y(&styles_.slider_knob, 2);
        lv_style_set_shadow_opa(&styles_.slider_knob, dark ? LV_OPA_50 : LV_OPA_20);
    }

    /* ---------------- 进度条 ---------------- */
    init_or_reset_style(styles_.bar_main);
    lv_style_set_bg_opa(&styles_.bar_main, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bar_main, hex(p.track));
    lv_style_set_radius(&styles_.bar_main, LV_RADIUS_CIRCLE);

    init_or_reset_style(styles_.bar_indic);
    lv_style_set_bg_opa(&styles_.bar_indic, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.bar_indic, hex(p.accent));
    lv_style_set_radius(&styles_.bar_indic, LV_RADIUS_CIRCLE);

    /* ---------------- 圆弧 / 加载环 ---------------- */
    init_or_reset_style(styles_.arc_main);
    lv_style_set_arc_color(&styles_.arc_main, hex(p.track));
    lv_style_set_arc_width(&styles_.arc_main, m.arc_width);
    lv_style_set_arc_rounded(&styles_.arc_main, true);

    init_or_reset_style(styles_.arc_indic);
    lv_style_set_arc_color(&styles_.arc_indic, hex(p.accent));
    lv_style_set_arc_width(&styles_.arc_indic, m.arc_width);
    lv_style_set_arc_rounded(&styles_.arc_indic, true);

    init_or_reset_style(styles_.arc_knob);
    lv_style_set_bg_opa(&styles_.arc_knob, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.arc_knob, hex(p.knob));
    lv_style_set_radius(&styles_.arc_knob, LV_RADIUS_CIRCLE);
    lv_style_set_pad_all(&styles_.arc_knob, m.knob_pad - 1);
    lv_style_set_border_width(&styles_.arc_knob, 2);
    lv_style_set_border_color(&styles_.arc_knob, hex(p.accent));

    /* ---------------- 复选框 ---------------- */
    init_or_reset_style(styles_.cb_marker);
    lv_style_set_radius(&styles_.cb_marker, cb_radius);
    lv_style_set_bg_opa(&styles_.cb_marker, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.cb_marker, hex(p.surface));
    lv_style_set_border_width(&styles_.cb_marker, 2);
    lv_style_set_border_color(&styles_.cb_marker, hex(p.track));
    lv_style_set_pad_all(&styles_.cb_marker, 2);
    lv_style_set_text_font(&styles_.cb_marker, font_small_);

    init_or_reset_style(styles_.cb_marker_checked);
    lv_style_set_bg_color(&styles_.cb_marker_checked, hex(p.accent));
    lv_style_set_border_color(&styles_.cb_marker_checked, hex(p.accent));
    lv_style_set_bg_image_src(&styles_.cb_marker_checked, LV_SYMBOL_OK);
    lv_style_set_text_color(&styles_.cb_marker_checked, hex(p.text_on_accent));

    /* ---------------- 输入框 / 下拉 / 滚轮 ---------------- */
    init_or_reset_style(styles_.input_field);
    lv_style_set_bg_opa(&styles_.input_field, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.input_field, hex(p.surface_subtle));
    lv_style_set_text_color(&styles_.input_field, hex(p.text_primary));
    lv_style_set_radius(&styles_.input_field, to_lv_radius(m.radius_control));
    lv_style_set_border_width(&styles_.input_field, m.border_width);
    lv_style_set_border_color(&styles_.input_field, hex(p.separator));
    lv_style_set_border_opa(&styles_.input_field, LV_OPA_60);
    lv_style_set_pad_hor(&styles_.input_field, m.pad_small + 2);
    lv_style_set_pad_ver(&styles_.input_field, m.pad_small);

    init_or_reset_style(styles_.ta_cursor);
    lv_style_set_border_color(&styles_.ta_cursor, hex(p.accent));
    lv_style_set_border_width(&styles_.ta_cursor, 2);
    lv_style_set_border_side(&styles_.ta_cursor, LV_BORDER_SIDE_LEFT);
    lv_style_set_pad_left(&styles_.ta_cursor, -1);
    lv_style_set_bg_opa(&styles_.ta_cursor, LV_OPA_TRANSP);
    lv_style_set_anim_duration(&styles_.ta_cursor, 520U);

    init_or_reset_style(styles_.ta_placeholder);
    lv_style_set_text_color(&styles_.ta_placeholder, hex(p.text_tertiary));

    init_or_reset_style(styles_.dropdown_list);
    lv_style_set_max_height(&styles_.dropdown_list, 180);
    lv_style_set_pad_all(&styles_.dropdown_list, m.pad_tiny);

    init_or_reset_style(styles_.roller_main);
    lv_style_set_bg_opa(&styles_.roller_main, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.roller_main, hex(p.surface));
    lv_style_set_text_color(&styles_.roller_main, hex(p.text_secondary));
    lv_style_set_radius(&styles_.roller_main, to_lv_radius(m.radius_card));
    lv_style_set_border_width(&styles_.roller_main, m.border_width);
    lv_style_set_border_color(&styles_.roller_main, hex(p.separator));
    lv_style_set_border_opa(&styles_.roller_main, LV_OPA_50);
    lv_style_set_text_align(&styles_.roller_main, LV_TEXT_ALIGN_CENTER);
    lv_style_set_text_line_space(&styles_.roller_main, m.pad_small + 2);

    init_or_reset_style(styles_.roller_selected);
    lv_style_set_bg_opa(&styles_.roller_selected, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.roller_selected, hex(p.accent_soft));
    lv_style_set_text_color(&styles_.roller_selected, hex(p.accent));

    /* ---------------- 分段标签页 ---------------- */
    init_or_reset_style(styles_.tab_bar);
    lv_style_set_bg_opa(&styles_.tab_bar, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.tab_bar, hex(p.surface_subtle));
    lv_style_set_radius(&styles_.tab_bar, to_lv_radius(m.radius_control));
    lv_style_set_pad_all(&styles_.tab_bar, 2);
    lv_style_set_pad_gap(&styles_.tab_bar, 2);
    lv_style_set_border_width(&styles_.tab_bar, 0);

    init_or_reset_style(styles_.tab_btn);
    lv_style_set_bg_opa(&styles_.tab_btn, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.tab_btn, hex(p.text_secondary));
    lv_style_set_radius(&styles_.tab_btn,
                        (m.radius_control > 2) ? (m.radius_control - 2) : to_lv_radius(m.radius_control));
    lv_style_set_border_width(&styles_.tab_btn, 0);
    lv_style_set_shadow_width(&styles_.tab_btn, 0);
    lv_style_set_pad_hor(&styles_.tab_btn, m.pad_small);
    lv_style_set_pad_ver(&styles_.tab_btn, m.pad_tiny + 2);

    init_or_reset_style(styles_.tab_btn_checked);
    lv_style_set_bg_opa(&styles_.tab_btn_checked, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.tab_btn_checked, hex(p.surface_elevated));
    lv_style_set_text_color(&styles_.tab_btn_checked, hex(p.accent));
    if(do_shadow)
    {
        lv_style_set_shadow_color(&styles_.tab_btn_checked, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.tab_btn_checked, 4);
        lv_style_set_shadow_offset_y(&styles_.tab_btn_checked, 1);
        lv_style_set_shadow_opa(&styles_.tab_btn_checked, LV_OPA_10);
    }

    /* ---------------- 分组列表 / 设置菜单 ---------------- */
    init_or_reset_style(styles_.list_bg);
    lv_style_set_pad_hor(&styles_.list_bg, 0);
    lv_style_set_pad_ver(&styles_.list_bg, m.pad_tiny);
    lv_style_set_pad_row(&styles_.list_bg, 0);

    init_or_reset_style(styles_.list_text);
    lv_style_set_bg_opa(&styles_.list_text, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.list_text, hex(p.text_secondary));
    lv_style_set_text_font(&styles_.list_text, font_small_);
    lv_style_set_pad_hor(&styles_.list_text, m.pad_card);
    lv_style_set_pad_ver(&styles_.list_text, m.pad_tiny + 1);

    init_or_reset_style(styles_.list_btn);
    lv_style_set_bg_opa(&styles_.list_btn, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.list_btn, hex(p.surface));
    lv_style_set_text_color(&styles_.list_btn, hex(p.text_primary));
    lv_style_set_radius(&styles_.list_btn, 0);
    lv_style_set_border_width(&styles_.list_btn, m.border_width);
    lv_style_set_border_side(&styles_.list_btn, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_color(&styles_.list_btn, hex(p.separator));
    lv_style_set_border_opa(&styles_.list_btn, LV_OPA_60);
    lv_style_set_pad_hor(&styles_.list_btn, m.pad_card);
    lv_style_set_pad_ver(&styles_.list_btn, m.pad_small + 1);
    lv_style_set_pad_column(&styles_.list_btn, m.pad_gap);

    init_or_reset_style(styles_.menu_bg);
    lv_style_set_bg_opa(&styles_.menu_bg, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.menu_bg, hex(p.canvas));
    lv_style_set_border_width(&styles_.menu_bg, 0);
    lv_style_set_radius(&styles_.menu_bg, 0);

    init_or_reset_style(styles_.menu_sidebar);
    lv_style_set_bg_opa(&styles_.menu_sidebar, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.menu_sidebar, hex(p.nav_bar));
    lv_style_set_border_width(&styles_.menu_sidebar, m.border_width);
    lv_style_set_border_side(&styles_.menu_sidebar, LV_BORDER_SIDE_RIGHT);
    lv_style_set_border_color(&styles_.menu_sidebar, hex(p.separator));
    lv_style_set_pad_all(&styles_.menu_sidebar, m.pad_small);

    init_or_reset_style(styles_.menu_cont);
    lv_style_set_pad_hor(&styles_.menu_cont, m.pad_small);
    lv_style_set_pad_ver(&styles_.menu_cont, m.pad_small);
    lv_style_set_pad_column(&styles_.menu_cont, m.pad_gap);
    lv_style_set_radius(&styles_.menu_cont, to_lv_radius(m.radius_control));

    init_or_reset_style(styles_.menu_header);
    lv_style_set_bg_opa(&styles_.menu_header, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.menu_header, hex(p.nav_bar));
    lv_style_set_border_width(&styles_.menu_header, m.border_width);
    lv_style_set_border_side(&styles_.menu_header, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_border_color(&styles_.menu_header, hex(p.separator));
    lv_style_set_pad_hor(&styles_.menu_header, m.pad_small);
    lv_style_set_pad_ver(&styles_.menu_header, m.pad_small);

    init_or_reset_style(styles_.menu_header_btn);
    lv_style_set_bg_opa(&styles_.menu_header_btn, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.menu_header_btn, hex(p.accent));
    lv_style_set_shadow_width(&styles_.menu_header_btn, 0);
    lv_style_set_pad_all(&styles_.menu_header_btn, m.pad_tiny);

    init_or_reset_style(styles_.menu_section);
    lv_style_set_bg_opa(&styles_.menu_section, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.menu_section, hex(p.surface));
    lv_style_set_radius(&styles_.menu_section, to_lv_radius(m.radius_card));
    lv_style_set_pad_all(&styles_.menu_section, m.pad_tiny);

    /* ---------------- 模态弹窗 ---------------- */
    init_or_reset_style(styles_.msgbox_card);
    lv_style_set_bg_opa(&styles_.msgbox_card, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.msgbox_card, hex(p.surface_elevated));
    lv_style_set_text_color(&styles_.msgbox_card, hex(p.text_primary));
    lv_style_set_radius(&styles_.msgbox_card, to_lv_radius(m.radius_card) + 2);
    lv_style_set_border_width(&styles_.msgbox_card, m.border_width);
    lv_style_set_border_color(&styles_.msgbox_card, hex(p.separator));
    lv_style_set_border_opa(&styles_.msgbox_card, dark ? LV_OPA_70 : LV_OPA_40);
    lv_style_set_clip_corner(&styles_.msgbox_card, true);
    lv_style_set_pad_all(&styles_.msgbox_card, 0);
    if(shadow_enabled_)
    {
        lv_style_set_shadow_color(&styles_.msgbox_card, lv_color_black());
        lv_style_set_shadow_width(&styles_.msgbox_card, 20);
        lv_style_set_shadow_offset_y(&styles_.msgbox_card, 6);
        lv_style_set_shadow_opa(&styles_.msgbox_card, dark ? LV_OPA_60 : LV_OPA_30);
    }

    init_or_reset_style(styles_.msgbox_backdrop);
    lv_style_set_bg_opa(&styles_.msgbox_backdrop, LV_OPA_40);
    lv_style_set_bg_color(&styles_.msgbox_backdrop, lv_color_black());

    init_or_reset_style(styles_.msgbox_header);
    lv_style_set_bg_opa(&styles_.msgbox_header, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.msgbox_header, hex(p.text_primary));
    lv_style_set_text_font(&styles_.msgbox_header, font_large_);
    lv_style_set_pad_hor(&styles_.msgbox_header, m.pad_card);
    lv_style_set_pad_top(&styles_.msgbox_header, m.pad_card);
    lv_style_set_pad_bottom(&styles_.msgbox_header, m.pad_tiny);

    init_or_reset_style(styles_.msgbox_footer);
    lv_style_set_bg_opa(&styles_.msgbox_footer, LV_OPA_TRANSP);
    lv_style_set_pad_all(&styles_.msgbox_footer, m.pad_small);
    lv_style_set_pad_column(&styles_.msgbox_footer, m.pad_gap);

    /* ---------------- 软键盘 (独立圆角键帽) ---------------- */
    init_or_reset_style(styles_.keyboard_bg);
    lv_style_set_bg_opa(&styles_.keyboard_bg, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.keyboard_bg, hex(p.keyboard_bg));
    lv_style_set_pad_all(&styles_.keyboard_bg, m.pad_tiny);
    lv_style_set_pad_row(&styles_.keyboard_bg, m.pad_tiny + 1);
    lv_style_set_pad_column(&styles_.keyboard_bg, m.pad_tiny);

    init_or_reset_style(styles_.keyboard_key);
    lv_style_set_bg_opa(&styles_.keyboard_key, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.keyboard_key, hex(p.keyboard_key));
    lv_style_set_text_color(&styles_.keyboard_key, hex(p.text_primary));
    lv_style_set_radius(&styles_.keyboard_key, 5);
    lv_style_set_border_width(&styles_.keyboard_key, 0);
    if(shadow_enabled_)
    {
        lv_style_set_shadow_color(&styles_.keyboard_key, hex(p.shadow));
        lv_style_set_shadow_width(&styles_.keyboard_key, 2);
        lv_style_set_shadow_offset_y(&styles_.keyboard_key, 1);
        lv_style_set_shadow_opa(&styles_.keyboard_key, dark ? LV_OPA_40 : LV_OPA_20);
    }

    init_or_reset_style(styles_.keyboard_key_alt);
    lv_style_set_bg_opa(&styles_.keyboard_key_alt, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.keyboard_key_alt, hex(p.keyboard_key_alt));
    lv_style_set_text_color(&styles_.keyboard_key_alt, hex(p.text_primary));

    /* ---------------- 表格 / 图表 / 日历 / 线条 / LED / 刻度 ---------------- */
    init_or_reset_style(styles_.table_cell);
    lv_style_set_border_width(&styles_.table_cell, m.border_width);
    lv_style_set_border_color(&styles_.table_cell, hex(p.separator));
    lv_style_set_border_side(&styles_.table_cell, LV_BORDER_SIDE_BOTTOM);
    lv_style_set_pad_hor(&styles_.table_cell, m.pad_small);
    lv_style_set_pad_ver(&styles_.table_cell, m.pad_small);

    init_or_reset_style(styles_.chart_bg);
    lv_style_set_border_post(&styles_.chart_bg, false);
    lv_style_set_line_color(&styles_.chart_bg, hex(p.separator));
    lv_style_set_line_width(&styles_.chart_bg, 1);

    init_or_reset_style(styles_.chart_series);
    lv_style_set_line_width(&styles_.chart_series, 2);
    lv_style_set_radius(&styles_.chart_series, 3);
    lv_style_set_size(&styles_.chart_series, 5, 5);

    init_or_reset_style(styles_.chart_indic);
    lv_style_set_radius(&styles_.chart_indic, LV_RADIUS_CIRCLE);
    lv_style_set_size(&styles_.chart_indic, 6, 6);
    lv_style_set_bg_color(&styles_.chart_indic, hex(p.accent));
    lv_style_set_bg_opa(&styles_.chart_indic, LV_OPA_COVER);

    init_or_reset_style(styles_.calendar_day);
    lv_style_set_bg_opa(&styles_.calendar_day, LV_OPA_TRANSP);
    lv_style_set_text_color(&styles_.calendar_day, hex(p.text_primary));
    lv_style_set_radius(&styles_.calendar_day, LV_RADIUS_CIRCLE);
    lv_style_set_border_width(&styles_.calendar_day, 0);

    init_or_reset_style(styles_.calendar_header);
    lv_style_set_pad_hor(&styles_.calendar_header, m.pad_small);
    lv_style_set_pad_ver(&styles_.calendar_header, m.pad_tiny);
    lv_style_set_pad_column(&styles_.calendar_header, m.pad_tiny);

    init_or_reset_style(styles_.line);
    lv_style_set_line_width(&styles_.line, 2);
    lv_style_set_line_color(&styles_.line, hex(p.separator));
    lv_style_set_line_rounded(&styles_.line, true);

    init_or_reset_style(styles_.led);
    lv_style_set_bg_opa(&styles_.led, LV_OPA_COVER);
    lv_style_set_bg_color(&styles_.led, hex(p.success));
    lv_style_set_radius(&styles_.led, LV_RADIUS_CIRCLE);
    if(shadow_enabled_)
    {
        lv_style_set_shadow_color(&styles_.led, hex(p.success));
        lv_style_set_shadow_width(&styles_.led, 8);
        lv_style_set_shadow_opa(&styles_.led, LV_OPA_50);
    }

    init_or_reset_style(styles_.scale);
    lv_style_set_line_color(&styles_.scale, hex(p.text_secondary));
    lv_style_set_line_width(&styles_.scale, 2);
    lv_style_set_arc_color(&styles_.scale, hex(p.separator));
    lv_style_set_arc_width(&styles_.scale, 2);
    lv_style_set_length(&styles_.scale, 6);

    styles_inited_ = true;
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void Theme::apply_cb(lv_theme_t* th, lv_obj_t* obj)
{
    if((th == nullptr) || (obj == nullptr))
        return;
    auto* self = static_cast<Theme*>(lv_theme_get_user_data(th));
    if(self != nullptr)
        self->apply_object(obj);
}

void Theme::resolution_changed_cb(lv_event_t* e)
{
    auto* self = static_cast<Theme*>(lv_event_get_user_data(e));
    if((self == nullptr) || !self->is_ready())
        return;

    self->refresh_metrics();
    self->rebuild_styles();
    lv_obj_report_style_change(nullptr);
}

void Theme::reapply_recursive(lv_obj_t* obj)
{
    if(obj == nullptr)
        return;
    lv_theme_apply(obj);
    const std::uint32_t count = lv_obj_get_child_count(obj);
    for(std::uint32_t i = 0U; i < count; ++i)
        reapply_recursive(lv_obj_get_child(obj, static_cast<std::int32_t>(i)));
}

void Theme::apply_object(lv_obj_t* obj)
{
    lv_obj_t* parent = lv_obj_get_parent(obj);

    /* 1. 屏幕根节点 */
    if(parent == nullptr)
    {
        lv_obj_add_style(obj, &styles_.scr, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }

    /* 2. 基础容器 (含 TabView / Win / Calendar 子容器特判) */
    if(lv_obj_check_type(obj, &lv_obj_class))
    {
#if LV_USE_TABVIEW
        lv_obj_t* grandparent = lv_obj_get_parent(parent);
        if(lv_obj_check_type(parent, &lv_tabview_class))
        {
            if(lv_obj_get_child(parent, 0) == obj)
            {
                lv_obj_add_style(obj, &styles_.tab_bar, 0);
                lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
                return;
            }
            if(lv_obj_get_child(parent, 1) == obj)
                return;
        }
        else if((grandparent != nullptr) && lv_obj_check_type(grandparent, &lv_tabview_class))
        {
            lv_obj_add_style(obj, &styles_.pad_small, 0);
            lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
            lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
            return;
        }
#endif

#if LV_USE_WIN
        if(lv_obj_check_type(parent, &lv_win_class))
        {
            if(lv_obj_get_child(parent, 0) == obj)
            {
                lv_obj_add_style(obj, &styles_.nav_bar, 0);
                lv_obj_add_style(obj, &styles_.no_radius, 0);
                return;
            }
            if(lv_obj_get_child(parent, 1) == obj)
            {
                lv_obj_add_style(obj, &styles_.scr, 0);
                lv_obj_add_style(obj, &styles_.pad_small, 0);
                lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
                lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
                return;
            }
        }
#endif

#if LV_USE_CALENDAR
        if(lv_obj_check_type(parent, &lv_calendar_class))
            return;
#endif

        lv_obj_add_style(obj, &styles_.card, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }

    /* 3. 按钮 */
#if LV_USE_BUTTON
    if(lv_obj_check_type(obj, &lv_button_class))
    {
#if LV_USE_TABVIEW
        lv_obj_t* tv = lv_obj_get_parent(parent);
        if((tv != nullptr) && lv_obj_check_type(tv, &lv_tabview_class) && (lv_obj_get_child(tv, 0) == parent))
        {
            lv_obj_add_style(obj, &styles_.tab_btn, 0);
            lv_obj_add_style(obj, &styles_.trans_normal, 0);
            lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
            lv_obj_add_style(obj, &styles_.tab_btn_checked, sel(LV_STATE_CHECKED));
            lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
            return;
        }
#endif

        lv_obj_add_style(obj, &styles_.btn_base, 0);
        lv_obj_add_style(obj, &styles_.btn_primary, 0);
        lv_obj_add_style(obj, &styles_.trans_normal, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.btn_grow, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));

#if LV_USE_MENU
        if(lv_obj_check_type(parent, &lv_menu_sidebar_header_cont_class)
           || lv_obj_check_type(parent, &lv_menu_main_header_cont_class))
        {
            lv_obj_add_style(obj, &styles_.menu_header_btn, 0);
        }
#endif
        return;
    }
#endif

    /* 4. 开关 */
#if LV_USE_SWITCH
    if(lv_obj_check_type(obj, &lv_switch_class))
    {
        lv_obj_add_style(obj, &styles_.switch_main, 0);
        lv_obj_add_style(obj, &styles_.anim_fast, 0);
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));

        lv_obj_add_style(obj, &styles_.circle, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.trans_normal, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.switch_indic_checked, sel(LV_PART_INDICATOR, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.trans_normal, sel(LV_PART_INDICATOR, LV_STATE_CHECKED));

        lv_obj_add_style(obj, &styles_.switch_knob, sel(LV_PART_KNOB));
        lv_obj_add_style(obj, &styles_.trans_normal, sel(LV_PART_KNOB));
        return;
    }
#endif

    /* 5. 滑块 */
#if LV_USE_SLIDER
    if(lv_obj_check_type(obj, &lv_slider_class))
    {
        lv_obj_add_style(obj, &styles_.slider_main, 0);
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));

        lv_obj_add_style(obj, &styles_.slider_indic, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.slider_knob, sel(LV_PART_KNOB));
        lv_obj_add_style(obj, &styles_.trans_normal, sel(LV_PART_KNOB));
        lv_obj_add_style(obj, &styles_.btn_grow, sel(LV_PART_KNOB, LV_STATE_PRESSED));
        return;
    }
#endif

    /* 6. 进度条 */
#if LV_USE_BAR
    if(lv_obj_check_type(obj, &lv_bar_class))
    {
        lv_obj_add_style(obj, &styles_.bar_main, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.bar_indic, sel(LV_PART_INDICATOR));
        return;
    }
#endif

    /* 7. 圆弧与加载器 */
#if LV_USE_ARC
    if(lv_obj_check_type(obj, &lv_arc_class))
    {
        lv_obj_add_style(obj, &styles_.arc_main, 0);
        lv_obj_add_style(obj, &styles_.arc_indic, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.arc_knob, sel(LV_PART_KNOB));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));
        return;
    }
#endif

#if LV_USE_SPINNER
    if(lv_obj_check_type(obj, &lv_spinner_class))
    {
        lv_obj_add_style(obj, &styles_.arc_main, 0);
        lv_obj_add_style(obj, &styles_.arc_indic, sel(LV_PART_INDICATOR));
        return;
    }
#endif

    /* 8. 复选框 */
#if LV_USE_CHECKBOX
    if(lv_obj_check_type(obj, &lv_checkbox_class))
    {
        lv_obj_add_style(obj, &styles_.pad_gap, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));

        lv_obj_add_style(obj, &styles_.cb_marker, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.trans_normal, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.cb_marker_checked, sel(LV_PART_INDICATOR, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_INDICATOR, LV_STATE_PRESSED));
        return;
    }
#endif

    /* 9. 文本输入框与内部标签选区 */
#if LV_USE_TEXTAREA
    if(lv_obj_check_type(obj, &lv_textarea_class))
    {
        lv_obj_add_style(obj, &styles_.input_field, 0);
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUSED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        lv_obj_add_style(obj, &styles_.ta_cursor, sel(LV_PART_CURSOR, LV_STATE_FOCUSED));
        lv_obj_add_style(obj, &styles_.ta_placeholder, sel(LV_PART_TEXTAREA_PLACEHOLDER));
        return;
    }
#endif

#if LV_USE_LABEL && LV_USE_TEXTAREA
    if(lv_obj_check_type(obj, &lv_label_class) && lv_obj_check_type(parent, &lv_textarea_class))
    {
        lv_obj_add_style(obj, &styles_.bg_primary, sel(LV_PART_SELECTED));
        return;
    }
#endif

    /* 10. 下拉选择与弹出菜单 */
#if LV_USE_DROPDOWN
    if(lv_obj_check_type(obj, &lv_dropdown_class))
    {
        lv_obj_add_style(obj, &styles_.input_field, 0);
        lv_obj_add_style(obj, &styles_.trans_normal, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_dropdownlist_class))
    {
        lv_obj_add_style(obj, &styles_.card_elevated, 0);
        lv_obj_add_style(obj, &styles_.clip_corner, 0);
        lv_obj_add_style(obj, &styles_.line_space_large, 0);
        lv_obj_add_style(obj, &styles_.dropdown_list, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        lv_obj_add_style(obj, &styles_.bg_surface, sel(LV_PART_SELECTED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_PART_SELECTED, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_SELECTED, LV_STATE_PRESSED));
        return;
    }
#endif

    /* 11. 滚轮选择器 */
#if LV_USE_ROLLER
    if(lv_obj_check_type(obj, &lv_roller_class))
    {
        lv_obj_add_style(obj, &styles_.roller_main, 0);
        lv_obj_add_style(obj, &styles_.anim_normal, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));
        lv_obj_add_style(obj, &styles_.roller_selected, sel(LV_PART_SELECTED));
        return;
    }
#endif

    /* 12. 按钮矩阵 (分段控件 / 日历格子) */
#if LV_USE_BUTTONMATRIX
    if(lv_obj_check_type(obj, &lv_buttonmatrix_class))
    {
#if LV_USE_CALENDAR
        if(lv_obj_check_type(parent, &lv_calendar_class))
        {
            lv_obj_add_style(obj, &styles_.pad_tiny, 0);
            lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
            lv_obj_add_style(obj, &styles_.calendar_day, sel(LV_PART_ITEMS));
            lv_obj_add_style(obj, &styles_.bg_primary, sel(LV_PART_ITEMS, LV_STATE_CHECKED));
            lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_ITEMS, LV_STATE_PRESSED));
            lv_obj_add_style(obj, &styles_.disabled, sel(LV_PART_ITEMS, LV_STATE_DISABLED));
            lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_PART_ITEMS, LV_STATE_FOCUS_KEY));
            return;
        }
#endif
        lv_obj_add_style(obj, &styles_.tab_bar, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));

        lv_obj_add_style(obj, &styles_.tab_btn, sel(LV_PART_ITEMS));
        lv_obj_add_style(obj, &styles_.tab_btn_checked, sel(LV_PART_ITEMS, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_ITEMS, LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_PART_ITEMS, LV_STATE_DISABLED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_PART_ITEMS, LV_STATE_FOCUS_KEY));
        return;
    }
#endif

    /* 13. 软键盘 */
#if LV_USE_KEYBOARD
    if(lv_obj_check_type(obj, &lv_keyboard_class))
    {
        lv_obj_add_style(obj, &styles_.keyboard_bg, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));

        lv_obj_add_style(obj, &styles_.keyboard_key, sel(LV_PART_ITEMS));
        lv_obj_add_style(obj, &styles_.keyboard_key_alt, sel(LV_PART_ITEMS, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_ITEMS, LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_PART_ITEMS, LV_STATE_DISABLED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_PART_ITEMS, LV_STATE_FOCUS_KEY));
        return;
    }
#endif

    /* 14. 分组列表 */
#if LV_USE_LIST
    if(lv_obj_check_type(obj, &lv_list_class))
    {
        lv_obj_add_style(obj, &styles_.card, 0);
        lv_obj_add_style(obj, &styles_.clip_corner, 0);
        lv_obj_add_style(obj, &styles_.list_bg, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_list_text_class))
    {
        lv_obj_add_style(obj, &styles_.list_text, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_list_button_class))
    {
        lv_obj_add_style(obj, &styles_.list_btn, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_STATE_FOCUS_KEY));
        return;
    }
#endif

    /* 15. 设置菜单 */
#if LV_USE_MENU
    if(lv_obj_check_type(obj, &lv_menu_class))
    {
        lv_obj_add_style(obj, &styles_.menu_bg, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_sidebar_cont_class))
    {
        lv_obj_add_style(obj, &styles_.menu_sidebar, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_main_cont_class))
    {
        lv_obj_add_style(obj, &styles_.pad_small, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_cont_class))
    {
        lv_obj_add_style(obj, &styles_.menu_cont, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_STATE_PRESSED, LV_STATE_CHECKED));
        lv_obj_add_style(obj, &styles_.bg_primary, sel(LV_STATE_FOCUS_KEY));
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_sidebar_header_cont_class)
       || lv_obj_check_type(obj, &lv_menu_main_header_cont_class))
    {
        lv_obj_add_style(obj, &styles_.menu_header, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_page_class))
    {
        lv_obj_add_style(obj, &styles_.pad_small, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_section_class))
    {
        lv_obj_add_style(obj, &styles_.menu_section, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_menu_separator_class))
    {
        lv_obj_add_style(obj, &styles_.divider, 0);
        return;
    }
#endif

    /* 16. 模态消息弹窗 */
#if LV_USE_MSGBOX
    if(lv_obj_check_type(obj, &lv_msgbox_class))
    {
        lv_obj_add_style(obj, &styles_.msgbox_card, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_backdrop_class))
    {
        lv_obj_add_style(obj, &styles_.msgbox_backdrop, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_header_class))
    {
        lv_obj_add_style(obj, &styles_.msgbox_header, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_content_class))
    {
        lv_obj_add_style(obj, &styles_.pad_normal, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_footer_class))
    {
        lv_obj_add_style(obj, &styles_.msgbox_footer, 0);
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_header_button_class))
    {
        lv_obj_add_style(obj, &styles_.btn_plain, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_msgbox_footer_button_class))
    {
        lv_obj_add_style(obj, &styles_.btn_base, 0);
        lv_obj_add_style(obj, &styles_.btn_tinted, 0);
        lv_obj_add_style(obj, &styles_.trans_normal, 0);
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.disabled, sel(LV_STATE_DISABLED));
        return;
    }
#endif

    /* 17. 表格 / 图表 / 日历 / 步进器 / 标签页 / 瓷贴 / 窗口 / 线 / LED / 刻度 */
#if LV_USE_TABLE
    if(lv_obj_check_type(obj, &lv_table_class))
    {
        lv_obj_add_style(obj, &styles_.card, 0);
        lv_obj_add_style(obj, &styles_.pad_zero, 0);
        lv_obj_add_style(obj, &styles_.clip_corner, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        lv_obj_add_style(obj, &styles_.bg_surface, sel(LV_PART_ITEMS));
        lv_obj_add_style(obj, &styles_.table_cell, sel(LV_PART_ITEMS));
        lv_obj_add_style(obj, &styles_.pressed, sel(LV_PART_ITEMS, LV_STATE_PRESSED));
        lv_obj_add_style(obj, &styles_.bg_primary_soft, sel(LV_PART_ITEMS, LV_STATE_FOCUS_KEY));
        return;
    }
#endif

#if LV_USE_CHART
    if(lv_obj_check_type(obj, &lv_chart_class))
    {
        lv_obj_add_style(obj, &styles_.card, 0);
        lv_obj_add_style(obj, &styles_.pad_small, 0);
        lv_obj_add_style(obj, &styles_.chart_bg, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        lv_obj_add_style(obj, &styles_.chart_series, sel(LV_PART_ITEMS));
        lv_obj_add_style(obj, &styles_.chart_indic, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.chart_series, sel(LV_PART_CURSOR));
        return;
    }
#endif

#if LV_USE_CALENDAR
    if(lv_obj_check_type(obj, &lv_calendar_class))
    {
        lv_obj_add_style(obj, &styles_.card, 0);
        lv_obj_add_style(obj, &styles_.pad_tiny, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        return;
    }
#if LV_USE_CALENDAR_HEADER_ARROW
    if(lv_obj_check_type(obj, &lv_calendar_header_arrow_class))
    {
        lv_obj_add_style(obj, &styles_.calendar_header, 0);
        return;
    }
#endif
#if LV_USE_CALENDAR_HEADER_DROPDOWN
    if(lv_obj_check_type(obj, &lv_calendar_header_dropdown_class))
    {
        lv_obj_add_style(obj, &styles_.calendar_header, 0);
        return;
    }
#endif
#endif

#if LV_USE_SPINBOX
    if(lv_obj_check_type(obj, &lv_spinbox_class))
    {
        lv_obj_add_style(obj, &styles_.input_field, 0);
        lv_obj_add_style(obj, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
        lv_obj_add_style(obj, &styles_.edited_ring, sel(LV_STATE_EDITED));
        lv_obj_add_style(obj, &styles_.bg_primary, sel(LV_PART_CURSOR));
        return;
    }
#endif

#if LV_USE_TABVIEW
    if(lv_obj_check_type(obj, &lv_tabview_class))
    {
        lv_obj_add_style(obj, &styles_.scr, 0);
        lv_obj_add_style(obj, &styles_.pad_zero, 0);
        return;
    }
#endif

#if LV_USE_TILEVIEW
    if(lv_obj_check_type(obj, &lv_tileview_class))
    {
        lv_obj_add_style(obj, &styles_.scr, 0);
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
    if(lv_obj_check_type(obj, &lv_tileview_tile_class))
    {
        lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
        lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
        return;
    }
#endif

#if LV_USE_WIN
    if(lv_obj_check_type(obj, &lv_win_class))
    {
        lv_obj_add_style(obj, &styles_.clip_corner, 0);
        return;
    }
#endif

#if LV_USE_LINE
    if(lv_obj_check_type(obj, &lv_line_class))
    {
        lv_obj_add_style(obj, &styles_.line, 0);
        return;
    }
#endif

#if LV_USE_LED
    if(lv_obj_check_type(obj, &lv_led_class))
    {
        lv_obj_add_style(obj, &styles_.led, 0);
        return;
    }
#endif

#if LV_USE_SCALE
    if(lv_obj_check_type(obj, &lv_scale_class))
    {
        lv_obj_add_style(obj, &styles_.scale, sel(LV_PART_MAIN));
        lv_obj_add_style(obj, &styles_.scale, sel(LV_PART_INDICATOR));
        lv_obj_add_style(obj, &styles_.scale, sel(LV_PART_ITEMS));
        return;
    }
#endif
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void Theme::style_page_container(lv_obj_t* obj) const
{
    if(obj == nullptr)
        return;
    lv_obj_remove_style_all(obj);
    lv_obj_add_style(obj, &styles_.page, 0);
    lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
    lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
}

void Theme::style_card(lv_obj_t* obj, bool elevated) const
{
    if(obj == nullptr)
        return;
    lv_obj_remove_style_all(obj);
    lv_obj_add_style(obj, elevated ? &styles_.card_elevated : &styles_.card, 0);
    lv_obj_add_style(obj, &styles_.scrollbar, sel(LV_PART_SCROLLBAR));
    lv_obj_add_style(obj, &styles_.scrollbar_scrolled, sel(LV_PART_SCROLLBAR, LV_STATE_SCROLLED));
}

void Theme::style_nav_bar(lv_obj_t* obj) const
{
    if(obj == nullptr)
        return;
    lv_obj_remove_style_all(obj);
    lv_obj_add_style(obj, &styles_.nav_bar, 0);
}

void Theme::style_nav_button(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.nav_item, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.nav_item_active, sel(LV_STATE_CHECKED));
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_button_primary(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.btn_base, 0);
    lv_obj_add_style(btn, &styles_.btn_primary, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.btn_grow, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_button_tinted(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.btn_base, 0);
    lv_obj_add_style(btn, &styles_.btn_tinted, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_button_secondary(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.btn_base, 0);
    lv_obj_add_style(btn, &styles_.btn_secondary, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_button_destructive(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.btn_base, 0);
    lv_obj_add_style(btn, &styles_.btn_destructive, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_button_plain(lv_obj_t* btn) const
{
    if(btn == nullptr)
        return;
    lv_obj_remove_style_all(btn);
    lv_obj_add_style(btn, &styles_.btn_plain, 0);
    lv_obj_add_style(btn, &styles_.trans_normal, 0);
    lv_obj_add_style(btn, &styles_.pressed, sel(LV_STATE_PRESSED));
    lv_obj_add_style(btn, &styles_.focus_ring, sel(LV_STATE_FOCUS_KEY));
    lv_obj_add_style(btn, &styles_.disabled, sel(LV_STATE_DISABLED));
}

void Theme::style_list_row(lv_obj_t* row, bool with_divider) const
{
    if(row == nullptr)
        return;
    lv_obj_remove_style_all(row);
    lv_obj_add_style(row, &styles_.row, 0);
    lv_obj_add_style(row, &styles_.pressed, sel(LV_STATE_PRESSED));
    if(!with_divider)
        lv_obj_set_style_border_width(row, 0, 0);
}

void Theme::style_badge(lv_obj_t* obj, SemanticTone tone) const
{
    if(obj == nullptr)
        return;
    lv_obj_remove_style_all(obj);
    lv_obj_add_style(obj, &styles_.badge, 0);

    if(tone == SemanticTone::Primary)
        return;

    const std::uint32_t fg = tone_hex(palette_, tone);
    if(tone == SemanticTone::Secondary)
    {
        lv_obj_set_style_bg_color(obj, hex(palette_.surface_subtle), 0);
        lv_obj_set_style_text_color(obj, hex(palette_.text_secondary), 0);
        return;
    }

    const std::uint32_t soft_bg = mix_hex(fg, palette_.surface, is_dark() ? LV_OPA_30 : LV_OPA_20);
    lv_obj_set_style_bg_color(obj, hex(soft_bg), 0);
    lv_obj_set_style_text_color(obj, hex(fg), 0);
}

void Theme::style_status_dot(lv_obj_t* dot, SemanticTone tone, std::int32_t size_px) const
{
    if(dot == nullptr)
        return;
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, size_px, size_px);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, hex(tone_hex(palette_, tone)), 0);
}
} // namespace ui
