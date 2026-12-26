find_package(Qt6 REQUIRED COMPONENTS Test)

# Account
qt_add_executable(test_account
    account_test.cpp
)

target_link_libraries(test_account
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(NAME test_account COMMAND test_account)


# Account Summary
qt_add_executable(test_account_summary
    account_summary_test.cpp
)

target_link_libraries(test_account_summary
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(NAME test_account_summary COMMAND test_account_summary)


# Account Service
qt_add_executable(test_account_service
    account_service_test.cpp
)

target_link_libraries(test_account_service
    PRIVATE
        Qt6::Test
        accounts_core
        accounts_data
)

add_test(NAME test_account_service COMMAND test_account_service)


# Credential type
qt_add_executable(test_credential_type
    credential_type_test.cpp
)

target_link_libraries(test_credential_type
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(NAME test_credential_type COMMAND test_credential_type)

# Account validation
qt_add_executable(test_account_validator
    account_validator_test.cpp
)

target_link_libraries(test_account_validator
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(
    NAME test_account_validator
    COMMAND test_account_validator
)

# Credential Validation
qt_add_executable(test_credential_validator
    credential_validator_test.cpp
)

target_link_libraries(test_credential_validator
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(NAME test_credential_validator COMMAND test_credential_validator)

# Master password validation
qt_add_executable(test_master_password_validator
    master_password_validator_test.cpp
)

target_link_libraries(test_master_password_validator
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(
    NAME test_master_password_validator
    COMMAND test_master_password_validator
)

# Account Exporter
qt_add_executable(test_account_exporter
    account_exporter_test.cpp
)

target_link_libraries(test_account_exporter
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(
    NAME test_account_exporter
    COMMAND test_account_exporter
)

# Account Importer
qt_add_executable(test_account_importer
    account_importer_test.cpp
)

target_link_libraries(test_account_importer
    PRIVATE
        Qt6::Test
        accounts_core
)

add_test(
    NAME test_account_importer
    COMMAND test_account_importer
)
