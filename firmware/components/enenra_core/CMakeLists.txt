idf_component_register(
    SRC_DIRS "src"
    INCLUDE_DIRS "include"
)

function(enenra_sum_driver_capacity suffix output_variable)
    get_cmake_property(all_variables VARIABLES)
    list(FILTER all_variables INCLUDE REGEX "^CONFIG_ENENRA_CAPACITY_[A-Z0-9_]+_${suffix}$")

    set(total 0)
    foreach(variable IN LISTS all_variables)
        if(NOT "${${variable}}" MATCHES "^[0-9]+$")
            message(FATAL_ERROR "${variable} must be a non-negative integer, got '${${variable}}'")
        endif()
        math(EXPR total "${total} + ${${variable}}")
    endforeach()
    set(${output_variable} "${total}" PARENT_SCOPE)
endfunction()

enenra_sum_driver_capacity("PROVIDERS" enenra_sensor_provider_count)
enenra_sum_driver_capacity("INSTANCES" enenra_sensor_driver_count)
enenra_sum_driver_capacity("ENDPOINTS" enenra_sensor_endpoint_count)
enenra_sum_driver_capacity("SOURCES" enenra_sensor_source_count)
enenra_sum_driver_capacity("INPUTS" enenra_driver_input_count)
enenra_sum_driver_capacity("INVENTORY_DEVICES" enenra_accepted_inventory_count)
enenra_sum_driver_capacity("SETTINGS" enenra_configuration_setting_count)
enenra_sum_driver_capacity("SETTING_BYTES" enenra_configuration_value_byte_count)

target_compile_definitions(${COMPONENT_LIB} PUBLIC
    ENENRA_PROFILE_SENSOR_PROVIDER_COUNT=${enenra_sensor_provider_count}
    ENENRA_PROFILE_SENSOR_DRIVER_COUNT=${enenra_sensor_driver_count}
    ENENRA_PROFILE_SENSOR_ENDPOINT_COUNT=${enenra_sensor_endpoint_count}
    ENENRA_PROFILE_SENSOR_SOURCE_COUNT=${enenra_sensor_source_count}
    ENENRA_PROFILE_DRIVER_INPUT_COUNT=${enenra_driver_input_count}
    ENENRA_PROFILE_ACCEPTED_INVENTORY_COUNT=${enenra_accepted_inventory_count}
    ENENRA_PROFILE_CONFIGURATION_SETTING_COUNT=${enenra_configuration_setting_count}
    ENENRA_PROFILE_CONFIGURATION_VALUE_BYTE_COUNT=${enenra_configuration_value_byte_count}
)

set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

target_compile_options(${COMPONENT_LIB} PRIVATE
    -std=gnu++20
    -Wall
    -Wextra
    -Werror
    -Wvla
    -Wframe-larger-than=1024
    -fno-exceptions
    -fno-rtti
)
