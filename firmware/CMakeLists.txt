cmake_minimum_required(VERSION 3.22)

set(PROJECT_VER "0.1.0-dev")
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/drivers"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/diagnostics"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/network"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/web"
)

# ESP-IDF's legacy minimal-build dependency discovery runs before Kconfig is
# imported into component CMake scopes. Read the authoritative sdkconfig input
# early so an optional service can remove its complete component graph instead
# of requiring a second user-facing build flag.
function(enenra_kconfig_symbol_enabled symbol result)
    # Apply defaults first and an existing generated/user sdkconfig last, matching
    # ESP-IDF precedence. A stale sdkconfig may not contain a newly introduced
    # symbol, in which case the applicable defaults must still select its graph.
    if(DEFINED SDKCONFIG_DEFAULTS)
        set(configuration_files ${SDKCONFIG_DEFAULTS})
    else()
        set(configuration_files "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
    endif()
    if(DEFINED SDKCONFIG)
        if(EXISTS "${SDKCONFIG}")
            list(APPEND configuration_files "${SDKCONFIG}")
        endif()
    elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig")
        list(APPEND configuration_files "${CMAKE_CURRENT_LIST_DIR}/sdkconfig")
    endif()

    set(enabled FALSE)
    foreach(configuration_file IN LISTS configuration_files)
        if(NOT IS_ABSOLUTE "${configuration_file}")
            set(configuration_file "${CMAKE_CURRENT_LIST_DIR}/${configuration_file}")
        endif()
        if(EXISTS "${configuration_file}")
            file(STRINGS "${configuration_file}" assignments
                REGEX "^(CONFIG_${symbol}=y|# CONFIG_${symbol} is not set)$")
            foreach(assignment IN LISTS assignments)
                if(assignment STREQUAL "CONFIG_${symbol}=y")
                    set(enabled TRUE)
                else()
                    set(enabled FALSE)
                endif()
            endforeach()
        endif()
    endforeach()
    set(${result} ${enabled} PARENT_SCOPE)
endfunction()

enenra_kconfig_symbol_enabled(ENENRA_SERVICE_NETWORK ENENRA_NETWORK_COMPONENT_GRAPH)
set(ENENRA_NETWORK_COMPONENT_GRAPH ${ENENRA_NETWORK_COMPONENT_GRAPH} CACHE INTERNAL
    "Early network component-graph selection derived from Kconfig inputs" FORCE)
enenra_kconfig_symbol_enabled(ENENRA_SERVICE_WEB_STATUS ENENRA_WEB_STATUS_COMPONENT_GRAPH)
set(ENENRA_WEB_STATUS_COMPONENT_GRAPH ${ENENRA_WEB_STATUS_COMPONENT_GRAPH} CACHE INTERNAL
    "Early Web-status component-graph selection derived from Kconfig inputs" FORCE)
# Legacy component discovery evaluates component CMake files in a child process before the
# generated Kconfig variables exist there. Export the already derived selectors so optional
# target adapters can also become explicit main-component dependencies in that same pass.
set(ENV{ENENRA_NETWORK_COMPONENT_GRAPH} ${ENENRA_NETWORK_COMPONENT_GRAPH})
set(ENV{ENENRA_WEB_STATUS_COMPONENT_GRAPH} ${ENENRA_WEB_STATUS_COMPONENT_GRAPH})
if(ENENRA_NETWORK_COMPONENT_GRAPH)
    set(COMPONENTS main network)
endif()
if(ENENRA_WEB_STATUS_COMPONENT_GRAPH)
    list(APPEND COMPONENTS web)
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(enenra)

if(CONFIG_ENENRA_SERVICE_NETWORK AND NOT ENENRA_NETWORK_COMPONENT_GRAPH)
    message(FATAL_ERROR "Network Kconfig is enabled but its early component graph is disabled")
elseif(NOT CONFIG_ENENRA_SERVICE_NETWORK AND ENENRA_NETWORK_COMPONENT_GRAPH)
    message(FATAL_ERROR "Network Kconfig is disabled but its early component graph is enabled")
endif()
if(CONFIG_ENENRA_SERVICE_WEB_STATUS AND NOT ENENRA_WEB_STATUS_COMPONENT_GRAPH)
    message(FATAL_ERROR "Web-status Kconfig is enabled but its early component graph is disabled")
elseif(NOT CONFIG_ENENRA_SERVICE_WEB_STATUS AND ENENRA_WEB_STATUS_COMPONENT_GRAPH)
    message(FATAL_ERROR "Web-status Kconfig is disabled but its early component graph is enabled")
endif()
