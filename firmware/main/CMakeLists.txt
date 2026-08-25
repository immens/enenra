set(main_source_directories "." "platform" "station")
set(main_excluded_sources)
if(NOT CONFIG_ENENRA_OUTPUT_SSD1306)
    list(APPEND main_excluded_sources "platform/ssd1306_u8g2.cpp")
endif()
set(main_required_components
    enenra_core bme280_bmp280 rgb_status scd30 scd4x sgp30 sps30 ssd1306_summary esp_app_format
    esp_driver_gpio esp_driver_i2c esp_psram esp_system esp_timer freertos log network_service nvs_flash
    diagnostics owner_auth trend_history web_status network web
)

idf_component_register(
    SRC_DIRS ${main_source_directories}
    EXCLUDE_SRCS ${main_excluded_sources}
    INCLUDE_DIRS "."
    REQUIRES ${main_required_components}
    PRIV_REQUIRES efuse mbedtls nvs_sec_provider
)

set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

set(ENENRA_DIAGNOSTIC_LOG_TAGS "" CACHE STRING
    "Compile DEBUG diagnostics for comma-separated project tags, or all")
if(ENENRA_DIAGNOSTIC_LOG_TAGS)
    if(NOT ENENRA_DIAGNOSTIC_LOG_TAGS MATCHES "^[a-z][a-z0-9_]*(,[a-z][a-z0-9_]*)*$")
        message(FATAL_ERROR
            "ENENRA_DIAGNOSTIC_LOG_TAGS must be comma-separated lowercase identifiers")
    endif()
    if(ENENRA_DIAGNOSTIC_LOG_TAGS MATCHES "(^|,)all(,|$)" AND
       NOT ENENRA_DIAGNOSTIC_LOG_TAGS STREQUAL "all")
        message(FATAL_ERROR "The all diagnostic selector cannot be combined with other tags")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE
        ENENRA_DIAGNOSTIC_LOG_TAGS="${ENENRA_DIAGNOSTIC_LOG_TAGS}"
        LOG_LOCAL_LEVEL=ESP_LOG_DEBUG
    )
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
