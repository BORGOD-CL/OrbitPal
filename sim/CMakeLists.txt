cmake_minimum_required(VERSION 3.16)
project(qw_sim C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# LVGL 9.2.2 源码复用固件工程已安装的库（pio pkg install -e watch 产物）
set(LVGL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/.pio/libdeps/watch/lvgl"
    CACHE PATH "LVGL 9.2.2 source root")
if(NOT EXISTS "${LVGL_ROOT}/lvgl.h")
    message(FATAL_ERROR "LVGL not found at ${LVGL_ROOT}; run: cd firmware && pio pkg install -e watch")
endif()

find_package(SDL2 REQUIRED CONFIG HINTS /opt/homebrew/lib/cmake/SDL2)

file(GLOB_RECURSE LVGL_SOURCES "${LVGL_ROOT}/src/*.c")
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC
    "${LVGL_ROOT}"
    "${CMAKE_CURRENT_SOURCE_DIR}"   # sim/lv_conf.h（先于固件 src/lv_conf.h）
    ${SDL2_INCLUDE_DIRS})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_link_libraries(lvgl PUBLIC SDL2::SDL2)

# 直接编译固件原文件，不复制不修改
add_executable(qw_sim
    main.cpp
    display_sim.cpp
    ../firmware/src/ui_dial.cpp
    ../firmware/src/ui_standby.cpp
    ../firmware/src/ui_themewall.cpp
    ../firmware/src/theme.cpp
    ../firmware/src/theme_store.cpp
    ../firmware/src/frame_parse.cpp
    ../firmware/src/assets_pack.cpp
    ../firmware/src/settings_store.cpp
    ../firmware/src/power_policy.cpp
    ../firmware/src/ui_settings.cpp
    ../firmware/src/meta_store.cpp
    ../firmware/src/ui_boot.cpp
    ../firmware/src/ui_coach.cpp
    ../firmware/src/newyear_window.cpp
    ../firmware/src/ui_newyear.cpp
    ../firmware/src/font_clock_80.c
    ../firmware/src/font_cjk_16.c
    ../firmware/src/font_cjk_24.c
    ../firmware/src/font_cjk_36.c)
target_include_directories(qw_sim PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../firmware/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party")
target_link_libraries(qw_sim PRIVATE lvgl)
option(WATCH_CODEX "Build Codex display" OFF)
if(WATCH_CODEX)
    target_compile_definitions(qw_sim PRIVATE WATCH_CODEX)
endif()
