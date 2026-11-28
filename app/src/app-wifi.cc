#include "app-wifi.hh"

namespace app
{
    Wifi::Wifi()
    {
        // 默认路由配置: 需要改 SSID / 密码时直接改这里
        config_ =
        {
            .mode = net::WifiRouter::Mode::STA_AP,
            .sta  =
            {
            .ssid     = "upstream-ssid",
            .password = "12345678",
            },
            .ap   =
            {
            .ssid         = "wifi-rounter",
            .password     = "12345678",
            .max_link_num = 4,
            },
        };
        config_set_ = true;
    }

    void Wifi::task_entry(void* parameter)
    {
        auto* self = static_cast<Wifi*>(parameter);
        if(self != nullptr)
            self->thread();
    }

    bool Wifi::wifi_system_init()
    {
        if(!config_set_)
            return false;

        net::WifiRouter::start(config_);
        return true;
    }

    void Wifi::thread()
    {
        // 任务启动后内部自取 handle, 外部只读 (get)
        task_handle_ = xTaskGetCurrentTaskHandle();

        if(!wifi_system_init())
        {
            task_handle_ = nullptr;
            vTaskDelete(nullptr);
            return;
        }

        // 路由器是事件驱动的, 任务体只做周期巡检
        last_wake_time_ = xTaskGetTickCount();
        for(;;)
            vTaskDelayUntil(&last_wake_time_, pdMS_TO_TICKS(delay_ms_));
    }

    TaskHandle_t Wifi::get_task_handle() const noexcept
    {
        return task_handle_;
    }

    std::uint32_t Wifi::get_task_stack() const noexcept
    {
        return task_stack_;
    }

    const char* Wifi::get_task_name() const noexcept
    {
        return task_name_;
    }

    std::uint16_t Wifi::get_priority() const noexcept
    {
        return priority_;
    }

    void Wifi::set_priority(std::uint16_t priority)
    {
        priority_ = priority;
    }
} // namespace app
