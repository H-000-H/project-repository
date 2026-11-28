#ifndef APP_WIFI_HH
#define APP_WIFI_HH
#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi-router.hh"

namespace app
{
/**
 * @brief WiFi 任务: 直接继承 net::WifiRouter, 只补任务外壳
 * @note 配置 / SSID / 密码都在本类内; handle 由 start() 建任务时内部保存
 */
class Wifi : public net::WifiRouter
{
public:
    Wifi();
    ~Wifi() = default;

    // FreeRTOS 任务入口
    static void task_entry(void* parameter);

    // 建 FreeRTOS 任务 (重复调用只建一次), handle 内部保存
    bool start();

    // 任务主循环
    void thread();

    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    std::uint16_t get_priority() const noexcept;
    void set_priority(std::uint16_t priority);

private:
    bool wifi_system_init();

    TickType_t          last_wake_time_ = xTaskGetTickCount();
    std::uint32_t       delay_ms_       = 1000U;
    const char*         task_name_      = "wifi";
    TaskHandle_t        task_handle_    = nullptr;
    std::uint16_t       priority_       = 4U;
    std::uint32_t       task_stack_     = 4096U;

    net::WifiRouter::Config config_     = {};
    bool                    config_set_ = false;
};
} // namespace app
#endif
