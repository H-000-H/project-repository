#ifndef MAIN_WINDOWS_HH
#define MAIN_WINDOWS_HH
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
namespace ui
{
class MainWindows
{
public:
    MainWindows();
    ~MainWindows();

    void thread();

    // FreeRTOS 任务入口
    static void task_entry(void* parameter);
    void set_delay(const std::uint32_t delay_ms);
    void get_delay(std::uint32_t &delay_ms);
    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    void set_priority(std::uint16_t priority);
    std::uint16_t get_priority() const noexcept;
private:
    bool ui_system_init();
    TickType_t last_wake_time_ = xTaskGetTickCount();
    std::uint32_t delay_ms_ = 5U;
    const char* task_name_ = "main-windows";
    TaskHandle_t task_handle_ = nullptr;
    std::uint16_t priority_ = 5U;
    const std::uint32_t task_stack_ = 8192U;
};
}
#endif
