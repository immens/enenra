set(main_source_directories "." "diagnostics")
set(main_required_components
    aqi_core bme280_bmp280 rgb_status scd30 scd4x sgp30 sps30 ssd1306_summary esp_app_format
    esp_driver_gpio esp_driver_i2c esp_psram esp_system esp_timer freertos log nvs_flash
)

if(CONFIG_AQI_SENSOR_STATION)
    list(APPEND main_source_directories "platform" "station")
endif()

idf_component_register(
    SRC_DIRS ${main_source_directories}
    INCLUDE_DIRS "."
    REQUIRES ${main_required_components}
)

set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

set(AQI_DIAGNOSTIC_LOG_TAGS "" CACHE STRING
    "Compile DEBUG diagnostics for comma-separated project tags, or all")
if(AQI_DIAGNOSTIC_LOG_TAGS)
    if(NOT AQI_DIAGNOSTIC_LOG_TAGS MATCHES "^[a-z][a-z0-9_]*(,[a-z][a-z0-9_]*)*$")
        message(FATAL_ERROR
            "AQI_DIAGNOSTIC_LOG_TAGS must be comma-separated lowercase identifiers")
    endif()
    if(AQI_DIAGNOSTIC_LOG_TAGS MATCHES "(^|,)all(,|$)" AND
       NOT AQI_DIAGNOSTIC_LOG_TAGS STREQUAL "all")
        message(FATAL_ERROR "The all diagnostic selector cannot be combined with other tags")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE
        AQI_DIAGNOSTIC_LOG_TAGS="${AQI_DIAGNOSTIC_LOG_TAGS}"
        LOG_LOCAL_LEVEL=ESP_LOG_DEBUG
    )
    if(AQI_DIAGNOSTIC_LOG_TAGS STREQUAL "all" OR
       AQI_DIAGNOSTIC_LOG_TAGS MATCHES "(^|,)system(,|$)")
        target_compile_definitions(${COMPONENT_LIB} PRIVATE AQI_SYSTEM_DIAGNOSTICS_ENABLED=1)
    endif()
endif()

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
