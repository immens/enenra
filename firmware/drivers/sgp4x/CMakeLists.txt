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
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD 99)
    target_include_directories(${COMPONENT_LIB} SYSTEM PRIVATE "vendor")
    target_compile_options(${COMPONENT_LIB} PRIVATE
        -Wall -Wextra -Werror -Wvla -Wframe-larger-than=1024
        $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++20;-fno-exceptions;-fno-rtti>
    )
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        target_compile_options(${COMPONENT_LIB} PRIVATE
            $<$<COMPILE_LANGUAGE:C>:-Wno-parentheses-equality>)
    endif()
endif()
