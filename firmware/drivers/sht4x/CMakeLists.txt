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
