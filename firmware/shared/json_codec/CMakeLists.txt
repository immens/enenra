idf_component_register(
    SRC_DIRS "json_codec"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES enenra_core
)

enenra_configure_component(${COMPONENT_LIB})
