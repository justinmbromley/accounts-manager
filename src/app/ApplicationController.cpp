#include "ApplicationController.h"

#include "AccountService.h"
#include "MainWindow.h"
#include "SqliteAccountRepository.h"

namespace app {

// CONSTRUCTOR
ApplicationController::ApplicationController(const QString& vault_path, QObject* parent) :
    QObject(parent),
    vault_(vault_path) {}

// DESTRUCTOR
ApplicationController::~ApplicationController() = default;

// APPLICATION LIFECYCLE
bool ApplicationController::start() {
    // TODO: Determine whether a vault already exists.

    // TODO: Create or unlock the vault.

    // TODO: Open the main window after successful authentication.

    return false;
}

// VAULT LIFECYCLE
bool ApplicationController::create_vault() {
    // TODO: Display the vault creation dialog.

    // TODO: Attempt to create the vault using the supplied password.

    // TODO: Handle creation errors and cancellation.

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
    // TODO: Construct the SQLite account repository.

    // TODO: Construct the account service.

    // TODO: Construct the main window.

    // TODO: Connect application lifecycle signals.

    // TODO: Display the main window.
}

void ApplicationController::close_main_window() {
    // TODO: Destroy the main window.

    // TODO: Destroy the account service.

    // TODO: Destroy the account repository.
}

} // namespace app
