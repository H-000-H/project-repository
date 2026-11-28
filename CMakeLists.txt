cmake_minimum_required(VERSION 3.22)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 板级注入: 设备树 (board/dts + board/dtsi) 与 ESP32-S3 专属 dtc 参数。
set(MINI_TREE_BOARD_PORT "${CMAKE_CURRENT_LIST_DIR}/board_port.cmake")

# 组件目录:
#   board                — ESP32-S3 板级 HAL (全部 hal_* strong 实现)
#   app                  — 应用层 (业务任务)
#   esp-branch-mini-tree — 本地 ESP 分支 mini-tree 仓 (组件名 = 目录名)
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/board"
    "${CMAKE_CURRENT_LIST_DIR}/app"
    "${CMAKE_CURRENT_LIST_DIR}/net"
    "${CMAKE_CURRENT_LIST_DIR}/../../../../lib/esp-branch-mini-tree"
    "${CMAKE_CURRENT_LIST_DIR}/ui"
    "${CMAKE_CURRENT_LIST_DIR}/../../../../lib/lvgl"    
)

project(wifi-rounter)
