set(scd30_source_directories)

if(CONFIG_ENENRA_DRIVER_SCD30)
    list(APPEND scd30_source_directories "scd30")
endif()

idf_component_register(
    SRC_DIRS ${scd30_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "scd30"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SCD30)
    enenra_configure_component(${COMPONENT_LIB})
endif()
