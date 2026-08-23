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
