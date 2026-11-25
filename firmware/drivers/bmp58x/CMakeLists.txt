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
