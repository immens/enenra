idf_component_register(
    SRC_DIRS "src"
    INCLUDE_DIRS "include"
)

function(aqi_sum_driver_capacity suffix output_variable)
    get_cmake_property(all_variables VARIABLES)
    list(FILTER all_variables INCLUDE REGEX "^CONFIG_AQI_CAPACITY_[A-Z0-9_]+_${suffix}$")

    set(total 0)
    foreach(variable IN LISTS all_variables)
        if(NOT "${${variable}}" MATCHES "^[0-9]+$")
            message(FATAL_ERROR "${variable} must be a non-negative integer, got '${${variable}}'")
        endif()
        math(EXPR total "${total} + ${${variable}}")
    endforeach()
    set(${output_variable} "${total}" PARENT_SCOPE)
endfunction()

aqi_sum_driver_capacity("PROVIDERS" aqi_sensor_provider_count)
aqi_sum_driver_capacity("INSTANCES" aqi_sensor_driver_count)
aqi_sum_driver_capacity("ENDPOINTS" aqi_sensor_endpoint_count)
aqi_sum_driver_capacity("SOURCES" aqi_sensor_source_count)
aqi_sum_driver_capacity("INPUTS" aqi_driver_input_count)
aqi_sum_driver_capacity("INVENTORY_DEVICES" aqi_accepted_inventory_count)

target_compile_definitions(${COMPONENT_LIB} PUBLIC
    AQI_PROFILE_SENSOR_PROVIDER_COUNT=${aqi_sensor_provider_count}
    AQI_PROFILE_SENSOR_DRIVER_COUNT=${aqi_sensor_driver_count}
    AQI_PROFILE_SENSOR_ENDPOINT_COUNT=${aqi_sensor_endpoint_count}
    AQI_PROFILE_SENSOR_SOURCE_COUNT=${aqi_sensor_source_count}
    AQI_PROFILE_DRIVER_INPUT_COUNT=${aqi_driver_input_count}
    AQI_PROFILE_ACCEPTED_INVENTORY_COUNT=${aqi_accepted_inventory_count}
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
