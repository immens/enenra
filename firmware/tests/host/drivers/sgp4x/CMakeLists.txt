# Host protocol, algorithm, and runtime gates precede target composition.
set(sgp4x_root "${CMAKE_CURRENT_LIST_DIR}/../../../../drivers/sgp4x")
include("${sgp4x_root}/verify_vendor.cmake")
file(GLOB sgp4x_sources CONFIGURE_DEPENDS "${sgp4x_root}/sgp4x/*.cpp")
file(GLOB sgp4x_vendor_sources CONFIGURE_DEPENDS "${sgp4x_root}/vendor/*.c")

add_library(sgp4x_algorithm_vendor_host STATIC ${sgp4x_vendor_sources})
target_include_directories(sgp4x_algorithm_vendor_host SYSTEM PUBLIC "${sgp4x_root}/vendor")
set_property(TARGET sgp4x_algorithm_vendor_host PROPERTY C_STANDARD 99)
target_compile_options(sgp4x_algorithm_vendor_host PRIVATE -Wall -Wextra -Werror)
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    # Generated upstream C uses redundant comparison parentheses; retain the exact vendor source.
    target_compile_options(sgp4x_algorithm_vendor_host PRIVATE -Wno-parentheses-equality)
endif()
if(ENENRA_HOST_SANITIZERS)
    target_compile_options(sgp4x_algorithm_vendor_host PRIVATE
        -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer -g)
    target_link_options(sgp4x_algorithm_vendor_host PUBLIC -fsanitize=address,undefined)
endif()

add_library(sgp4x_host STATIC ${sgp4x_sources})
target_include_directories(sgp4x_host PUBLIC "${sgp4x_root}/sgp4x" "${sgp4x_root}/include")
target_link_libraries(sgp4x_host PUBLIC
    enenra_core_host sensirion_i2c_host sgp4x_algorithm_vendor_host)
enenra_configure_host_target(sgp4x_host)

add_executable(sgp4x_protocol_test sgp4x_protocol_test.cpp)
target_link_libraries(sgp4x_protocol_test PRIVATE sgp4x_host enenra_doctest_main)
enenra_configure_host_target(sgp4x_protocol_test)
add_test(NAME sgp4x_protocol_test COMMAND sgp4x_protocol_test)

add_executable(sgp4x_driver_test sgp4x_driver_test.cpp)
target_link_libraries(sgp4x_driver_test PRIVATE sgp4x_host enenra_doctest_main)
enenra_configure_host_target(sgp4x_driver_test)
add_test(NAME sgp4x_driver_test COMMAND sgp4x_driver_test)
