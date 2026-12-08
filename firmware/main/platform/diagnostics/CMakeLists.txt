idf_component_register(
    SRCS "platform_diagnostics.cpp"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core esp_app_format esp_system esp_timer freertos heap
)

enenra_configure_component(${COMPONENT_LIB})
