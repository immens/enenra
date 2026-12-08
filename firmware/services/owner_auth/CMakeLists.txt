idf_component_register(
    SRC_DIRS "owner_auth"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

enenra_configure_component(${COMPONENT_LIB})
