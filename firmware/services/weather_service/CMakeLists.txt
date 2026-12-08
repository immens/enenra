idf_component_register(
    SRC_DIRS "weather_service" "weather_service/providers"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core json_codec system_location system_time
)

enenra_configure_component(${COMPONENT_LIB})
