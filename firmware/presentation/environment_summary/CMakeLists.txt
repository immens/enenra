idf_component_register(
    SRC_DIRS "environment_summary"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

enenra_configure_component(${COMPONENT_LIB})
