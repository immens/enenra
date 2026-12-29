idf_component_register(
    SRCS "platform_diagnostics.cpp"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS ".."
    REQUIRES enenra_core esp_app_format esp_system esp_timer freertos heap
    PRIV_REQUIRES esp_hal_gpio esp_hal_gpspi esp_hal_ledc
)

enenra_configure_component(${COMPONENT_LIB})
