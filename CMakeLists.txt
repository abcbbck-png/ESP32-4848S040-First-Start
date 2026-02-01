cmake_minimum_required(VERSION 3.16.0)

# PlatformIO uses `src/` for sources, while ESP-IDF expects `main/` by default.
# Adding it here makes the project buildable both via PlatformIO and `idf.py`.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/src")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32_4848s040_first_start)

# Make LVGL pick up the project's lv_conf.h regardless of where the LVGL component lives.
idf_build_set_property(COMPILE_DEFINITIONS "LV_CONF_PATH=\"${CMAKE_CURRENT_LIST_DIR}/lv_conf.h\"" APPEND)

# Workaround for a GCC warning triggered inside ESP-IDF when building with debug flags.
# PlatformIO debug builds enable -Werror=all; GCC can emit false-positive maybe-uninitialized
# in ESP-IDF's i2c_master.c, which then breaks the Pre-Debug task.
idf_build_set_property(COMPILE_OPTIONS "-Wno-error=maybe-uninitialized" APPEND)
