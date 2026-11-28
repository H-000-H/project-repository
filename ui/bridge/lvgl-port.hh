/**
 * @file lvgl-port.hh
 * @author H-000-H
 * @brief LVGL(v9) 屏适配: 设备/窗口/刷屏 + LVGL display 一体
 * @note 只持有缓冲指针, 内存由顶层在 lv_init/构造之前建好 (静态数组, 零堆);
 *       类不分配也不释放缓冲
 *
 * @par 完整路线
 * 1. 顶层 (main / ui_start, 早于 lv_init 与构造):
 *    - 建静态绘制缓冲 (单缓冲一块; 双缓冲两块)
 *    - 建 alignas(LvglPort) 的静态存储, 用 placement new 构造本类
 * 2. 构造 → init():
 *    - device_find_by_label(label) → device_open
 *    - device_ioctl(DISPLAY_CMD_GET_INFO) 取 width / height / format
 *      —— 分辨率唯一真值源是驱动
 *    - 校验 format 与 Config::color_format 一致, 不一致 → MINI_ERR_NOTSUPP
 *    - set_window(0, 0, w-1, h-1)
 *    - slice_bytes(): 整屏 / occupy, 4 字节对齐, 上限 = buffer_bytes
 *    - lv_init() + lv_tick_set_cb(mini_time_ms) (未初始化才做)
 *    - lv_display_create(w, h) → set_user_data(this) / color_format /
 *      flush_cb / buffers → 首个 display 设为默认
 * 3. 运行期刷屏:
 *    - LVGL 渲染 → flush_entry(静态回调)
 *    - lv_display_get_user_data() 找回 this → flush_frame
 *    - 屏内坐标 + 窗口偏移 → display_draw_arg
 *    - device_ioctl(DISPLAY_CMD_FLUSH) → 面板驱动
 *    - 结尾必须 lv_display_flush_ready(), 否则界面卡死
 * 4. apply_window(): 运行期改窗口 → 重算 slice → set_resolution + set_buffers
 *    → invalidate 屏幕 (只能在 UI 任务、非刷屏回调里调)
 * 5. 析构: lv_display_delete + device_close; 绘制缓冲归顶层, 本类不释放
 *
 * @code
 * // main / ui_start() 里, 早于构造 (缓冲大小由顶层按面板与内存自行决定):
 * alignas(4) static std::uint8_t lcd_buf[16384];
 * alignas(4) static std::uint8_t lcd_buf2[16384]; // 双缓冲才要
 * alignas(ui::LvglPort) static std::uint8_t port_storage[sizeof(ui::LvglPort)];
 * ui::LvglPort* port = nullptr;
 *
 * port = new (port_storage) ui::LvglPort({
 *     .device_label = "lcd",
 *     .buffer       = lcd_buf,
 *     .buffer_alt   = lcd_buf2,   // 不要双缓冲就不填
 *     .buffer_bytes = sizeof(lcd_buf),
 * });
 * @endcode
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef LVGL_PORT_HPP
#define LVGL_PORT_HPP
#include "device.h"
#include "display_drv.h"
#include "lvgl.h"
#include <cstddef>
#include <cstdint>

namespace ui
{
/* ---------------- 常量 ---------------- */
inline constexpr const char* kTag = "display";

/**
 * @brief LVGL 屏适配
 */
class LvglPort
{
public:
    /* ---------------- 配置 ---------------- */
    struct Config
    {
        const char*       device_label     = nullptr;                /**< 显示设备 label */
        lv_color_format_t color_format     = LV_COLOR_FORMAT_RGB565; /**< LVGL 像素格式 */
        std::uint8_t*     buffer           = nullptr;                /**< 绘制缓冲 (必需, 顶层建) */
        std::uint8_t*     buffer_alt       = nullptr;                /**< 第二块缓冲 (非空 = 双缓冲) */
        std::uint32_t     buffer_bytes     = 0U;                     /**< 每块缓冲字节数 (必需, 顶层按屏自定) */
        std::uint16_t     occupy           = 1U;                     /**< 整屏分几块刷 (0 → 1) */
        std::uint32_t     flush_timeout_ms = 0U;                     /**< 刷新超时 ms (0 = 驱动默认) */
        void (*lock_fn)()                  = nullptr;                /**< 加锁钩子 (空 = 不加锁) */
        void (*unlock_fn)()                = nullptr;                /**< 解锁钩子 (空 = 不加锁) */
    };

    /* ---------------- 构造 / 析构 ---------------- */
    explicit LvglPort(const Config& config); // 构造即初始化; 失败只记日志, 可再调 init()
    ~LvglPort();

    LvglPort(const LvglPort&) = delete;
    LvglPort& operator=(const LvglPort&) = delete;
    LvglPort(LvglPort&&) = delete;
    LvglPort& operator=(LvglPort&&) = delete;

    /* ---------------- UI 锁 ---------------- */
    /**
     * @brief 加锁: 调用 Config::lock_fn; 钩子为空时是空操作
     * @note 互斥量由钩子实现自己持有 (静态/全局), 本类不认识 RTOS
     */
    void lock() noexcept;

    /**
     * @brief 解锁: 调用 Config::unlock_fn; 钩子为空时是空操作
     */
    void unlock() noexcept;

    /**
     * @brief 作用域锁: 构造加锁, 析构解锁
     * @code auto guard = ui::LvglPort::LockGuard(port); @endcode
     */
    class LockGuard
    {
    public:
        explicit LockGuard(LvglPort& port) noexcept
            : port_(port)
        {
            port_.lock();
        }
        ~LockGuard() noexcept { port_.unlock(); }

        LockGuard(const LockGuard&) = delete;
        LockGuard& operator=(const LockGuard&) = delete;
    private:
        LvglPort& port_;
    };

    /* ---------------- 初始化 / 窗口 ---------------- */
    /**
     * @brief 拉起整块屏: 开设备 + 要窗口 + 建 display + 挂回调 + 交缓冲
     * @note 幂等; 失败回滚
     */
    int init();

    /**
     * @brief 运行期改窗口: 重算单帧长度 + 通知 LVGL 新分辨率/缓冲
     * @return MINI_ERR_INVAL 窗口非法; MINI_ERR_NOTSUPP 缓冲装不下
     * @note 只能在 UI 任务、非刷屏回调里调
     */
    int apply_window(std::uint16_t x1, std::uint16_t y1, std::uint16_t x2, std::uint16_t y2);

    /* ---------------- 运行 ---------------- */
    /**
     * @brief UI 循环单步: 加锁 → lv_timer_handler() → 解锁
     * @return 下次调用间隔 ms (LVGL 的返回值)
     * @note UI 任务里循环调用; 内部已套 Config 的锁钩子, 外部不用再锁
     */
    std::uint32_t handle() noexcept;

    /* ---------------- 查询 ---------------- */
    lv_display_t* display() const { return disp_; }

    // 窗口宽
    std::uint16_t width() const { return static_cast<std::uint16_t>(x_end_ - x_start_ + 1U); }

    // 窗口高
    std::uint16_t height() const { return static_cast<std::uint16_t>(y_end_ - y_start_ + 1U); }

private:
    /* ---------------- 内部类型 ---------------- */
    /** @brief 色号 → (位宽 / 驱动格式 / 渲染模式); valid = false 表示不支持 */
    struct FormatInfo
    {
        lv_color_format_t        color_format  = LV_COLOR_FORMAT_RGB565;
        std::uint8_t             bpp           = 0U;
        std::uint8_t             driver_format = 0U;
        lv_display_render_mode_t render_mode   = LV_DISPLAY_RENDER_MODE_PARTIAL;
        bool                     valid         = false;
    };

    static FormatInfo format_info(lv_color_format_t cf);

    /* ---------------- 内部实现 ---------------- */
    /**
     * @brief 设面板窗口(闭区间, 绝对坐标): 内部排序 + 校验
     * @return false = 非法, 成员保持原值
     */
    bool set_window(std::uint16_t x1, std::uint16_t y1, std::uint16_t x2, std::uint16_t y2);

    // 整屏字节数 (位宽 < 8 时向上取整)
    std::size_t capacity_bytes() const;

    // 开设备 + 向驱动要窗口 (只给 init 用, 免得出现"开了但没建屏"的半状态)
    int open_panel();

    /**
     * @brief 单帧长度: 全屏刷 = 整屏, 分块刷 = 整屏 / occupy, 4 字节对齐
     * @return 0 = 全屏刷装不下(已打日志); 分块刷装不下只夹到容量, LVGL 自己拆帧
     */
    std::uint32_t slice_bytes() const;

    // LVGL flush 入口(init 里挂上): 结尾必须 flush_ready, 否则界面卡死
    static void flush_entry(lv_display_t* display, const lv_area_t* area, std::uint8_t* px_map);

    // 每帧: 填 arg_ → DISPLAY_CMD_FLUSH → 驱动
    int flush_frame(lv_display_t* display, const lv_area_t* area, std::uint8_t* px_map);

    /* ---------------- 成员 ---------------- */
    // 设备 / display
    FormatInfo        format_            = {};                // 色号解析结果
    ::device*         device_ptr_        = nullptr;           // 面板 device
    lv_display_t*     disp_              = nullptr;           // LVGL display (init 里建)
    display_draw_arg  arg_               = {};                // 每帧 ioctl 入参

    // 窗口 (闭区间, 面板绝对坐标)
    std::uint16_t     x_start_           = 0U;
    std::uint16_t     y_start_           = 0U;
    std::uint16_t     x_end_             = 0U;
    std::uint16_t     y_end_             = 0U;

    // 参数
    std::uint8_t      color_depth_       = 16U;               // 像素位宽 bit
    std::uint32_t     flush_timeout_ms_  = 0U;                // 刷新超时 ms (0 = 驱动默认)
    std::uint16_t     occupy_            = 1U;                // 整屏分几块刷 (0 → 1)
    std::uint32_t     slice_bytes_       = 0U;                // 单帧长度, init 里算

    // 状态 / 缓冲
    bool              opened_            = false;             // 是否已 open 并拿到窗口
    std::uint8_t*     buffer_            = nullptr;           // 绘制缓冲 (调用方提供)
    std::uint8_t*     buffer_alt_        = nullptr;           // 第二块缓冲 (非空 = 双缓冲)
    std::uint32_t     buffer_bytes_      = 0U;                // 每块缓冲字节数 (由调用方提供)
    void (*lock_fn_)()                   = nullptr;           // 加锁钩子 (空 = 不加锁)
    void (*unlock_fn_)()                 = nullptr;           // 解锁钩子 (空 = 不加锁)
};
} // namespace ui

#endif // LVGL_PORT_HPP
