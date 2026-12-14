# Account list model tests
qt_add_executable(test_account_list_model
    account_list_model_test.cpp
)

target_link_libraries(test_account_list_model
    PRIVATE
        Qt6::Test
        accounts_ui
)

add_test(
    NAME test_account_list_model
    COMMAND test_account_list_model
)

# Account dialog tests
qt_add_executable(test_account_dialog
    account_dialog_test.cpp
)

target_link_libraries(test_account_dialog
    PRIVATE
        Qt6::Test
        accounts_ui
)

add_test(
    NAME test_account_dialog
    COMMAND test_account_dialog
)
