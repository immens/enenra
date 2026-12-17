cmake_minimum_required(VERSION 3.22)
project(enenra-display-simulator LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(LVGL_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../managed_components/lvgl__lvgl" CACHE PATH
    "Pinned LVGL source directory resolved by the ESP-IDF Component Manager")
if(NOT EXISTS "${LVGL_SOURCE_DIR}/lvgl.h")
    message(FATAL_ERROR "LVGL source is absent; run ./tools/idf.sh reconfigure first")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

set(CONFIG_LV_BUILD_DEMOS OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(CONFIG_LV_USE_THORVG_INTERNAL OFF CACHE BOOL "" FORCE)
set(LV_BUILD_CONF_PATH "${CMAKE_CURRENT_LIST_DIR}/lv_conf.h" CACHE PATH "" FORCE)
add_subdirectory("${LVGL_SOURCE_DIR}" lvgl EXCLUDE_FROM_ALL)
target_link_libraries(lvgl PRIVATE PkgConfig::SDL2)

set(project_root "${CMAKE_CURRENT_LIST_DIR}/../..")
set(token_output "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(token_source "${project_root}/firmware/presentation/design_tokens/tokens.json")
set(token_generator "${project_root}/tools/generate-design-tokens.py")
set(token_header "${token_output}/include/enenra/ui/design_tokens.h")
add_custom_command(
    OUTPUT "${token_header}"
    COMMAND "${Python3_EXECUTABLE}" "${token_generator}" --source "${token_source}" --output "${token_output}"
    DEPENDS "${token_source}" "${token_generator}"
    COMMENT "Generating display-simulator design tokens"
    VERBATIM
)

add_executable(enenra-display-simulator
    "main.cpp"
    "diagnostics_fixture.cpp"
    "${project_root}/firmware/presentation/display/display/display_ui.cpp"
    "${project_root}/firmware/presentation/display/display/display_diagnostics_ui.cpp"
    "${project_root}/firmware/presentation/display/display/status_heading_font.c"
    "${project_root}/firmware/presentation/display/display/status_text_font.c"
    "${project_root}/firmware/presentation/display/display/status_value_font.c"
    "${project_root}/firmware/presentation/display/display/wifi_passphrase_font.c"
    "${token_header}"
)
target_include_directories(enenra-display-simulator PRIVATE
    "${project_root}/firmware/presentation/display/include"
    "${project_root}/firmware/presentation/environment_summary/include"
    "${project_root}/firmware/services/weather_service/include"
    "${project_root}/firmware/core/enenra_core/include"
    "${token_output}/include"
)
target_link_libraries(enenra-display-simulator PRIVATE lvgl PkgConfig::SDL2)
include("${project_root}/firmware/tests/host/profile.cmake")
enenra_set_host_profile(enenra-display-simulator 9)
include("${project_root}/firmware/presentation/icons/icons.cmake")
enenra_add_icons(enenra-display-simulator)
target_compile_options(enenra-display-simulator PRIVATE
    -Wall
    -Wextra
    -Werror
    -Wvla
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)
