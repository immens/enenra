set(scd4x_source_directories)

if(CONFIG_ENENRA_DRIVER_SCD4X)
    list(APPEND scd4x_source_directories "scd4x")
endif()

idf_component_register(
    SRC_DIRS ${scd4x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "scd4x"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SCD4X)
    enenra_configure_component(${COMPONENT_LIB})
endif()
