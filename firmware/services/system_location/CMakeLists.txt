idf_component_register(
    SRC_DIRS "system_location"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

enenra_configure_component(${COMPONENT_LIB})
