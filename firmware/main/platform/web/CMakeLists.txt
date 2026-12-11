# Mandatory target-only adapter for the local Web service.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES diagnostics esp_http_server esp_timer freertos owner_auth weather_service web_status
    PRIV_REQUIRES esp_hw_support esp_netif
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
