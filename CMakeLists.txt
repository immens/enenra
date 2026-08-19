cmake_minimum_required(VERSION 3.22)

set(PROJECT_VER "0.1.0-dev")
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/drivers")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(esp32_aqi_station)
