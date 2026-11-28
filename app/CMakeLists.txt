# app — 应用层 (业务任务 + UI), ESP-IDF 组件
#
# 依赖:
#   ui                     LVGL 页面骨架 / 主题 / 显示端口
#   net                    网络层
#   esp-branch-mini-tree   设备/驱动/VFS/日志/命令框架
#   freertos               任务/队列等 RTOS 原生 API
set(_app_dir "${CMAKE_CURRENT_LIST_DIR}")

idf_component_register(
    SRCS
        "${_app_dir}/src/app-thread.cc"
        "${_app_dir}/src/app-wifi.cc"
        "${_app_dir}/ui/main-windows.cc"
        "${_app_dir}/ui/wifi-control-interface/wifi-control-interface.cc"
    INCLUDE_DIRS
        "${_app_dir}/inc"
        "${_app_dir}/ui/wifi-control-interface"
        "${_app_dir}/ui"
    REQUIRES
        ui
        net
        esp-branch-mini-tree
        freertos
)
