qt_add_executable(test_in_memory_account_repository
    in_memory_account_repository_test.cpp
)

target_link_libraries(test_in_memory_account_repository
    PRIVATE
        Qt6::Test
        accounts_data
)

add_test(
    NAME test_in_memory_account_repository
    COMMAND test_in_memory_account_repository
)

qt_add_executable(test_sqlite_account_repository
    sqlite_account_repository_test.cpp
)

target_link_libraries(test_sqlite_account_repository
    PRIVATE
        Qt6::Test
        accounts_data
)

add_test(
    NAME test_sqlite_account_repository
    COMMAND test_sqlite_account_repository
)

qt_add_executable(test_database
    database_test.cpp
)

target_link_libraries(test_database
    PRIVATE
        Qt6::Test
        accounts_data
)

add_test(
    NAME test_database
    COMMAND test_database
)
