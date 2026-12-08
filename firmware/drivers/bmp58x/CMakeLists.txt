set(bmp58x_source_directories)

if(CONFIG_ENENRA_DRIVER_BMP58X)
    list(APPEND bmp58x_source_directories "bmp58x")
endif()

idf_component_register(
    SRC_DIRS ${bmp58x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "bmp58x"
    REQUIRES enenra_core
)

if(CONFIG_ENENRA_DRIVER_BMP58X)
    enenra_configure_component(${COMPONENT_LIB})
endif()
