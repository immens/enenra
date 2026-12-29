cmake_minimum_required(VERSION 3.22)

set(PROJECT_VER "0.1.0-dev")
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/core"
    "${CMAKE_CURRENT_LIST_DIR}/shared"
    "${CMAKE_CURRENT_LIST_DIR}/services"
    "${CMAKE_CURRENT_LIST_DIR}/presentation"
    "${CMAKE_CURRENT_LIST_DIR}/evaluators"
    "${CMAKE_CURRENT_LIST_DIR}/drivers"
    "${CMAKE_CURRENT_LIST_DIR}/drivers/common"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/diagnostics"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/mqtt_adapter"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/network"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/web"
)

set(COMPONENTS main network web)

set(ENENRA_DIAGNOSTIC_LOG_TAGS "" CACHE STRING
    "Compile INFO/DEBUG diagnostics for comma-separated project tags, or all")
if(ENENRA_DIAGNOSTIC_LOG_TAGS)
    if(NOT ENENRA_DIAGNOSTIC_LOG_TAGS MATCHES "^[a-z][a-z0-9_]*(,[a-z][a-z0-9_]*)*$")
        message(FATAL_ERROR
            "ENENRA_DIAGNOSTIC_LOG_TAGS must be comma-separated lowercase identifiers")
    endif()
    if(ENENRA_DIAGNOSTIC_LOG_TAGS MATCHES "(^|,)all(,|$)" AND
       NOT ENENRA_DIAGNOSTIC_LOG_TAGS STREQUAL "all")
        message(FATAL_ERROR "The all diagnostic selector cannot be combined with other tags")
    endif()
endif()

function(enenra_configure_component target)
    set_target_properties(${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS ON)
    target_compile_options(${target} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20>
        -Wall -Wextra -Werror -Wvla -Wframe-larger-than=1024
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
        $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    )
endfunction()

function(enenra_enable_diagnostic_logging component_target)
    if(ENENRA_DIAGNOSTIC_LOG_TAGS)
        # Only project components containing ESP_LOG call sites compile diagnostic levels. Applying
        # this directory-wide would also retain every ESP-IDF subsystem's INFO/DEBUG call sites.
        target_compile_definitions(${component_target} PRIVATE
            ENENRA_DIAGNOSTIC_LOG_TAGS="${ENENRA_DIAGNOSTIC_LOG_TAGS}"
            LOG_LOCAL_LEVEL=ESP_LOG_DEBUG
        )
    endif()
endfunction()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(enenra)

# Only the SNTP client needs to discard DNS completions across stop/start.
# Keep the SDK resolver and every other DNS caller unchanged.
idf_component_get_property(enenra_lwip_dir lwip COMPONENT_DIR)
idf_component_get_property(enenra_lwip_target lwip COMPONENT_LIB)
set_property(SOURCE "${enenra_lwip_dir}/lwip/src/apps/sntp/sntp.c"
    TARGET_DIRECTORY ${enenra_lwip_target} APPEND PROPERTY COMPILE_DEFINITIONS
    dns_gethostbyname=enenra_sntp_resolve)

# Generate the image timestamp only when a project-owned image input or the configured
# build graph changes. This keeps a no-op build reproducible while replacing ESP-IDF's
# incrementally stale esp_app_desc compilation timestamp.
set(enenra_image_build_inputs)
foreach(enenra_source_root core drivers evaluators main presentation services shared)
    file(GLOB_RECURSE enenra_source_inputs CONFIGURE_DEPENDS LIST_DIRECTORIES false
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.c"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.cmake"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.csv"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.h"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.json"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.mjs"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.svg"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/*.yml"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/CMakeLists.txt"
        "${CMAKE_CURRENT_LIST_DIR}/${enenra_source_root}/Kconfig*"
    )
    list(FILTER enenra_source_inputs EXCLUDE REGEX "/node_modules/")
    list(APPEND enenra_image_build_inputs ${enenra_source_inputs})
endforeach()
file(GLOB_RECURSE enenra_web_build_inputs CONFIGURE_DEPENDS LIST_DIRECTORIES false
    "${CMAKE_CURRENT_LIST_DIR}/web/src/*"
    "${CMAKE_CURRENT_LIST_DIR}/web/scripts/*"
)
foreach(enenra_optional_source_mapping
        "CONFIG_ENENRA_DRIVER_BME280_BMP280:drivers/bme280_bmp280"
        "CONFIG_ENENRA_DRIVER_BMP58X:drivers/bmp58x"
        "CONFIG_ENENRA_DRIVER_SCD30:drivers/scd30"
        "CONFIG_ENENRA_DRIVER_SCD4X:drivers/scd4x"
        "CONFIG_ENENRA_DRIVER_SGP30:drivers/sgp30"
        "CONFIG_ENENRA_DRIVER_SGP4X:drivers/sgp4x"
        "CONFIG_ENENRA_DRIVER_SFA4X:drivers/sfa4x"
        "CONFIG_ENENRA_DRIVER_SHT4X:drivers/sht4x"
        "CONFIG_ENENRA_DRIVER_SPS30:drivers/sps30"
        "CONFIG_ENENRA_DRIVER_VEML7700:drivers/veml7700")
    string(REPLACE ":" ";" enenra_optional_source_fields
        "${enenra_optional_source_mapping}")
    list(GET enenra_optional_source_fields 0 enenra_optional_source_flag)
    list(GET enenra_optional_source_fields 1 enenra_optional_source_root)
    if(NOT ${enenra_optional_source_flag})
        list(FILTER enenra_image_build_inputs EXCLUDE REGEX
            ".*/${enenra_optional_source_root}/.*\\.(c|cpp|h)$")
    endif()
endforeach()
idf_build_get_property(enenra_sdkconfig SDKCONFIG)
idf_build_get_property(enenra_sdkconfig_defaults SDKCONFIG_DEFAULTS)
list(APPEND enenra_image_build_inputs
    ${enenra_web_build_inputs}
    "${CMAKE_CURRENT_LIST_DIR}/../brand/favicon.svg"
    "${CMAKE_CURRENT_LIST_DIR}/../brand/mark-reverse.svg"
    "${CMAKE_CURRENT_LIST_DIR}/../brand/horizontal-reverse.svg"
    "${CMAKE_CURRENT_LIST_DIR}/../tools/generate-design-tokens.py"
    "${CMAKE_CURRENT_LIST_DIR}/../tools/generate-icons.py"
    "${CMAKE_CURRENT_LIST_DIR}/../tools/generate-time-zone-table.py"
    "${CMAKE_CURRENT_LIST_DIR}/web/.npmrc"
    "${CMAKE_CURRENT_LIST_DIR}/web/index.html"
    "${CMAKE_CURRENT_LIST_DIR}/web/package-lock.json"
    "${CMAKE_CURRENT_LIST_DIR}/web/package.json"
    "${CMAKE_CURRENT_LIST_DIR}/web/tsconfig.json"
    "${CMAKE_CURRENT_LIST_DIR}/web/vite.config.ts"
    "${CMAKE_CURRENT_LIST_FILE}"
    "${CMAKE_CURRENT_LIST_DIR}/dependencies.lock"
    "${CMAKE_CURRENT_LIST_DIR}/partitions.csv"
    ${enenra_sdkconfig_defaults}
    "${enenra_sdkconfig}"
    "${CMAKE_BINARY_DIR}/build.ninja"
)
list(REMOVE_DUPLICATES enenra_image_build_inputs)

set(enenra_build_timestamp_directory "${CMAKE_BINARY_DIR}/generated")
set(enenra_build_timestamp_header
    "${enenra_build_timestamp_directory}/enenra_build_timestamp.h")
set(enenra_build_timestamp_script
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/diagnostics/generate_build_timestamp.cmake")
if(NOT EXISTS "${enenra_build_timestamp_header}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DOUTPUT_FILE=${enenra_build_timestamp_header}"
                -P "${enenra_build_timestamp_script}"
        RESULT_VARIABLE enenra_build_timestamp_seed_result
    )
    if(NOT enenra_build_timestamp_seed_result EQUAL 0)
        message(FATAL_ERROR "Failed to seed the Enenra image timestamp header")
    endif()
endif()
add_custom_command(
    OUTPUT "${enenra_build_timestamp_header}"
    COMMAND "${CMAKE_COMMAND}" "-DOUTPUT_FILE=${enenra_build_timestamp_header}"
            -P "${enenra_build_timestamp_script}"
    DEPENDS "${enenra_build_timestamp_script}" ${enenra_image_build_inputs}
    COMMENT "Generating Enenra image build timestamp"
    VERBATIM
)
add_custom_target(enenra_build_timestamp DEPENDS "${enenra_build_timestamp_header}")
idf_component_get_property(enenra_diagnostics_component diagnostics COMPONENT_LIB)
add_dependencies(${enenra_diagnostics_component} enenra_build_timestamp)
target_include_directories(${enenra_diagnostics_component}
    PRIVATE "${enenra_build_timestamp_directory}")

# Keep LVGL's fixed 64 KiB object pool out of scarce internal SRAM. This affects only the one
# zero-initialized pool array; draw buffers are placed explicitly by the target display adapter.
idf_component_get_property(lvgl_component lvgl__lvgl COMPONENT_LIB)
target_compile_options(${lvgl_component} PRIVATE
    "SHELL:-include ${CMAKE_CURRENT_LIST_DIR}/main/platform/display/lvgl_target_config.h"
)
