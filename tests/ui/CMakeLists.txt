function(add_ui_test target source)
    qt_add_executable(${target}
        ${source}
    )

    target_link_libraries(${target}
        PRIVATE
            Qt6::Test
            Qt6::Widgets
            accounts_ui
            ${ARGN}
    )

    add_test(
        NAME ${target}
        COMMAND ${target}
    )

    set_tests_properties(${target}
        PROPERTIES
            ENVIRONMENT
                "QT_QPA_PLATFORM=offscreen;QT_STYLE_OVERRIDE=Fusion"
            ENVIRONMENT_MODIFICATION
                "QT_QPA_PLATFORMTHEME=unset:"
            TIMEOUT 15
    )
endfunction()

# MODELS
add_ui_test(test_account_list_model
    model/account_list_model_test.cpp
    accounts_core
)

# EDITORS
add_ui_test(test_account_editor
    editors/account_editor_test.cpp
    accounts_core
)

add_ui_test(test_credential_editor
    editors/credential_editor_test.cpp
    accounts_core
)

add_ui_test(test_credential_list_editor
    editors/credential_list_editor_test.cpp
    accounts_core
)

# WIDGETS
add_ui_test(test_credential_widget
    widgets/credential_widget_test.cpp
    accounts_core
)

add_ui_test(test_secret_edit
    widgets/secret_edit_test.cpp
)

# WINDOWS
add_ui_test(test_account_main_window
    windows/account_main_window_test.cpp
    accounts_core
    accounts_data
)

# DIALOGS
add_ui_test(test_account_dialog
    dialogs/account_dialog_test.cpp
)

add_ui_test(test_create_vault_dialog
    dialogs/create_vault_dialog_test.cpp
)

add_ui_test(test_unlock_vault_dialog
    dialogs/unlock_vault_dialog_test.cpp
)

# PAGES
add_ui_test(test_export_page
    pages/export_page_test.cpp
    accounts_core
    accounts_data
)

add_ui_test(test_accounts_page
    pages/accounts_page_test.cpp
    accounts_core
    accounts_data
)

add_ui_test(test_import_page
    pages/import_page_test.cpp
    accounts_core
    accounts_data
)

set_tests_properties(${target}
    PROPERTIES
        ENVIRONMENT
            "QT_QPA_PLATFORM=offscreen;QT_STYLE_OVERRIDE=Fusion"
        ENVIRONMENT_MODIFICATION
            "QT_QPA_PLATFORMTHEME=unset:"
        TIMEOUT 15
)

