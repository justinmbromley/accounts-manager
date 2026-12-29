# Creates the UI library
add_library(accounts_ui STATIC
    # WINDOWS
    windows/MainWindow.h
    windows/MainWindow.cpp
    windows/MainWindow.ui

    # PAGES
    pages/AccountsPage.h
    pages/AccountsPage.cpp
    pages/AccountsPage.ui

    pages/ExportPage.h
    pages/ExportPage.cpp
    pages/ExportPage.ui

    pages/ImportPage.h
    pages/ImportPage.cpp
    pages/ImportPage.ui

    pages/SecurityPage.h
    pages/SecurityPage.cpp
    pages/SecurityPage.ui

    # MODELS
    model/AccountListModel.h
    model/AccountListModel.cpp

    # DIALOGS
    dialogs/AccountDialog.h
    dialogs/AccountDialog.cpp
    dialogs/AccountDialog.ui

    dialogs/CreateVaultDialog.h
    dialogs/CreateVaultDialog.cpp
    dialogs/CreateVaultDialog.ui

    dialogs/UnlockVaultDialog.h
    dialogs/UnlockVaultDialog.cpp
    dialogs/UnlockVaultDialog.ui

    # WIDGETS
    widgets/AccountEditor.h
    widgets/AccountEditor.cpp
    widgets/AccountEditor.ui

    widgets/ChangeMasterPasswordEditor.h
    widgets/ChangeMasterPasswordEditor.cpp
    widgets/ChangeMasterPasswordEditor.ui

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
)

# Enables Qt code generation
set_target_properties(accounts_ui PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
)

# Makes UI headers accessible to targets linking the UI library
target_include_directories(accounts_ui
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/dialogs
        ${CMAKE_CURRENT_SOURCE_DIR}/model
        ${CMAKE_CURRENT_SOURCE_DIR}/pages
        ${CMAKE_CURRENT_SOURCE_DIR}/widgets
        ${CMAKE_CURRENT_SOURCE_DIR}/windows
)

# UI dependencies
target_link_libraries(accounts_ui PUBLIC
    accounts_core
    Qt6::Widgets
)
