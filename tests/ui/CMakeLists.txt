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

# Account main window tests
qt_add_executable(test_account_main_window
    account_main_window_test.cpp
)

target_link_libraries(test_account_main_window
    PRIVATE
        Qt6::Test
        Qt6::Widgets
        accounts_core
        accounts_data
        accounts_ui
)

add_test(
    NAME test_account_main_window
    COMMAND test_account_main_window
)

# Credential widget tests
qt_add_executable(test_credential_widget
    credential_widget_test.cpp
)

target_link_libraries(test_credential_widget
    PRIVATE
        Qt6::Test
        Qt6::Widgets
        accounts_ui
        accounts_core
)

add_test(
    NAME test_credential_widget
    COMMAND test_credential_widget
)
