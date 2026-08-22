cmake_minimum_required(VERSION 3.22)

project(aqi_host_tests LANGUAGES CXX)

include(CTest)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(AQI_HOST_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(AQI_HOST_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    message(FATAL_ERROR
        "AQI_HOST_SANITIZERS requires a supported Clang or GCC host compiler"
    )
endif()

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

    if(AQI_HOST_SANITIZERS)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-sanitize-recover=undefined
            -fno-omit-frame-pointer
            -g
        )
        target_link_options(${target} PRIVATE
            -fsanitize=address,undefined
        )
    endif()
endfunction()

add_library(aqi_doctest INTERFACE)
target_include_directories(aqi_doctest SYSTEM INTERFACE
    third_party/doctest/include
)
target_compile_definitions(aqi_doctest INTERFACE
    DOCTEST_CONFIG_NO_EXCEPTIONS
)

add_library(aqi_doctest_main STATIC support/doctest_main.cpp)
target_link_libraries(aqi_doctest_main PUBLIC aqi_doctest)
aqi_configure_host_target(aqi_doctest_main)

# CONFIGURE_DEPENDS keeps the standalone host graph current without repeating
# production source names. ESP-IDF target components use SRC_DIRS for the same
# reason; test executable entry points remain explicit in the subsystem files.
file(GLOB aqi_core_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/aqi_core/src/*.cpp"
)

add_library(aqi_core_host STATIC ${aqi_core_sources})
target_include_directories(aqi_core_host PUBLIC
    ../../components/aqi_core/include
)
target_compile_definitions(aqi_core_host PUBLIC
    AQI_PROFILE_SENSOR_PROVIDER_COUNT=5
    AQI_PROFILE_SENSOR_DRIVER_COUNT=5
    AQI_PROFILE_SENSOR_ENDPOINT_COUNT=6
    AQI_PROFILE_SENSOR_SOURCE_COUNT=21
    AQI_PROFILE_DRIVER_INPUT_COUNT=3
    AQI_PROFILE_ACCEPTED_INVENTORY_COUNT=5
)
aqi_configure_host_target(aqi_core_host)

add_library(rgb_status_host STATIC
    ../../components/rgb_status/rgb_status/rgb_status.cpp
)
target_include_directories(rgb_status_host PUBLIC
    ../../components/rgb_status/include
)
target_link_libraries(rgb_status_host PUBLIC aqi_core_host)
aqi_configure_host_target(rgb_status_host)

add_library(ssd1306_summary_host STATIC
    ../../components/ssd1306_summary/ssd1306_summary/ssd1306_summary.cpp
)
target_include_directories(ssd1306_summary_host PUBLIC
    ../../components/ssd1306_summary/include
)
target_link_libraries(ssd1306_summary_host PUBLIC aqi_core_host)
aqi_configure_host_target(ssd1306_summary_host)

file(GLOB sensirion_i2c_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../components/sensirion_i2c/src/*.cpp"
)

add_library(sensirion_i2c_host STATIC ${sensirion_i2c_sources})
target_include_directories(sensirion_i2c_host PUBLIC
    ../../components/sensirion_i2c/include
)
aqi_configure_host_target(sensirion_i2c_host)

file(GLOB scd4x_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/scd4x/scd4x/*.cpp"
)

add_library(scd4x_host STATIC ${scd4x_sources})
target_include_directories(scd4x_host PUBLIC
    ../../drivers/scd4x/scd4x
    ../../drivers/scd4x/include
)
target_link_libraries(scd4x_host PUBLIC aqi_core_host sensirion_i2c_host)
aqi_configure_host_target(scd4x_host)

file(GLOB scd30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/scd30/scd30/*.cpp"
)

add_library(scd30_host STATIC ${scd30_sources})
target_include_directories(scd30_host PUBLIC
    ../../drivers/scd30/scd30
    ../../drivers/scd30/include
)
target_link_libraries(scd30_host PUBLIC aqi_core_host sensirion_i2c_host)
aqi_configure_host_target(scd30_host)

file(GLOB bme280_bmp280_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/bme280_bmp280/bme280_bmp280/*.cpp"
)

add_library(bme280_bmp280_host STATIC ${bme280_bmp280_sources})
target_include_directories(bme280_bmp280_host PUBLIC
    ../../drivers/bme280_bmp280/bme280_bmp280
    ../../drivers/bme280_bmp280/include
)
target_link_libraries(bme280_bmp280_host PUBLIC aqi_core_host)
aqi_configure_host_target(bme280_bmp280_host)

file(GLOB sgp30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sgp30/sgp30/*.cpp"
)

add_library(sgp30_host STATIC ${sgp30_sources})
target_include_directories(sgp30_host PUBLIC
    ../../drivers/sgp30/sgp30
    ../../drivers/sgp30/include
)
target_link_libraries(sgp30_host PUBLIC aqi_core_host sensirion_i2c_host)
aqi_configure_host_target(sgp30_host)

file(GLOB sps30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sps30/sps30/*.cpp"
)

add_library(sps30_host STATIC ${sps30_sources})
target_include_directories(sps30_host PUBLIC
    ../../drivers/sps30/sps30
    ../../drivers/sps30/include
)
target_link_libraries(sps30_host PUBLIC aqi_core_host sensirion_i2c_host)
aqi_configure_host_target(sps30_host)

add_subdirectory(core)
add_subdirectory(components/rgb_status)
add_subdirectory(components/ssd1306_summary)
add_subdirectory(components/sensirion_i2c)
add_subdirectory(drivers/bme280_bmp280)
add_subdirectory(drivers/scd4x)
add_subdirectory(drivers/scd30)
add_subdirectory(drivers/sgp30)
add_subdirectory(drivers/sps30)
