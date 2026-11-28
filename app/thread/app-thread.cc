#include "app-thread.hh"
#include "wifi-thread.hh"
#include "ui-thread.hh"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace app
{
    // 组装点: WiFi 与 UI 都在这里挂任务并注入共享控制 API; handle 由各自 thread() 启动后内部自取, 外部只读
    void register_thread()
    {
        auto& wifi_api = WifiControlApi::instance();

        static WifiThread s_wifi(wifi_api);
        xTaskCreate(WifiThread::task_entry,
                    s_wifi.get_task_name(),
                    s_wifi.get_task_stack(),
                    &s_wifi,
                    s_wifi.get_priority(),
                    nullptr);

        static UiThread s_ui(wifi_api);
        xTaskCreate(UiThread::task_entry,
                    s_ui.get_task_name(),
                    s_ui.get_task_stack(),
                    &s_ui,
                    s_ui.get_priority(),
                    nullptr);
    }
} // namespace app
