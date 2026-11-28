# app — 应用层 (任务组装 / WiFi 业务 / UI 页面), ESP-IDF 组件
#
# 依赖:
#   ui                     LVGL 页面骨架 / 主题 / 显示端口
#   net                    网络层
#   esp-branch-mini-tree   设备/驱动/VFS/日志/命令框架 (含 ETL)
#   freertos               任务/队列等 RTOS 原生 API
set(_app_dir "${CMAKE_CURRENT_LIST_DIR}")

idf_component_register(
    SRCS
        "${_app_dir}/thread/app-thread.cc"
        "${_app_dir}/wifi/thread/wifi-thread.cc"
        "${_app_dir}/wifi/wifi-control-api/wifi-control-api.cc"
        "${_app_dir}/ui/thread/ui-thread.cc"
        "${_app_dir}/ui/wifi-control-ui/wifi-control-ui.cc"
    INCLUDE_DIRS
        "${_app_dir}/thread"
        "${_app_dir}/wifi/thread"
        "${_app_dir}/wifi/wifi-control-api"
        "${_app_dir}/ui/thread"
        "${_app_dir}/ui/wifi-control-ui"
    REQUIRES
        ui
        net
        esp-branch-mini-tree
        freertos
)
