add_executable(sntp_dns_test
    sntp_dns_test.cpp
    ../../../../main/platform/network/sntp_dns.cpp
)
target_include_directories(sntp_dns_test PRIVATE stubs ../../../../main/platform/network)
target_link_libraries(sntp_dns_test PRIVATE enenra_doctest_main)
enenra_configure_host_target(sntp_dns_test)
add_test(NAME sntp_dns_test COMMAND sntp_dns_test)
