add_executable(weather_service_test weather_service_test.cpp)
target_link_libraries(weather_service_test PRIVATE
    enenra_doctest_main
    weather_service_host
)
enenra_configure_host_target(weather_service_test)
add_test(NAME weather_service_test COMMAND weather_service_test)

# Target-private protocol integration uses the exact SDK parser, never a copied/reimplemented parser.
# Pure core/service host tests remain usable without an installed target SDK.
if(EXISTS "$ENV{IDF_PATH}/components/http_parser/http_parser.c")
    add_library(weather_http_parser_host STATIC "$ENV{IDF_PATH}/components/http_parser/http_parser.c")
    target_include_directories(weather_http_parser_host SYSTEM PUBLIC "$ENV{IDF_PATH}/components/http_parser")
    add_executable(weather_http_response_test
        weather_http_response_test.cpp
        weather_conformance_test.cpp
        ../../../../main/platform/forecast_http_response.cpp
    )
    target_include_directories(weather_http_response_test PRIVATE ../../../../main)
    target_link_libraries(weather_http_response_test PRIVATE
        enenra_doctest_main weather_http_parser_host web_status_host
    )
    enenra_configure_host_target(weather_http_response_test)
    add_test(NAME weather_http_response_test COMMAND weather_http_response_test)
endif()
