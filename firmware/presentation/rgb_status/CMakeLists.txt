idf_component_register(
    SRC_DIRS "rgb_status"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "rgb_status"
    REQUIRES enenra_core esp_driver_rmt
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
