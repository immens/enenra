add_executable(owner_auth_test owner_auth_test.cpp)
target_include_directories(owner_auth_test PRIVATE
    ../../../../components/owner_auth/owner_auth
)
target_link_libraries(owner_auth_test PRIVATE owner_auth_host enenra_doctest_main)
enenra_configure_host_target(owner_auth_test)
add_test(NAME owner_auth_test COMMAND owner_auth_test)
