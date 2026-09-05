add_executable(web_transport_test
    web_transport_test.cpp
    ../../../../main/platform/web/http_transport.cpp
)
target_include_directories(web_transport_test PRIVATE stubs ../../../../main/platform/web)
target_link_libraries(web_transport_test PRIVATE enenra_doctest_main enenra_core_host)
enenra_configure_host_target(web_transport_test)
add_test(NAME web_transport_test COMMAND web_transport_test)
