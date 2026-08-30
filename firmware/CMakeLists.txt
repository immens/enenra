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
