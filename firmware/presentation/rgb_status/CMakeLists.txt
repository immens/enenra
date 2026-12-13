idf_component_register(
    SRC_DIRS "rgb_status"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "rgb_status"
    REQUIRES enenra_core brightness esp_driver_rmt
)

# A Kconfig range accepts even counts and can replace out-of-range values with the default.
if(NOT "${CONFIG_ENENRA_RGB_PIXEL_COUNT}" MATCHES "^(1|3|5)$")
    message(FATAL_ERROR
        "CONFIG_ENENRA_RGB_PIXEL_COUNT must be 1, 3 or 5 (got '${CONFIG_ENENRA_RGB_PIXEL_COUNT}'). "
        "Set the total number of pixels in the status indicator.")
endif()

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
