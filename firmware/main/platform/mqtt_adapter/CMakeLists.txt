# Mandatory private ESP-MQTT adapter for the runtime-optional telemetry output.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES mqtt_telemetry mqtt esp_timer
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

enenra_configure_component(${COMPONENT_LIB})
