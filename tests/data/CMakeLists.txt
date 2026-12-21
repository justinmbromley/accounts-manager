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

qt_add_executable(test_vault_session
    vault_session_test.cpp
)

target_link_libraries(test_vault_session
    PRIVATE
        Qt6::Test
        accounts_data
)

add_test(
    NAME test_vault_session
    COMMAND test_vault_session
)

set_tests_properties(
    test_sqlite_account_repository
    test_database
    test_vault_session
    PROPERTIES
        ENVIRONMENT "QT_PLUGIN_PATH=${SQLCIPHER_PLUGIN_DIR}"
)
