#ifndef UI_THREAD_HH
#define UI_THREAD_HH
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi-control-api.hh"

namespace app
{
/**
 * @brief UI 线程: 负责初始化显示端口 / 主题 / 根窗口 / 路由并驱动 LVGL 刷新循环
 * @note handle 由 thread() 启动后内部保存, 外部只读
 */
class UiThread
{
public:
    explicit UiThread(WifiControlApi& wifi_api = WifiControlApi::instance());
    ~UiThread();

    void thread();

    // FreeRTOS 任务入口
    static void task_entry(void* parameter);

    void set_delay(const std::uint32_t delay_ms);
    void get_delay(std::uint32_t& delay_ms) const;

    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    void set_priority(std::uint16_t priority);
    std::uint16_t get_priority() const noexcept;

private:
    bool ui_system_init();

    WifiControlApi&     wifi_api_;
    TickType_t          last_wake_time_ = 0;
    std::uint32_t       delay_ms_       = 5U;
    const char*         task_name_      = "ui-thread";
    TaskHandle_t        task_handle_    = nullptr;
    std::uint16_t       priority_       = 5U;
    const std::uint32_t task_stack_     = 8192U;
};
} // namespace app
#endif
