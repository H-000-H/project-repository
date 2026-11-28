/**
 * @file ui-theme.hh
 * @author H-000-H
 * @brief LVGL 现代卡片主题引擎 (极简分组 / 温润圆角 + 浅色/深色热切换 + 语义样式库)
 * @note
 *  - 设计令牌与 LVGL 完全解耦 (见 theme-tokens.hh); 本模块负责把令牌绑定到 LVGL 主题与样式表
 *  - 内置 Minimal (极简分组) 与 Soft (温润圆角胶囊) 两套视觉风格, 均支持 Light / Dark 模式
 *  - 支持栈/成员构造, 也支持静态存储单例 Theme::create() (与 RootWindow 一致, 零系统堆)
 *  - 运行期调用 set_style() / set_mode() / toggle_mode() / set_accent() 即可原地刷新所有界面控件, 无需重建页面
 *  - 监听 display 的 LV_EVENT_RESOLUTION_CHANGED, 配合 LvglPort::apply_window() 自动重算尺寸度量
 *
 * @code
 * // 在 LvglPort 初始化完成之后、创建 RootWindow / 页面之前:
 * auto* theme = ui::Theme::create({
 *     .display = port->display(),
 *     .style   = ui::ThemeStyle::Minimal,   // 或 ui::ThemeStyle::Soft
 *     .mode    = ui::ThemeMode::Light,      // 或 ui::ThemeMode::Dark
 * });
 *
 * // 业务页面复用语义样式:
 * theme->style_page_container(page.get_page());
 * theme->style_card(card);
 * theme->style_button_tinted(scan_btn);
 *
 * // 运行期切换暗黑模式或视觉风格:
 * theme->toggle_mode();
 * theme->set_style(ui::ThemeStyle::Soft);
 * @endcode
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef UI_THEME_HH
#define UI_THEME_HH

#include "lvgl.h"
#include "theme-tokens.hh"
#include <cstdint>

namespace ui
{
/**
 * @brief Theme 构造配置 (支持 C++20/23 指定初始化器)
 */
struct ThemeConfig
{
    lv_display_t*    display         = nullptr;             /**< 目标显示设备; nullptr = 默认 display */
    ThemeStyle       style           = ThemeStyle::Minimal; /**< 视觉风格 (Minimal / Soft) */
    ThemeMode        mode            = ThemeMode::Light;    /**< 明暗模式 (Light / Dark) */
    const lv_font_t* font_small      = nullptr;             /**< 小号字体 (nullptr = LV_FONT_DEFAULT) */
    const lv_font_t* font_normal     = nullptr;             /**< 正文字体 (nullptr = LV_FONT_DEFAULT) */
    const lv_font_t* font_large      = nullptr;             /**< 标题字体 (nullptr = LV_FONT_DEFAULT) */
    std::uint32_t    accent_override = 0U;                  /**< 自定义主强调色 0xRRGGBB; 0 = 使用风格默认色 */
    bool             enable_shadow   = true;                /**< 启用轻投影 (低算力屏可关闭提速) */
    bool             enable_anim     = true;                /**< 启用状态过渡动画 */
    bool             apply_existing  = true;                /**< 构造后立即同步刷新已有活动屏幕 */
};

/**
 * @brief LVGL 自定义主题引擎
 */
class Theme
{
public:
    using Config = ThemeConfig;

    /* ---------------- 构造 / 析构 / 静态单例 ---------------- */
    explicit Theme(const Config& config = {});
    ~Theme();

    Theme(const Theme&) = delete;
    Theme& operator=(const Theme&) = delete;
    Theme(Theme&&) = delete;
    Theme& operator=(Theme&&) = delete;

    /**
     * @brief 静态存储 + placement new 创建全局主题 (与 destroy() 配对)
     * @note 已存在实例时直接复用, 不重复分配
     */
    static Theme* create(const Config& config = {}) noexcept;

    /**
     * @brief 获取当前活跃的全局主题 (不存在返回 nullptr)
     */
    static Theme* get() noexcept;

    /**
     * @brief 销毁 create() 构造的全局主题 (栈/堆实例不受影响)
     */
    static void destroy() noexcept;

    /* ---------------- 运行期热切换 ---------------- */
    /** @brief 切换视觉风格 (Minimal <-> Soft), 立即刷新界面 */
    void set_style(ThemeStyle style);

    /** @brief 切换明暗模式 (Light <-> Dark), 立即刷新界面 */
    void set_mode(ThemeMode mode);

    /** @brief 翻转当前明暗模式 */
    void toggle_mode();

    /** @brief 覆盖主强调色 (0 = 恢复当前风格默认色) */
    void set_accent(std::uint32_t rgb_hex);

    /** @brief 运行期更新字体阶梯 (传 nullptr 表示回退 LV_FONT_DEFAULT) */
    void set_fonts(const lv_font_t* normal, const lv_font_t* small = nullptr, const lv_font_t* large = nullptr);

    /** @brief 开启/关闭轻投影 */
    void set_shadow_enabled(bool enabled);

    /** @brief 开启/关闭状态过渡动画 */
    void set_anim_enabled(bool enabled);

    /**
     * @brief 对已有控件树递归重新应用主题
     * @param root 根节点; nullptr 表示当前 display 的活动屏幕
     */
    void reapply(lv_obj_t* root = nullptr) const;

    /* ---------------- 状态查询 ---------------- */
    bool                is_ready() const noexcept { return (theme_ != nullptr) && (disp_ != nullptr); }
    ThemeStyle          style() const noexcept { return style_; }
    ThemeMode           mode() const noexcept { return mode_; }
    bool                is_dark() const noexcept { return mode_ == ThemeMode::Dark; }
    const ThemePalette& palette() const noexcept { return palette_; }
    const ThemeMetrics& metrics() const noexcept { return metrics_; }
    lv_display_t*       display() const noexcept { return disp_; }
    lv_theme_t*         raw() const noexcept { return theme_; }

    /* ---------------- 语义样式访问 (原地更新, 随主题热切换) ---------------- */
    const lv_style_t& style_screen() const noexcept { return styles_.scr; }
    const lv_style_t& style_page() const noexcept { return styles_.page; }
    const lv_style_t& style_card() const noexcept { return styles_.card; }
    const lv_style_t& style_card_elevated() const noexcept { return styles_.card_elevated; }
    const lv_style_t& style_nav_bar() const noexcept { return styles_.nav_bar; }
    const lv_style_t& style_nav_item() const noexcept { return styles_.nav_item; }
    const lv_style_t& style_nav_item_active() const noexcept { return styles_.nav_item_active; }
    const lv_style_t& style_section_title() const noexcept { return styles_.section_title; }
    const lv_style_t& style_title() const noexcept { return styles_.title; }
    const lv_style_t& style_subtitle() const noexcept { return styles_.subtitle; }
    const lv_style_t& style_caption() const noexcept { return styles_.caption; }
    const lv_style_t& style_row() const noexcept { return styles_.row; }
    const lv_style_t& style_divider() const noexcept { return styles_.divider; }
    const lv_style_t& style_btn_primary() const noexcept { return styles_.btn_primary; }
    const lv_style_t& style_btn_tinted() const noexcept { return styles_.btn_tinted; }
    const lv_style_t& style_btn_secondary() const noexcept { return styles_.btn_secondary; }
    const lv_style_t& style_btn_destructive() const noexcept { return styles_.btn_destructive; }
    const lv_style_t& style_btn_plain() const noexcept { return styles_.btn_plain; }
    const lv_style_t& style_badge() const noexcept { return styles_.badge; }

    /* ---------------- 业务控件一键样式辅助 ---------------- */
    /** @brief 把页面根容器 (如 RootWindow / PageManage) 设为干净的分组画布 (无边框无圆角) */
    void style_page_container(lv_obj_t* obj) const;

    /** @brief 将容器设为圆角卡片 */
    void style_card(lv_obj_t* obj, bool elevated = false) const;

    /** @brief 将容器设为顶栏 / 侧边导航栏 / 底栏表面 */
    void style_nav_bar(lv_obj_t* obj) const;

    /** @brief 将按钮设为导航项 (未选中透明 + 选中柔和胶囊高亮 + 按压反馈) */
    void style_nav_button(lv_obj_t* btn) const;

    /** @brief 主强调按钮 (纯色填充) */
    void style_button_primary(lv_obj_t* btn) const;

    /** @brief 柔和着色按钮 (浅强调底色 + 强调文字) */
    void style_button_tinted(lv_obj_t* btn) const;

    /** @brief 次级灰底按钮 */
    void style_button_secondary(lv_obj_t* btn) const;

    /** @brief 危险操作按钮 (删除 / 断开 / 重置) */
    void style_button_destructive(lv_obj_t* btn) const;

    /** @brief 无边框文字/图标按钮 (导航栏轻量操作按钮) */
    void style_button_plain(lv_obj_t* btn) const;

    /** @brief 设置项列表行 (适合放进分组卡片里的 WiFi 列表 / 设置项) */
    void style_list_row(lv_obj_t* row, bool with_divider = true) const;

    /** @brief 胶囊状态徽章 (如 "5GHz", "已连接", "AP") */
    void style_badge(lv_obj_t* obj, SemanticTone tone = SemanticTone::Primary) const;

    /** @brief 圆形状态指示点 (size_px 默认 8px) */
    void style_status_dot(lv_obj_t* dot, SemanticTone tone, std::int32_t size_px = 8) const;

private:
    struct StyleSheet
    {
        /* 基础表面与语义组件 */
        lv_style_t scr;
        lv_style_t page;
        lv_style_t card;
        lv_style_t card_elevated;
        lv_style_t nav_bar;
        lv_style_t nav_item;
        lv_style_t nav_item_active;
        lv_style_t section_title;
        lv_style_t title;
        lv_style_t subtitle;
        lv_style_t caption;
        lv_style_t row;
        lv_style_t divider;
        lv_style_t badge;

        /* 通用工具样式 */
        lv_style_t scrollbar;
        lv_style_t scrollbar_scrolled;
        lv_style_t pressed;
        lv_style_t disabled;
        lv_style_t focus_ring;
        lv_style_t edited_ring;
        lv_style_t circle;
        lv_style_t no_radius;
        lv_style_t clip_corner;
        lv_style_t pad_zero;
        lv_style_t pad_tiny;
        lv_style_t pad_small;
        lv_style_t pad_normal;
        lv_style_t pad_gap;
        lv_style_t line_space_large;
        lv_style_t text_align_center;
        lv_style_t bg_primary;
        lv_style_t bg_primary_soft;
        lv_style_t bg_surface;
        lv_style_t bg_subtle;
        lv_style_t bg_track;
        lv_style_t trans_normal;
        lv_style_t anim_normal;
        lv_style_t anim_fast;

        /* 按钮族 */
        lv_style_t btn_base;
        lv_style_t btn_primary;
        lv_style_t btn_tinted;
        lv_style_t btn_secondary;
        lv_style_t btn_destructive;
        lv_style_t btn_plain;
        lv_style_t btn_grow;

        /* 交互控件部件 */
        lv_style_t switch_main;
        lv_style_t switch_indic_checked;
        lv_style_t switch_knob;
        lv_style_t slider_main;
        lv_style_t slider_indic;
        lv_style_t slider_knob;
        lv_style_t bar_main;
        lv_style_t bar_indic;

        lv_style_t arc_main;
        lv_style_t arc_indic;
        lv_style_t arc_knob;
        lv_style_t cb_marker;
        lv_style_t cb_marker_checked;
        lv_style_t input_field;
        lv_style_t ta_cursor;
        lv_style_t ta_placeholder;
        lv_style_t dropdown_list;
        lv_style_t roller_main;
        lv_style_t roller_selected;

        /* 复合控件 */
        lv_style_t tab_bar;
        lv_style_t tab_btn;
        lv_style_t tab_btn_checked;
        lv_style_t list_bg;
        lv_style_t list_text;
        lv_style_t list_btn;
        lv_style_t menu_bg;
        lv_style_t menu_sidebar;
        lv_style_t menu_cont;
        lv_style_t menu_header;
        lv_style_t menu_header_btn;
        lv_style_t menu_section;
        lv_style_t msgbox_card;
        lv_style_t msgbox_backdrop;
        lv_style_t msgbox_header;
        lv_style_t msgbox_footer;
        lv_style_t keyboard_bg;
        lv_style_t keyboard_key;
        lv_style_t keyboard_key_alt;
        lv_style_t table_cell;
        lv_style_t chart_bg;
        lv_style_t chart_series;
        lv_style_t chart_indic;
        lv_style_t calendar_day;
        lv_style_t calendar_header;
        lv_style_t line;
        lv_style_t led;
        lv_style_t scale;
    };

    void resolve_palette();
    void refresh_metrics();
    void init_or_reset_style(lv_style_t& style);
    void rebuild_styles();
    void sync_lv_theme_metadata();
    void apply_object(lv_obj_t* obj);

    static void apply_cb(lv_theme_t* th, lv_obj_t* obj);
    static void resolution_changed_cb(lv_event_t* e);
    static void reapply_recursive(lv_obj_t* obj);

    lv_display_t*    disp_             = nullptr;
    lv_theme_t*      theme_            = nullptr;
    lv_theme_t*      prev_theme_       = nullptr;

    ThemeStyle       style_            = ThemeStyle::Minimal;
    ThemeMode        mode_             = ThemeMode::Light;
    std::uint32_t    accent_override_  = 0U;
    bool             shadow_enabled_   = true;
    bool             anim_enabled_     = true;
    bool             styles_inited_    = false;

    const lv_font_t* font_small_       = nullptr;
    const lv_font_t* font_normal_      = nullptr;
    const lv_font_t* font_large_       = nullptr;

    ThemePalette               palette_{};
    ThemeMetrics               metrics_{};
    lv_style_transition_dsc_t  trans_dsc_{};
    StyleSheet                 styles_{};
};

} // namespace ui

#endif // UI_THEME_HH
