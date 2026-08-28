add_executable(trend_history_test trend_history_test.cpp)
target_link_libraries(trend_history_test PRIVATE
    trend_history_host
    enenra_doctest_main
)
enenra_configure_host_target(trend_history_test)
add_test(NAME trend_history_test COMMAND trend_history_test)
