#include "app-thread.hh"
#include "app-wifi.hh"
#include "main-windows.hh"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
namespace app 
{

    // 组装点: UI 与 Wifi 都在这里挂任务; handle 由各自 thread() 启动后内部自取, 外部只读
    void register_thread()
    {
        static Wifi s_wifi;
        xTaskCreate(Wifi::task_entry,
                    s_wifi.get_task_name(),
                    s_wifi.get_task_stack(),
                    &s_wifi,
                    s_wifi.get_priority(),
                    nullptr);

        static ui::MainWindows s_window;
        xTaskCreate(ui::MainWindows::task_entry,
                    s_window.get_task_name(),
                    s_window.get_task_stack(),
                    &s_window,
                    s_window.get_priority(),
                    nullptr);
    }
}


