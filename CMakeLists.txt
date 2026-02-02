cmake_minimum_required(VERSION 3.16.0)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32_4848s040_first_start)

# Make LVGL pick up the project's lv_conf.h regardless of where the LVGL component lives.
idf_build_set_property(COMPILE_DEFINITIONS "LV_CONF_PATH=\"${CMAKE_CURRENT_LIST_DIR}/lv_conf.h\"" APPEND)

# Workaround for a GCC warning triggered inside ESP-IDF when building with debug flags.
# GCC can emit false-positive maybe-uninitialized in ESP-IDF's i2c_master.c, which then breaks
# debug builds when -Werror is enabled.
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=maybe-uninitialized" APPEND)
