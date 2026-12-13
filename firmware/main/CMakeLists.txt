set(main_source_directories "." "platform" "platform/display" "station")
set(main_required_components
    brightness
    absolute_humidity display environment_summary enenra_core bme280_bmp280 bmp58x rgb_status scd30 scd4x sgp30 sgp4x sfa4x sht4x sps30
    esp_app_format esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_driver_sdspi esp_driver_spi
    esp_hw_support esp_lcd_st7796 esp_lcd_touch_ft6336u esp_lvgl_port esp_psram esp_system esp_timer freertos log
    lvgl
    network_service nvs_flash sdmmc diagnostics mqtt_adapter mqtt_telemetry owner_auth trend_history web_status
    network web system_location system_time weather_service esp_http_client veml7700
)

idf_component_register(
    SRC_DIRS ${main_source_directories}
    INCLUDE_DIRS "."
    REQUIRES ${main_required_components}
    PRIV_REQUIRES efuse esp-tls mbedtls nvs_sec_provider http_parser
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
