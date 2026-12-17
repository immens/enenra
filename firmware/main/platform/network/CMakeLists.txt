# Mandatory private target adapter for the station network service.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES network_service esp_event esp_hw_support esp_netif esp_wifi lwip mdns nvs_flash
    PRIV_REQUIRES esp_timer mbedtls
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
