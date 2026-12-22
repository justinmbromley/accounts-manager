# Creates the UI library
add_library(accounts_ui STATIC
    windows/MainWindow.cpp
    windows/MainWindow.h
    windows/MainWindow.ui

    model/AccountListModel.cpp
    model/AccountListModel.h

    dialogs/AccountDialog.cpp
    dialogs/AccountDialog.h
    dialogs/AccountDialog.ui

    widgets/AccountEditor.h
    widgets/AccountEditor.cpp
    widgets/AccountEditor.ui

    widgets/CredentialEditor.h
    widgets/CredentialEditor.cpp
    widgets/CredentialEditor.ui

    widgets/CredentialListEditor.h
    widgets/CredentialListEditor.cpp
    widgets/CredentialListEditor.ui

    widgets/CredentialWidget.h
    widgets/CredentialWidget.cpp

    widgets/SecretEdit.h
    widgets/SecretEdit.cpp

    dialogs/CreateVaultDialog.h
    dialogs/CreateVaultDialog.cpp
    dialogs/CreateVaultDialog.ui

    dialogs/UnlockVaultDialog.h
    dialogs/UnlockVaultDialog.cpp
    dialogs/UnlockVaultDialog.ui
)

set_target_properties(accounts_ui PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
)

# Makes UI headers accessible to targets linking the UI library
target_include_directories(accounts_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs
        ${CMAKE_CURRENT_SOURCE_DIR}/model
        ${CMAKE_CURRENT_SOURCE_DIR}/windows
        ${CMAKE_CURRENT_SOURCE_DIR}/widgets
)

# UI dependencies
target_link_libraries(accounts_ui PUBLIC
    accounts_core
    Qt6::Widgets
)
