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
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

    target_compile_options(${COMPONENT_LIB} PRIVATE
        -std=gnu++20
        -Wall
        -Wextra
        -Werror
        -Wvla
        -Wframe-larger-than=1024
        -fno-exceptions
        -fno-rtti
    )
endif()
