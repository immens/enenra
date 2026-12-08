idf_component_register(
    SRC_DIRS "mqtt_telemetry"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core json_codec
)

enenra_configure_component(${COMPONENT_LIB})
