/**
 * @file theme-tokens.hh
 * @author H-000-H
 * @brief UI 主题设计令牌 (色板 + 几何度量)
 * @note 纯第一方标准头文件, 不依赖任何第三方 GUI 库; 全部 constexpr 常量驻留 Flash, 零运行时堆开销
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef UI_THEME_TOKENS_HH
#define UI_THEME_TOKENS_HH

#include <cstdint>

namespace ui
{
/**
 * @brief 全圆角 / 胶囊圆角令牌值 (由具体渲染后端映射到圆形半径)
 */
inline constexpr std::int32_t kRadiusFull = 0x7FFF;

/**
 * @brief 主题视觉风格
 */
enum class ThemeStyle : std::uint8_t
{
    Minimal, /**< 极简分组风格: 利落圆角 + 1px 极细分隔线 + 清晰状态色对比 */
    Soft,    /**< 温润圆角风格: 柔和雾灰底板 + 大圆角卡片 + 胶囊按钮与圆形勾选 */
};

/**
 * @brief 明暗模式
 */
enum class ThemeMode : std::uint8_t
{
    Light,
    Dark,
};

/**
 * @brief 语义强调色类别 (用于徽章 / 状态点 / 提示标签)
 */
enum class SemanticTone : std::uint8_t
{
    Primary,
    Secondary,
    Success,
    Warning,
    Danger,
    Muted,
};

/**
 * @brief 主题语义色板 (24-bit RGB 0xRRGGBB)
 */
struct ThemePalette
{
    std::uint32_t canvas;           /**< 屏幕 / 页面分组底色 */
    std::uint32_t surface;          /**< 卡片 / 列表项主表面 */
    std::uint32_t surface_elevated; /**< 浮层 / 弹窗 / 选中分段表面 */
    std::uint32_t surface_subtle;   /**< 输入框 / 次级按钮 / 轻底色填充 */
    std::uint32_t nav_bar;          /**< 顶栏 / 导航栏 / 标签栏背景 */
    std::uint32_t track;            /**< 开关关态 / 进度条 / 滑块 / 圆弧轨道 */
    std::uint32_t separator;        /**< 1px 极细分隔线 / 卡片描边 */

    std::uint32_t text_primary;     /**< 主文字 (标题 / 正文) */
    std::uint32_t text_secondary;   /**< 次级文字 (副标题 / 说明) */
    std::uint32_t text_tertiary;    /**< 弱文字 (占位符 / 禁用提示) */
    std::uint32_t text_on_accent;   /**< 强调色按钮上的文字 */

    std::uint32_t accent;           /**< 主题强调色 */
    std::uint32_t accent_soft;      /**< 柔和强调底色 (着色按钮 / 选中态底色) */
    std::uint32_t switch_active;    /**< 开关开启态主色 */

    std::uint32_t success;          /**< 成功 / 在线 */
    std::uint32_t warning;          /**< 警告 / 弱信号 */
    std::uint32_t danger;           /**< 危险 / 断开 / 删除 */

    std::uint32_t knob;             /**< 开关与滑块旋钮色 */
    std::uint32_t shadow;           /**< 轻投影色 */
    std::uint32_t keyboard_bg;      /**< 软键盘底盘 */
    std::uint32_t keyboard_key;     /**< 软键盘普通按键 */
    std::uint32_t keyboard_key_alt; /**< 软键盘功能按键 */
};

/**
 * @brief 主题几何与动效度量 (纯像素/毫秒/0~255 不透明度令牌)
 */
struct ThemeMetrics
{
    std::int32_t  radius_card;        /**< 卡片圆角 */
    std::int32_t  radius_button;      /**< 主按钮圆角 (kRadiusFull 表示胶囊圆角) */
    std::int32_t  radius_control;     /**< 输入框 / 下拉 / 控件圆角 */
    std::int32_t  radius_checkbox;    /**< 复选框圆角 (kRadiusFull 表示圆形) */

    std::int32_t  pad_screen;         /**< 屏幕内边距 */
    std::int32_t  pad_card;           /**< 卡片内边距 */
    std::int32_t  pad_btn_hor;        /**< 按钮水平内边距 */
    std::int32_t  pad_btn_ver;        /**< 按钮垂直内边距 */
    std::int32_t  pad_small;          /**< 紧凑内边距 */
    std::int32_t  pad_tiny;           /**< 极小内边距 */
    std::int32_t  pad_gap;            /**< 元素默认间距 */

    std::int32_t  border_width;       /**< 极细描边宽度 (1px) */
    std::int32_t  outline_width;      /**< 焦点环宽度 */
    std::int32_t  scrollbar_width;    /**< 滚动条宽度 */
    std::int32_t  arc_width;          /**< 圆弧 / 加载环线宽 */
    std::int32_t  knob_pad;           /**< 滑块旋钮扩展边距 */
    std::int32_t  switch_knob_inset;  /**< 开关旋钮内缩边距 (负值内缩) */

    std::int32_t  shadow_width;       /**< 卡片/旋钮轻阴影宽度 */
    std::int32_t  shadow_ofs_y;       /**< 轻阴影垂直偏移 */
    std::uint8_t  shadow_opa;         /**< 轻阴影不透明度 (0~255) */
    std::uint16_t transition_ms;      /**< 交互过渡时长 ms */
};

/* ---------------- 预置色板 (Flash 常量) ---------------- */

// 极简分组 · 浅色: 浅灰分组画布 + 纯白卡片 + 明亮蓝强调 + 鲜绿开关
inline constexpr ThemePalette kPaletteMinimalLight{
    .canvas           = 0xF2F2F7U,
    .surface          = 0xFFFFFFU,
    .surface_elevated = 0xFFFFFFU,
    .surface_subtle   = 0xE5E5EAU,
    .nav_bar          = 0xF9F9FBU,
    .track            = 0xD1D1D6U,
    .separator        = 0xD8D8DCU,

    .text_primary     = 0x1C1C1EU,
    .text_secondary   = 0x6C6C70U,
    .text_tertiary    = 0xAEAEB2U,
    .text_on_accent   = 0xFFFFFFU,

    .accent           = 0x007AFFU,
    .accent_soft      = 0xE5F1FFU,
    .switch_active    = 0x34C759U,

    .success          = 0x34C759U,
    .warning          = 0xFF9500U,
    .danger           = 0xFF3B30U,

    .knob             = 0xFFFFFFU,
    .shadow           = 0x1C1C1EU,
    .keyboard_bg      = 0xD1D5DBU,
    .keyboard_key     = 0xFFFFFFU,
    .keyboard_key_alt = 0xACB3BFU,
};

// 极简分组 · 深色: 纯黑高对比画布 + 深炭灰卡片 + 亮蓝强调 + 亮绿开关
inline constexpr ThemePalette kPaletteMinimalDark{
    .canvas           = 0x000000U,
    .surface          = 0x1C1C1EU,
    .surface_elevated = 0x2C2C2EU,
    .surface_subtle   = 0x2C2C2EU,
    .nav_bar          = 0x121214U,
    .track            = 0x3A3A3CU,
    .separator        = 0x38383AU,

    .text_primary     = 0xFFFFFFU,
    .text_secondary   = 0x98989FU,
    .text_tertiary    = 0x636366U,
    .text_on_accent   = 0xFFFFFFU,

    .accent           = 0x0A84FFU,
    .accent_soft      = 0x142A44U,
    .switch_active    = 0x30D158U,

    .success          = 0x30D158U,
    .warning          = 0xFF9F0AU,
    .danger           = 0xFF453AU,

    .knob             = 0xFFFFFFU,
    .shadow           = 0x000000U,
    .keyboard_bg      = 0x141416U,
    .keyboard_key     = 0x3A3A3CU,
    .keyboard_key_alt = 0x242426U,
};

// 温润圆角 · 浅色: 清透浅雾灰画布 + 纯白大圆角卡片 + 海洋蓝强调
inline constexpr ThemePalette kPaletteSoftLight{
    .canvas           = 0xF5F6F8U,
    .surface          = 0xFFFFFFU,
    .surface_elevated = 0xFFFFFFU,
    .surface_subtle   = 0xEEF0F4U,
    .nav_bar          = 0xFAFBFCU,
    .track            = 0xDCE0E8U,
    .separator        = 0xE6E9F0U,

    .text_primary     = 0x14171FU,
    .text_secondary   = 0x666D7AU,
    .text_tertiary    = 0x9AA2B1U,
    .text_on_accent   = 0xFFFFFFU,

    .accent           = 0x2468F2U,
    .accent_soft      = 0xE8F0FEU,
    .switch_active    = 0x2468F2U,

    .success          = 0x00B578U,
    .warning          = 0xFF7D00U,
    .danger           = 0xF53F3FU,

    .knob             = 0xFFFFFFU,
    .shadow           = 0x1A253CU,
    .keyboard_bg      = 0xE5E8EEU,
    .keyboard_key     = 0xFFFFFFU,
    .keyboard_key_alt = 0xCFD5E0U,
};

// 温润圆角 · 深色: 午夜深蓝灰画布 + 柔和暗卡片 + 亮海洋蓝强调
inline constexpr ThemePalette kPaletteSoftDark{
    .canvas           = 0x0E1117U,
    .surface          = 0x1A1E26U,
    .surface_elevated = 0x252B36U,
    .surface_subtle   = 0x262C38U,
    .nav_bar          = 0x141820U,
    .track            = 0x343B4AU,
    .separator        = 0x2C3340U,

    .text_primary     = 0xF2F4F8U,
    .text_secondary   = 0x8E96A4U,
    .text_tertiary    = 0x5E6675U,
    .text_on_accent   = 0xFFFFFFU,

    .accent           = 0x3D7EFFU,
    .accent_soft      = 0x192C52U,
    .switch_active    = 0x3D7EFFU,

    .success          = 0x18C98DU,
    .warning          = 0xFF9429U,
    .danger           = 0xFF5C5CU,

    .knob             = 0xFFFFFFU,
    .shadow           = 0x000000U,
    .keyboard_bg      = 0x141820U,
    .keyboard_key     = 0x2B3240U,
    .keyboard_key_alt = 0x1F242FU,
};

/**
 * @brief 获取指定风格与明暗模式的默认色板
 */
constexpr const ThemePalette& palette_of(ThemeStyle style, ThemeMode mode) noexcept
{
    if(style == ThemeStyle::Soft)
        return (mode == ThemeMode::Dark) ? kPaletteSoftDark : kPaletteSoftLight;
    return (mode == ThemeMode::Dark) ? kPaletteMinimalDark : kPaletteMinimalLight;
}

/**
 * @brief 将语义色类别映射到当前色板的 RGB 值
 */
constexpr std::uint32_t tone_hex(const ThemePalette& palette, SemanticTone tone) noexcept
{
    switch(tone)
    {
        case SemanticTone::Primary:
            return palette.accent;
        case SemanticTone::Secondary:
            return palette.surface_subtle;
        case SemanticTone::Success:
            return palette.success;
        case SemanticTone::Warning:
            return palette.warning;
        case SemanticTone::Danger:
            return palette.danger;
        case SemanticTone::Muted:
        default:
            return palette.text_secondary;
    }
}

/**
 * @brief 按画布宽高与风格推导自适应几何度量
 * @param style  视觉风格
 * @param width  画面宽度 (px), <= 0 时按 320 处理
 * @param height 画面高度 (px), <= 0 时按 240 处理
 * @note 兼容 240x320 / 320x240 嵌入式小屏与 480p / 720p+ 大屏
 */
constexpr ThemeMetrics metrics_for(ThemeStyle style, std::int32_t width = 320, std::int32_t height = 240) noexcept
{
    const std::int32_t hor  = (width > 0) ? width : 320;
    const std::int32_t ver  = (height > 0) ? height : 240;
    const std::int32_t span = (hor > ver) ? hor : ver;

    const bool small = (span <= 320);
    const bool large = (span >= 720);
    const bool soft  = (style == ThemeStyle::Soft);

    ThemeMetrics m{};
    if(small)
    {
        m.radius_card       = soft ? 14 : 10;
        m.radius_button     = soft ? kRadiusFull : 8;
        m.radius_control    = soft ? 10 : 8;
        m.radius_checkbox   = soft ? kRadiusFull : 6;
        m.pad_screen        = 8;
        m.pad_card          = 8;
        m.pad_btn_hor       = 12;
        m.pad_btn_ver       = 6;
        m.pad_small         = 6;
        m.pad_tiny          = 3;
        m.pad_gap           = 6;
        m.border_width      = 1;
        m.outline_width     = 2;
        m.scrollbar_width   = 3;
        m.arc_width         = soft ? 8 : 6;
        m.knob_pad          = 4;
        m.switch_knob_inset = -2;
        m.shadow_width      = 8;
        m.shadow_ofs_y      = 2;
        m.shadow_opa        = 25U;
        m.transition_ms     = 110U;
    }
    else if(!large)
    {
        m.radius_card       = soft ? 16 : 12;
        m.radius_button     = soft ? kRadiusFull : 10;
        m.radius_control    = soft ? 12 : 10;
        m.radius_checkbox   = soft ? kRadiusFull : 7;
        m.pad_screen        = 12;
        m.pad_card          = 12;
        m.pad_btn_hor       = 16;
        m.pad_btn_ver       = 9;
        m.pad_small         = 8;
        m.pad_tiny          = 4;
        m.pad_gap           = 8;
        m.border_width      = 1;
        m.outline_width     = 2;
        m.scrollbar_width   = 4;
        m.arc_width         = soft ? 10 : 8;
        m.knob_pad          = 5;
        m.switch_knob_inset = -3;
        m.shadow_width      = 12;
        m.shadow_ofs_y      = 3;
        m.shadow_opa        = 25U;
        m.transition_ms     = 130U;
    }
    else
    {
        m.radius_card       = soft ? 20 : 14;
        m.radius_button     = soft ? kRadiusFull : 12;
        m.radius_control    = soft ? 14 : 12;
        m.radius_checkbox   = soft ? kRadiusFull : 8;
        m.pad_screen        = 16;
        m.pad_card          = 16;
        m.pad_btn_hor       = 20;
        m.pad_btn_ver       = 12;
        m.pad_small         = 10;
        m.pad_tiny          = 6;
        m.pad_gap           = 10;
        m.border_width      = 1;
        m.outline_width     = 3;
        m.scrollbar_width   = 5;
        m.arc_width         = soft ? 12 : 10;
        m.knob_pad          = 6;
        m.switch_knob_inset = -3;
        m.shadow_width      = 16;
        m.shadow_ofs_y      = 4;
        m.shadow_opa        = 25U;
        m.transition_ms     = 140U;
    }
    return m;
}
} // namespace ui

#endif // UI_THEME_TOKENS_HH
