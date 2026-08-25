cmake_minimum_required(VERSION 3.22)

set(PROJECT_VER "0.1.0-dev")
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/drivers"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/diagnostics"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/network"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/web"
)

set(COMPONENTS main network web)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(enenra)
