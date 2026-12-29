cmake_minimum_required(VERSION 3.22)

project(enenra_host_tests LANGUAGES C CXX)

include(CTest)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(ENENRA_HOST_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(ENENRA_HOST_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    message(FATAL_ERROR
        "ENENRA_HOST_SANITIZERS requires a supported Clang or GCC host compiler"
    )
endif()

function(enenra_configure_host_target target)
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

    if(ENENRA_HOST_SANITIZERS)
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

add_library(enenra_doctest INTERFACE)
target_include_directories(enenra_doctest SYSTEM INTERFACE
    third_party/doctest/include
)
target_compile_definitions(enenra_doctest INTERFACE
    DOCTEST_CONFIG_NO_EXCEPTIONS
)

add_library(enenra_doctest_main STATIC support/doctest_main.cpp)
target_link_libraries(enenra_doctest_main PUBLIC enenra_doctest)
enenra_configure_host_target(enenra_doctest_main)

# CONFIGURE_DEPENDS keeps the standalone host graph current without repeating
# production source names. ESP-IDF target components use SRC_DIRS for the same
# reason; test executable entry points remain explicit in the subsystem files.
file(GLOB enenra_core_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../core/enenra_core/src/*.cpp"
)

add_library(enenra_core_host STATIC ${enenra_core_sources})
target_include_directories(enenra_core_host PUBLIC
    ../../core/enenra_core/include
    PRIVATE ../../shared/binary_codec/include
)
include("${CMAKE_CURRENT_LIST_DIR}/profile.cmake")
enenra_set_host_profile(enenra_core_host 8)
enenra_configure_host_target(enenra_core_host)

file(GLOB absolute_humidity_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../evaluators/absolute_humidity/absolute_humidity/*.cpp"
)
add_library(absolute_humidity_host STATIC ${absolute_humidity_sources})
target_include_directories(absolute_humidity_host PUBLIC
    ../../evaluators/absolute_humidity/include
)
target_link_libraries(absolute_humidity_host PUBLIC enenra_core_host)
enenra_configure_host_target(absolute_humidity_host)

file(GLOB json_codec_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../shared/json_codec/json_codec/*.cpp"
)
add_library(json_codec_host STATIC ${json_codec_sources})
target_include_directories(json_codec_host PUBLIC
    ../../shared/json_codec/include
)
target_link_libraries(json_codec_host PRIVATE enenra_core_host)
enenra_configure_host_target(json_codec_host)

file(GLOB mqtt_telemetry_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../presentation/mqtt_telemetry/mqtt_telemetry/*.cpp"
)
add_library(mqtt_telemetry_host STATIC ${mqtt_telemetry_sources})
target_include_directories(mqtt_telemetry_host PUBLIC
    ../../presentation/mqtt_telemetry/include
)
target_link_libraries(mqtt_telemetry_host PUBLIC
    enenra_core_host
    json_codec_host
)
enenra_configure_host_target(mqtt_telemetry_host)

file(GLOB owner_auth_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/owner_auth/owner_auth/*.cpp"
)

add_library(owner_auth_host STATIC ${owner_auth_sources})
target_include_directories(owner_auth_host PUBLIC
    ../../services/owner_auth/include
)
target_include_directories(owner_auth_host PRIVATE
    ../../services/owner_auth/owner_auth
)
target_link_libraries(owner_auth_host PUBLIC enenra_core_host)
enenra_configure_host_target(owner_auth_host)

add_library(brightness_host STATIC
    ../../presentation/brightness/brightness/brightness.cpp
    ../../presentation/brightness/brightness/brightness_configuration.cpp
)
target_include_directories(brightness_host PUBLIC ../../presentation/brightness/include)
target_link_libraries(brightness_host PUBLIC enenra_core_host)
enenra_configure_host_target(brightness_host)

add_library(rgb_status_host STATIC
    ../../presentation/rgb_status/rgb_status/rgb_status.cpp
)
target_include_directories(rgb_status_host PUBLIC
    ../../presentation/rgb_status/include
)
target_link_libraries(rgb_status_host PUBLIC enenra_core_host brightness_host)
enenra_configure_host_target(rgb_status_host)

file(GLOB environment_summary_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../presentation/environment_summary/environment_summary/*.cpp"
)
add_library(environment_summary_host STATIC ${environment_summary_sources})
target_include_directories(environment_summary_host PUBLIC
    ../../presentation/environment_summary/include
)
target_link_libraries(environment_summary_host PUBLIC enenra_core_host)
enenra_configure_host_target(environment_summary_host)

add_library(display_main_host STATIC
    ../../presentation/display/display/display_main_projector.cpp
    ../../presentation/display/display/display_diagnostics_projector.cpp
)
target_include_directories(display_main_host PUBLIC
    ../../presentation/display/include
)
target_link_libraries(display_main_host PUBLIC
    enenra_core_host
    environment_summary_host
    trend_history_host
    network_service_host system_time_host weather_service_host mqtt_telemetry_host
)
enenra_configure_host_target(display_main_host)

file(GLOB network_service_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/network_service/network_service/*.cpp"
)

add_library(network_service_host STATIC ${network_service_sources})
target_include_directories(network_service_host PUBLIC
    ../../services/network_service/include
    PRIVATE ../../shared/binary_codec/include
)
target_link_libraries(network_service_host PUBLIC enenra_core_host)
enenra_configure_host_target(network_service_host)

set(time_zone_generated "${CMAKE_CURRENT_BINARY_DIR}/generated/time_zone_catalog.cpp")
add_custom_command(
    OUTPUT "${time_zone_generated}"
    COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate-time-zone-table.py"
        --input "${CMAKE_CURRENT_LIST_DIR}/../../services/system_time/data/iana_posix_tz.csv"
        --output "${time_zone_generated}"
    DEPENDS
        "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate-time-zone-table.py"
        "${CMAKE_CURRENT_LIST_DIR}/../../services/system_time/data/iana_posix_tz.csv"
    VERBATIM
)
file(GLOB system_time_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/system_time/system_time/*.cpp"
)
add_library(system_time_host STATIC ${system_time_sources} "${time_zone_generated}")
target_include_directories(system_time_host PUBLIC
    ../../services/system_time/include
)
target_link_libraries(system_time_host PUBLIC enenra_core_host)
enenra_configure_host_target(system_time_host)

file(GLOB system_location_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/system_location/system_location/*.cpp"
)
add_library(system_location_host STATIC ${system_location_sources})
target_include_directories(system_location_host PUBLIC
    ../../services/system_location/include
)
target_link_libraries(system_location_host PUBLIC enenra_core_host)
enenra_configure_host_target(system_location_host)

file(GLOB weather_service_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/weather_service/weather_service/*.cpp"
    "${CMAKE_CURRENT_LIST_DIR}/../../services/weather_service/weather_service/providers/*.cpp"
)
add_library(weather_service_host STATIC ${weather_service_sources})
target_include_directories(weather_service_host PUBLIC
    ../../services/weather_service/include
)
target_link_libraries(weather_service_host PUBLIC
    enenra_core_host
    json_codec_host
    system_location_host
    system_time_host
)
enenra_configure_host_target(weather_service_host)

file(GLOB trend_history_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../services/trend_history/trend_history/*.cpp"
)

add_library(trend_history_host STATIC ${trend_history_sources})
target_include_directories(trend_history_host PUBLIC
    ../../services/trend_history/include
)
target_link_libraries(trend_history_host PUBLIC enenra_core_host)
enenra_configure_host_target(trend_history_host)

file(GLOB web_status_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../presentation/web_status/web_status/*.cpp"
)

add_library(web_status_host STATIC ${web_status_sources})
target_include_directories(web_status_host PUBLIC
    ../../presentation/web_status/include
)
target_link_libraries(web_status_host PUBLIC
    enenra_core_host
    environment_summary_host
    json_codec_host
    network_service_host
    owner_auth_host
    mqtt_telemetry_host
    system_location_host
    system_time_host
    trend_history_host
    weather_service_host
)
enenra_configure_host_target(web_status_host)

file(GLOB sensirion_i2c_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/common/sensirion_i2c/src/*.cpp"
)

add_library(sensirion_i2c_host STATIC ${sensirion_i2c_sources})
target_link_libraries(sensirion_i2c_host PUBLIC enenra_core_host)
target_include_directories(sensirion_i2c_host PUBLIC
    ../../drivers/common/sensirion_i2c/include
)
enenra_configure_host_target(sensirion_i2c_host)

file(GLOB scd4x_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/scd4x/scd4x/*.cpp"
)

add_library(scd4x_host STATIC ${scd4x_sources})
target_include_directories(scd4x_host PUBLIC
    ../../drivers/scd4x/scd4x
    ../../drivers/scd4x/include
)
target_link_libraries(scd4x_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(scd4x_host)

file(GLOB sht4x_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sht4x/sht4x/*.cpp"
)

add_library(sht4x_host STATIC ${sht4x_sources})
target_include_directories(sht4x_host PUBLIC
    ../../drivers/sht4x/sht4x
    ../../drivers/sht4x/include
)
target_link_libraries(sht4x_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(sht4x_host)

file(GLOB sfa4x_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sfa4x/sfa4x/*.cpp"
)
add_library(sfa4x_host STATIC ${sfa4x_sources})
target_include_directories(sfa4x_host PUBLIC
    ../../drivers/sfa4x/sfa4x
    ../../drivers/sfa4x/include
)
target_link_libraries(sfa4x_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(sfa4x_host)

file(GLOB scd30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/scd30/scd30/*.cpp"
)

add_library(scd30_host STATIC ${scd30_sources})
target_include_directories(scd30_host PUBLIC
    ../../drivers/scd30/scd30
    ../../drivers/scd30/include
)
target_link_libraries(scd30_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(scd30_host)

file(GLOB bme280_bmp280_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/bme280_bmp280/bme280_bmp280/*.cpp"
)

add_library(bme280_bmp280_host STATIC ${bme280_bmp280_sources})
target_include_directories(bme280_bmp280_host PUBLIC
    ../../drivers/bme280_bmp280/bme280_bmp280
    ../../drivers/bme280_bmp280/include
)
target_link_libraries(bme280_bmp280_host PUBLIC enenra_core_host)
enenra_configure_host_target(bme280_bmp280_host)

add_library(bmp58x_host STATIC ../../drivers/bmp58x/bmp58x/bmp58x_driver.cpp)
target_include_directories(bmp58x_host PUBLIC
    ../../drivers/bmp58x/bmp58x
    ../../drivers/bmp58x/include
)
target_link_libraries(bmp58x_host PUBLIC enenra_core_host)
enenra_configure_host_target(bmp58x_host)

file(GLOB sgp30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sgp30/sgp30/*.cpp"
)

add_library(sgp30_host STATIC ${sgp30_sources})
target_include_directories(sgp30_host PUBLIC
    ../../drivers/sgp30/sgp30
    ../../drivers/sgp30/include
)
target_link_libraries(sgp30_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(sgp30_host)

file(GLOB sps30_sources CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_LIST_DIR}/../../drivers/sps30/sps30/*.cpp"
)

add_library(sps30_host STATIC ${sps30_sources})
target_include_directories(sps30_host PUBLIC
    ../../drivers/sps30/sps30
    ../../drivers/sps30/include
)
target_link_libraries(sps30_host PUBLIC enenra_core_host sensirion_i2c_host)
enenra_configure_host_target(sps30_host)

add_subdirectory(core)
add_subdirectory(main/station)
add_subdirectory(presentation/rgb_status)
add_subdirectory(presentation/environment_summary)
add_subdirectory(presentation/display)
add_subdirectory(presentation/mqtt_telemetry)
add_subdirectory(services/network_service)
add_subdirectory(services/owner_auth)
add_subdirectory(services/system_time)
add_subdirectory(services/system_location)
add_subdirectory(services/trend_history)
add_subdirectory(services/weather_service)
add_subdirectory(presentation/web_status)
add_subdirectory(drivers/common/sensirion_i2c)
add_subdirectory(drivers/bme280_bmp280)
add_subdirectory(drivers/bmp58x)
add_subdirectory(drivers/scd4x)
add_subdirectory(drivers/sht4x)
add_subdirectory(drivers/sfa4x)
add_subdirectory(drivers/veml7700)
add_subdirectory(drivers/scd30)
add_subdirectory(drivers/sgp30)
add_subdirectory(drivers/sgp4x)
add_subdirectory(drivers/sps30)
add_subdirectory(drivers/contract)
add_subdirectory(platform/web_transport)
add_subdirectory(platform/sntp)
