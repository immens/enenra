idf_component_register(
    SRC_DIRS "network_service"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES binary_codec
    REQUIRES enenra_core
)

enenra_configure_component(${COMPONENT_LIB})
