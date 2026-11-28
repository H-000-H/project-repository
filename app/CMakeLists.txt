# app — 应用层 (业务任务), ESP-IDF 组件
#
# 依赖:
#   esp-branch-mini-tree  设备/驱动/VFS/日志/命令框架 (OS 后端为 FreeRTOS)
#   freertos              任务/队列等 RTOS 原生 API
#   esp_wifi              WiFi 驱动 (app_wifi.cc 直接引用 esp_wifi.h)
set(_app_dir "${CMAKE_CURRENT_LIST_DIR}")

idf_component_register(
    SRCS
        "${_app_dir}/inc/app_thread.cc"
        "${_app_dir}/inc/app_wifi.cc"
        "${_app_dir}/ui/main-windows.cc"
        "${_app_dir}/ui/wifi-control-interface/wifi-control-interface.cc"
    INCLUDE_DIRS
        "${_app_dir}/inc"
        "${_app_dir}/ui/wifi-control-interface"
        "${_app_dir}/ui"
    REQUIRES
        ui
        esp-branch-mini-tree
        freertos
        esp_wifi
        esp_event
        esp_netif
        esp_timer
)
