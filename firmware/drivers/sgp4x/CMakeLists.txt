set(sgp4x_source_directories)

if(CONFIG_ENENRA_DRIVER_SGP4X)
    include(verify_vendor.cmake)
    list(APPEND sgp4x_source_directories "sgp4x" "vendor")
endif()

idf_component_register(
    SRC_DIRS ${sgp4x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "sgp4x"
    REQUIRES enenra_core sensirion_i2c
)

if(CONFIG_ENENRA_DRIVER_SGP4X)
    enenra_configure_component(${COMPONENT_LIB})
    set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD 99)
    target_include_directories(${COMPONENT_LIB} SYSTEM PRIVATE "vendor")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        target_compile_options(${COMPONENT_LIB} PRIVATE
            $<$<COMPILE_LANGUAGE:C>:-Wno-parentheses-equality>)
    endif()
endif()
