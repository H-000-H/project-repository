# SPDX-License-Identifier: Apache-2.0
get_filename_component(_BOARD_DIR "${CMAKE_SOURCE_DIR}/board" ABSOLUTE)

# ── 板级设备树 ────────────────────────────────────────────────────────────
set(BOARD_DTS      "${_BOARD_DIR}/dts/board.dts")   # dtc-lite 入口
set(BOARD_DTSI_DIR "${_BOARD_DIR}/dtsi")            # 片段目录 (相对 include 也在此查找)
file(GLOB MINI_TREE_BOARD_DTSI "${BOARD_DTSI_DIR}/*.dtsi")   # 改动即重跑 dtc

# ── 芯片专用 dtc 参数 ─────────────────────────────────────────────────────
if(DEFINED ENV{IDF_PATH})
    set(_idf_comp "$ENV{IDF_PATH}/components")
    foreach(_d
        "${_idf_comp}/hal/include"
        "${_idf_comp}/soc/esp32s3/include"
        "${_idf_comp}/hal/esp32s3/include"
        "${_idf_comp}/esp_rom/esp32s3/include"
        "${_idf_comp}/esp_hal_gpio/esp32s3/include"
        "${_idf_comp}/esp_hal_uart/esp32s3/include"
        "${_idf_comp}/esp_hal_gpspi/esp32s3/include"
        "${_idf_comp}/esp_hal_i2c/esp32s3/include"
        "${_idf_comp}/esp_hal_twai/esp32s3/include"
    )
        if(IS_DIRECTORY "${_d}")
            list(APPEND MINI_TREE_DTC_EXTRA_ARGS "-I${_d}")
        endif()
    endforeach()
    list(APPEND MINI_TREE_DTC_EXTRA_ARGS
        "-DCONFIG_IDF_TARGET_ESP32S3=1"
        "-DIDF_TARGET_ESP32S3=1")
endif()

# ── dtc 额外依赖 ──────────────────────────────────────────────────────────
set(MINI_TREE_DTC_EXTRA_DEPENDS ${MINI_TREE_BOARD_DTSI} "${BOARD_DTS}")
