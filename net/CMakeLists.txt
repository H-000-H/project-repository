# net — 网络组件 
set(_net_dir "${CMAKE_CURRENT_LIST_DIR}")

idf_component_register(
    SRCS
        "${_net_dir}/wifi/wifi-router.cc"
    INCLUDE_DIRS
        "${_net_dir}/wifi"
    REQUIRES
        freertos
        esp_wifi
        esp_event
        esp_netif
        esp_timer
)
