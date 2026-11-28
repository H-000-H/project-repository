#include "ui-thread.hh"
#include "freertos/idf_additions.h"
#include "lvgl-port.hh"
#include "ui-theme.hh"
#include "page-manage.hh"
#include "page-router.hh"
#include "page-layout.hh"
#include <cstdint>
#include <new>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "wifi-control-ui.hh"

namespace app
{
    static ui::LvglPort*     s_port   = nullptr;
    static SemaphoreHandle_t xMutex   = nullptr;
    static ui::Theme*        s_theme  = nullptr;
    static ui::RootWindow*   s_window = nullptr;

    constexpr std::size_t kScreenBufferSize = 1024U * 4U; // 4KB
    alignas(64) static std::uint8_t screen_buffer[kScreenBufferSize];
    alignas(ui::LvglPort) static std::uint8_t s_port_storage[sizeof(ui::LvglPort)];

    // LVGL 锁钩子: Config 要求 void(*)()
    static void ui_lock()
    {
        if(xMutex != nullptr)
            (void)xSemaphoreTakeRecursive(xMutex, portMAX_DELAY);
    }

    static void ui_unlock()
    {
        if(xMutex != nullptr)
            (void)xSemaphoreGiveRecursive(xMutex);
    }

    UiThread::UiThread(WifiControlApi& wifi_api)
        : wifi_api_(wifi_api)
    {
    }
    UiThread::~UiThread() = default;

    bool UiThread::ui_system_init()
    {
        xMutex = xSemaphoreCreateRecursiveMutex();
        s_port = new (s_port_storage) ui::LvglPort({
            .device_label = "st7789",
            .color_format = LV_COLOR_FORMAT_RGB565,
            .buffer       = screen_buffer,
            .buffer_alt   = nullptr,           // 单缓冲填 nullptr
            .buffer_bytes = kScreenBufferSize,
            .occupy       = 10U,               // 整屏分块数
            .lock_fn      = ui_lock,
            .unlock_fn    = ui_unlock,
        });

        // LvglPort 构造内已自动调用 init(), 这里只检查 display 是否就绪, 避免重复 init
        if(s_port->display() == nullptr)
            return false;

        s_theme = ui::Theme::create({
            .display       = s_port->display(),
            .style         = ui::ThemeStyle::Minimal, // 或 ui::ThemeStyle::Soft
            .mode          = ui::ThemeMode::Light,    // 或 ui::ThemeMode::Dark
            .enable_shadow = true,                    // 刷屏吃紧时可关掉
            .enable_anim   = true,
        });
        if(s_theme == nullptr)
            return false;

        s_window = ui::RootWindow::create();
        if(s_window == nullptr)
            return false;

        s_theme->style_page_container(s_window->root());
        return true;
    }

    void UiThread::thread()
    {
        // 任务启动后内部自取 handle, 外部只读 (get)
        task_handle_ = xTaskGetCurrentTaskHandle();

        if(!ui_system_init())
        {
            task_handle_ = nullptr;
            vTaskDelete(nullptr);
            return;
        }

        ui::PageRouter router;
        WifiControlUi wifi_page(wifi_api_);
        router.push(wifi_page.page());

        last_wake_time_ = xTaskGetTickCount();
        for(;;)
        {
            const std::uint32_t wait_ms = s_port->handle();
            vTaskDelayUntil(&last_wake_time_, pdMS_TO_TICKS((wait_ms > 0U) ? wait_ms : delay_ms_));
        }
    }

    void UiThread::task_entry(void* parameter)
    {
        auto* self = static_cast<UiThread*>(parameter);
        if(self != nullptr)
            self->thread();
    }

    void UiThread::set_delay(const std::uint32_t delay_ms)
    {
        delay_ms_ = delay_ms;
    }

    void UiThread::get_delay(std::uint32_t& delay_ms) const
    {
        delay_ms = delay_ms_;
    }

    TaskHandle_t UiThread::get_task_handle() const noexcept
    {
        return task_handle_;
    }

    std::uint32_t UiThread::get_task_stack() const noexcept
    {
        return task_stack_;
    }

    const char* UiThread::get_task_name() const noexcept
    {
        return task_name_;
    }

    void UiThread::set_priority(std::uint16_t priority)
    {
        priority_ = priority;
    }

    std::uint16_t UiThread::get_priority() const noexcept
    {
        return priority_;
    }
} // namespace app
