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
    static ui::LvglPort*     s_port                 = nullptr;
    static SemaphoreHandle_t s_recursive_mutex      = nullptr;
    static ui::Theme*        s_theme                = nullptr;
    static ui::RootWindow*   s_window               = nullptr;

    constexpr std::size_t kScreenBufferSize = 1024U * 4U; // 4KB
    alignas(64) static std::uint8_t screen_buffer[kScreenBufferSize];
#ifdef DOUBLE_BUFFER
    alignas(64) static std::uint8_t screen_buffer_alt[kScreenBufferSize];
#endif
    alignas(ui::LvglPort) static std::uint8_t s_port_storage[sizeof(ui::LvglPort)];

    // LVGL 锁钩子: Config 要求 void(*)()
    static void ui_lock()
    {
        if(s_recursive_mutex != nullptr)
            (void)xSemaphoreTakeRecursive(s_recursive_mutex, portMAX_DELAY);
    }

    static void ui_unlock()
    {
        if(s_recursive_mutex != nullptr)
            (void)xSemaphoreGiveRecursive(s_recursive_mutex);
    }

    UiThread::UiThread(WifiControlApi& wifi_api)
        : wifi_api_(wifi_api)
    {
    }

    UiThread::~UiThread()
    {
        wifi_api_.set_sample_wake_cb(nullptr, nullptr);
    }

    void UiThread::post_event(UiEvent event) noexcept
    {
        const TaskHandle_t handle = task_handle_.load(std::memory_order_acquire);
        const auto         bits   = static_cast<std::uint32_t>(event);
        if((handle != nullptr) && (bits != 0U))
            (void)xTaskNotify(handle, bits, eSetBits);
    }

    void UiThread::post_event_from_isr(UiEvent event, BaseType_t* higher_priority_task_woken) noexcept
    {
        const TaskHandle_t handle = task_handle_.load(std::memory_order_acquire);
        const auto         bits   = static_cast<std::uint32_t>(event);
        if((handle != nullptr) && (bits != 0U))
            (void)xTaskNotifyFromISR(handle, bits, eSetBits, higher_priority_task_woken);
    }

    void UiThread::on_wifi_sample_ready(void* ctx)
    {
        auto* self = static_cast<UiThread*>(ctx);
        if(self != nullptr)
            self->post_event(UiEvent::WifiSample);
    }

    bool UiThread::ui_system_init()
    {
        s_recursive_mutex = xSemaphoreCreateRecursiveMutex();
        s_port = new (s_port_storage) ui::LvglPort({
            .device_label = "st7789",
            .color_format = LV_COLOR_FORMAT_RGB565,
            .buffer       = screen_buffer,
#ifdef DOUBLE_BUFFER
            .buffer_alt   = screen_buffer_alt,
#else
            .buffer_alt   = nullptr,           // 单缓冲填 nullptr
#endif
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
        task_handle_.store(xTaskGetCurrentTaskHandle(), std::memory_order_release);

        if(!ui_system_init())
        {
            task_handle_.store(nullptr, std::memory_order_release);
            vTaskDelete(nullptr);
            return;
        }

        ui::PageRouter router;
        WifiControlUi wifi_page(wifi_api_);
        router.push(wifi_page.page());

        // 注册 WiFi 采样到达唤醒钩子: 新状态一到即置位 UiEvent::WifiSample 唤醒 UI
        wifi_api_.set_sample_wake_cb(&UiThread::on_wifi_sample_ready, this);

        // 首帧先消费一次可能已在队列中的初始采样
        std::uint32_t pending = static_cast<std::uint32_t>(UiEvent::WifiSample);
        for(;;)
        {
            if(has_event(pending, UiEvent::WifiSample))
            {
                ui::LvglPort::LockGuard guard(*s_port);
                wifi_page.poll_samples();
            }

            if(has_event(pending, UiEvent::Refresh))
            {
                ui::LvglPort::LockGuard guard(*s_port);
                lv_obj_invalidate(lv_display_get_screen_active(s_port->display()));
            }

            wake_timeout_ms_ = s_port->handle();

            TickType_t wait_ticks = portMAX_DELAY;
            if(wake_timeout_ms_ != LV_NO_TIMER_READY)
            {
                const TickType_t ticks = pdMS_TO_TICKS(wake_timeout_ms_);
                wait_ticks             = (ticks > 0U) ? ticks : 1U;
            }

            pending = 0U;
            (void)xTaskNotifyWait(0U, static_cast<std::uint32_t>(UiEvent::All), &pending, wait_ticks);
        }
    }

    void UiThread::task_entry(void* parameter)
    {
        auto* self = static_cast<UiThread*>(parameter);
        if(self != nullptr)
            self->thread();
    }

    std::uint32_t UiThread::get_wake_timeout() const noexcept
    {
        return wake_timeout_ms_;
    }

    TaskHandle_t UiThread::get_task_handle() const noexcept
    {
        return task_handle_.load(std::memory_order_acquire);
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
