cmake_minimum_required(VERSION 3.16)

# 固件版本号单一来源：version.txt -> PROJECT_VER -> esp_app_desc
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/version.txt" PROJECT_VER LIMIT_COUNT 1)
string(STRIP "${PROJECT_VER}" PROJECT_VER)
if(NOT PROJECT_VER)
    set(PROJECT_VER "0.0.0-dev")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32_voice)