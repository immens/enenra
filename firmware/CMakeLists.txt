cmake_minimum_required(VERSION 3.22)

set(PROJECT_VER "0.1.0-dev")
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/drivers"
    "${CMAKE_CURRENT_LIST_DIR}/main/platform/network"
)

# ESP-IDF's legacy minimal-build dependency discovery runs before Kconfig is
# imported into component CMake scopes. Read the authoritative sdkconfig input
# early so an optional service can remove its complete component graph instead
# of requiring a second user-facing build flag.
function(enenra_kconfig_symbol_enabled symbol result)
    if(DEFINED SDKCONFIG)
        if(EXISTS "${SDKCONFIG}")
            set(configuration_files "${SDKCONFIG}")
        elseif(DEFINED SDKCONFIG_DEFAULTS)
            set(configuration_files ${SDKCONFIG_DEFAULTS})
        else()
            set(configuration_files "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
        endif()
    elseif(EXISTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig")
        set(configuration_files "${CMAKE_CURRENT_LIST_DIR}/sdkconfig")
    elseif(DEFINED SDKCONFIG_DEFAULTS)
        set(configuration_files ${SDKCONFIG_DEFAULTS})
    else()
        set(configuration_files "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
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
if(ENENRA_NETWORK_COMPONENT_GRAPH)
    set(COMPONENTS main network)
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
idf_build_set_property(MINIMAL_BUILD ON)
project(enenra)

if(CONFIG_ENENRA_SERVICE_NETWORK AND NOT ENENRA_NETWORK_COMPONENT_GRAPH)
    message(FATAL_ERROR "Network Kconfig is enabled but its early component graph is disabled")
elseif(NOT CONFIG_ENENRA_SERVICE_NETWORK AND ENENRA_NETWORK_COMPONENT_GRAPH)
    message(FATAL_ERROR "Network Kconfig is disabled but its early component graph is enabled")
endif()
