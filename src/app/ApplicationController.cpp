#include "ApplicationController.h"

#include "AccountService.h"
#include "CreateVaultDialog.h"
#include "MainWindow.h"
#include "SqliteAccountRepository.h"
#include "VaultErrors.h"

#include <QDialog>

namespace app {

// CONSTRUCTOR
ApplicationController::ApplicationController(const QString& vault_path, QObject* parent) :
    QObject(parent),
    vault_(vault_path) {}

// DESTRUCTOR
ApplicationController::~ApplicationController() = default;

// APPLICATION LIFECYCLE
bool ApplicationController::start() {
    // Request access to an existing vault or create a new one.
    const bool unlocked = vault_.exists() ? unlock_vault() : create_vault();

    // Stop startup if vault access was unsuccessful.
    if (!unlocked) {
        return false;
    }

    // Display the authenticated application.
    open_main_window();

    return true;
}

// VAULT LIFECYCLE
bool ApplicationController::create_vault() {
    // Construct the dialog for collecting the master password.
    ui::CreateVaultDialog dialog;

    // Allow the user to retry after a failed vault creation.
    while (dialog.exec() == QDialog::Accepted) {
        // Attempt to create and unlock the encrypted vault.
        const auto result = vault_.create(dialog.master_password());

        // Continue application startup after successful creation.
        if (result) {
            return true;
        }

        // Display the appropriate vault creation error.
        switch (result.error()) {
        case data::CreateVaultError::AlreadyExists:
            dialog.show_error("A vault already exists at this location.");
            break;

        case data::CreateVaultError::InvalidPassword:
            dialog.show_error("The master password does not meet the requirements.");
            break;

        case data::CreateVaultError::DatabaseError:
            dialog.show_error("Unable to create the vault.");
            break;
        }
    }

    // Stop application startup if the user cancels creation.
    return false;
}

bool ApplicationController::unlock_vault() {
    // TODO: Display the vault unlock dialog.

    // TODO: Attempt to unlock the existing vault.

    // TODO: Handle authentication errors and cancellation.

    return false;
}

void ApplicationController::lock_vault() {
    // TODO: Close and destroy the main window.

    // TODO: Destroy the account service and repository.

    // TODO: Lock the vault.

    // TODO: Return to the unlock dialog.
}

// MAIN WINDOW LIFECYCLE
void ApplicationController::open_main_window() {
    // Construct the repository using the unlocked database connection.
    repository_ = std::make_unique<data::SqliteAccountRepository>(vault_.database());

    // Construct the account service.
    service_ = std::make_unique<core::AccountService>(*repository_);

    // Construct and display the main window.
    window_ = std::make_unique<ui::MainWindow>(*service_);
    window_->show();
}

void ApplicationController::close_main_window() {
    // Destroy the authenticated components in reverse dependency order.
    window_.reset();
    service_.reset();
    repository_.reset();
}

} // namespace app
