set(sfa4x_source_directories)

if(CONFIG_ENENRA_DRIVER_SFA4X)
    list(APPEND sfa4x_source_directories "sfa4x")
endif()

idf_component_register(
    SRC_DIRS ${sfa4x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "sfa4x"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SFA4X)
    enenra_configure_component(${COMPONENT_LIB})
endif()
