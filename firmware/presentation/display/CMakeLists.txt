idf_component_register(
    SRC_DIRS "display"
    INCLUDE_DIRS "include"
    REQUIRES environment_summary lvgl trend_history network_service system_time weather_service mqtt_telemetry
)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(token_source "${CMAKE_CURRENT_LIST_DIR}/../design_tokens/tokens.json")
set(token_generator "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate-design-tokens.py")
set(token_output "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(token_header "${token_output}/include/enenra/ui/design_tokens.h")
add_custom_command(
    OUTPUT "${token_header}"
    COMMAND "${Python3_EXECUTABLE}" "${token_generator}" --source "${token_source}" --output "${token_output}"
    DEPENDS "${token_source}" "${token_generator}"
    COMMENT "Generating display design tokens"
    VERBATIM
)
add_custom_target(enenra_display_tokens DEPENDS "${token_header}")
add_dependencies(${COMPONENT_LIB} enenra_display_tokens)
target_include_directories(${COMPONENT_LIB} PRIVATE "${token_output}/include")

include("${CMAKE_CURRENT_LIST_DIR}/../icons/icons.cmake")
enenra_add_icons(${COMPONENT_LIB})

set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

target_compile_options(${COMPONENT_LIB} PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20>
    -Wall
    -Wextra
    -Werror
    -Wvla
    -Wframe-larger-than=1024
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
)
