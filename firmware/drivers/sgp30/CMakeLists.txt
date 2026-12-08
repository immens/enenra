set(sgp30_source_directories)

if(CONFIG_ENENRA_DRIVER_SGP30)
    list(APPEND sgp30_source_directories "sgp30")
endif()

idf_component_register(
    SRC_DIRS ${sgp30_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "sgp30"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SGP30)
    enenra_configure_component(${COMPONENT_LIB})
endif()
