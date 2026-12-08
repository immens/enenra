set(sht4x_source_directories)

if(CONFIG_ENENRA_DRIVER_SHT4X)
    list(APPEND sht4x_source_directories "sht4x")
endif()

idf_component_register(
    SRC_DIRS ${sht4x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "sht4x"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SHT4X)
    enenra_configure_component(${COMPONENT_LIB})
endif()
