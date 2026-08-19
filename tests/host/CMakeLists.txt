cmake_minimum_required(VERSION 3.22)

project(aqi_host_tests LANGUAGES CXX)

include(CTest)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

function(aqi_configure_host_target target)
    set_property(TARGET ${target} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${target} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_property(TARGET ${target} PROPERTY CXX_EXTENSIONS OFF)
    target_compile_options(${target} PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
        -Wvla
        -fno-exceptions
        -fno-rtti
    )
endfunction()

# CONFIGURE_DEPENDS keeps the standalone host graph current without repeating
# production source names. ESP-IDF target components use SRC_DIRS for the same
# reason; test executable entry points remain explicit and reviewable below.
file(GLOB aqi_core_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/aqi_core/src/*.cpp"
)

add_library(aqi_core_host STATIC ${aqi_core_sources})
target_include_directories(aqi_core_host PUBLIC
    ../../components/aqi_core/include
)
aqi_configure_host_target(aqi_core_host)

file(GLOB scd4x_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/scd4x/scd4x/*.cpp"
)

add_library(scd4x_host STATIC ${scd4x_sources})
target_include_directories(scd4x_host PUBLIC
    ../../drivers/scd4x/scd4x
)
target_link_libraries(scd4x_host PUBLIC aqi_core_host)
aqi_configure_host_target(scd4x_host)

add_executable(aqi_core_smoke_test core_smoke_test.cpp)
target_link_libraries(aqi_core_smoke_test PRIVATE aqi_core_host)
aqi_configure_host_target(aqi_core_smoke_test)
add_test(NAME aqi_core_smoke_test COMMAND aqi_core_smoke_test)

add_executable(aqi_pipeline_test
    aggregator_test.cpp
    attention_test.cpp
    evaluator_test.cpp
)
target_link_libraries(aqi_pipeline_test PRIVATE aqi_core_host)
aqi_configure_host_target(aqi_pipeline_test)
add_test(NAME aqi_pipeline_test COMMAND aqi_pipeline_test)

add_executable(sensor_registry_test sensor_registry_test.cpp)
target_link_libraries(sensor_registry_test PRIVATE aqi_core_host)
aqi_configure_host_target(sensor_registry_test)
add_test(NAME sensor_registry_test COMMAND sensor_registry_test)

add_executable(scd4x_protocol_test scd4x_protocol_test.cpp)
target_link_libraries(scd4x_protocol_test PRIVATE scd4x_host)
aqi_configure_host_target(scd4x_protocol_test)
add_test(NAME scd4x_protocol_test COMMAND scd4x_protocol_test)

add_executable(scd41_driver_test scd41_driver_test.cpp)
target_link_libraries(scd41_driver_test PRIVATE scd4x_host)
aqi_configure_host_target(scd41_driver_test)
add_test(NAME scd41_driver_test COMMAND scd41_driver_test)
