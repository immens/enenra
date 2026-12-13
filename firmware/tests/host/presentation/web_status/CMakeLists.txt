add_executable(web_status_test web_status_test.cpp)
target_link_libraries(web_status_test PRIVATE
    web_status_host
    brightness_host
    enenra_doctest_main
)
enenra_configure_host_target(web_status_test)
add_test(NAME web_status_test COMMAND web_status_test)
