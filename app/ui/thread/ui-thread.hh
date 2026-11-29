#ifndef UI_THREAD_HH
#define UI_THREAD_HH
#include <atomic>
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi-control-api.hh"

namespace app
{
/**
 * @brief UI 线程 32 位事件位图 配合 FreeRTOS 任务通知 eSetBits
 */
enum class UiEvent : std::uint32_t
{
    None       = 0U,
    WifiSample = 1U << 0, /**< WiFi 网络采样与状态更新 */
    Touch      = 1U << 1, /**< 触摸事件 */
    Key        = 1U << 2, /**< 按键 / 编码器事件 */
    SysStatus  = 1U << 3, /**< 系统状态 (电量 / 时间等) */
    Refresh    = 1U << 4, /**< 强制重绘 / 主题变更 */
    All        = 0xFFFFFFFFU,
};

constexpr UiEvent operator|(UiEvent a, UiEvent b) noexcept
{
    return static_cast<UiEvent>(static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b));
}

constexpr bool has_event(std::uint32_t mask, UiEvent ev) noexcept
{
    return (mask & static_cast<std::uint32_t>(ev)) != 0U;
}

/**
 * @brief UI 线程: 负责初始化显示端口 / 主题 / 根窗口 / 路由, 靠 32 位任务通知位图唤醒并按位分发
 * @note handle 与 wake_timeout 均由 thread() 内部维护, 外部只读
 */
class UiThread
{
public:
    explicit UiThread(WifiControlApi& wifi_api = WifiControlApi::instance());
    ~UiThread();

    void thread();

    // FreeRTOS 任务入口
    static void task_entry(void* parameter);

    // 投递事件位唤醒 UI 线程 (任务上下文 / 中断上下文, 支持多路事件位或组合)
    void post_event(UiEvent event) noexcept;
    void post_event_from_isr(UiEvent event, BaseType_t* higher_priority_task_woken = nullptr) noexcept;

    // 当前由 LVGL handle() 决定的下一次等待超时 (ms, 只读)
    std::uint32_t get_wake_timeout() const noexcept;

    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    void set_priority(std::uint16_t priority);
    std::uint16_t get_priority() const noexcept;

private:
    bool ui_system_init();
    static void on_wifi_sample_ready(void* ctx);

    WifiControlApi&            wifi_api_;
    std::atomic<TaskHandle_t>  task_handle_{nullptr};
    std::uint32_t              wake_timeout_ms_ = 0U;
    const char*                task_name_       = "ui-thread";
    std::uint16_t              priority_        = 5U;
    const std::uint32_t        task_stack_      = 8192U;
};
} // namespace app
#endif
