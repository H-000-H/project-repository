#ifndef UI_THREAD_HH
#define UI_THREAD_HH
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "wifi-control-api.hh"

namespace app
{
/**
 * @brief UI 线程: 负责初始化显示端口 / 主题 / 根窗口 / 路由, 靠静态二值信号量阻塞唤醒刷新 LVGL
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

    // 外部事件唤醒 UI 线程 (任务上下文 / 中断上下文)
    void notify() noexcept;
    void notify_from_isr(BaseType_t* higher_priority_task_woken = nullptr) noexcept;

    // 当前由 LVGL handle() 决定的下一次信号量等待超时 (ms, 只读)
    std::uint32_t get_wake_timeout() const noexcept;

    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    void set_priority(std::uint16_t priority);
    std::uint16_t get_priority() const noexcept;

private:
    bool ui_system_init();
    static void on_wifi_sample_ready(void* ctx);

    WifiControlApi&     wifi_api_;
    StaticSemaphore_t   wake_sem_buf_{};
    SemaphoreHandle_t   wake_sem_        = nullptr;
    std::uint32_t       wake_timeout_ms_ = 0U;
    const char*         task_name_       = "ui-thread";
    TaskHandle_t        task_handle_     = nullptr;
    std::uint16_t       priority_        = 5U;
    const std::uint32_t task_stack_      = 8192U;
};
} // namespace app
#endif
