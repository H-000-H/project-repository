#include "lvgl_port.hh"
#include "ui-theme.hh"
#include "page-manage.hh"
#include "page_router.hh"
#include "page-layout.hh"
#include <cstdint>
#include <new>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
namespace ui 
{
    static ui::LvglPort*   s_port   = nullptr;
    static SemaphoreHandle_t xMutex = nullptr;
    static ui::Theme*      s_theme  = nullptr;
    static ui::RootWindow* s_window = nullptr;
    constexpr size_t kScreenBufferSize = 1024*4;/*4kb*/
    alignas(64) static std::uint8_t screen_buffer[kScreenBufferSize];
    alignas(ui::LvglPort) static std::uint8_t s_port_storage[sizeof(ui::LvglPort)];/*lvgl port storage*/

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

    void ui_init()
    {
        xMutex = xSemaphoreCreateRecursiveMutex();
        s_port = new (s_port_storage) LvglPort({
            .device_label = "lcd",
            .color_format = LV_COLOR_FORMAT_RGB565,
            .buffer       = screen_buffer,
            .buffer_alt   = nullptr,           // 单缓冲填 nullptr
            .buffer_bytes = kScreenBufferSize,
            .occupy       = 10U,                  // 整屏分块数
            .lock_fn      = ui_lock,
            .unlock_fn    = ui_unlock,
        });

        s_theme = ui::Theme::create({
            .display       = s_port->display(),
            .style         = ui::ThemeStyle::Minimal, // 或 ui::ThemeStyle::Soft
            .mode          = ui::ThemeMode::Light,    // 或 ui::ThemeMode::Dark
            .enable_shadow = true,                    // 刷屏吃紧时可关掉
            .enable_anim   = true,
        });

        s_window = ui::RootWindow::create();
        s_theme->style_page_container(s_window->root());
    }
}