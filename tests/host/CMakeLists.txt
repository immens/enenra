cmake_minimum_required(VERSION 3.22)

project(aqi_host_tests LANGUAGES CXX)

include(CTest)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(aqi_core_smoke_test
    core_smoke_test.cpp
    ../../components/aqi_core/src/build_identity.cpp
)

target_include_directories(aqi_core_smoke_test PRIVATE
    ../../components/aqi_core/include
)

set_property(TARGET aqi_core_smoke_test PROPERTY CXX_STANDARD 20)
set_property(TARGET aqi_core_smoke_test PROPERTY CXX_STANDARD_REQUIRED ON)
set_property(TARGET aqi_core_smoke_test PROPERTY CXX_EXTENSIONS OFF)

target_compile_options(aqi_core_smoke_test PRIVATE
    -Wall
    -Wextra
    -Wpedantic
    -Werror
    -fno-exceptions
    -fno-rtti
)

add_test(NAME aqi_core_smoke_test COMMAND aqi_core_smoke_test)
