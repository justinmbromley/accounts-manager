#include "ApplicationController.h"

#include "AccountService.h"
#include "CreateVaultDialog.h"
#include "MainWindow.h"
#include "SqliteAccountRepository.h"
#include "UnlockVaultDialog.h"
#include "VaultErrors.h"

#include <QApplication>
#include <QDialog>
#include <QMessageBox>
#include <QScopeGuard>

#include <exception>

namespace app {

// CONSTRUCTOR
ApplicationController::ApplicationController(const QString& vault_path, QObject* parent) :
    QObject(parent),
    vault_(vault_path) {}

// DESTRUCTOR
ApplicationController::~ApplicationController() {
    // Destroy the authenticated application components.
    close_main_window();

    // Close the encrypted database connection.
    vault_.lock();
}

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
    // Construct the dialog for collecting the master password.
    ui::UnlockVaultDialog dialog;

    // Allow the user to retry after an unsuccessful unlock attempt.
    while (dialog.exec() == QDialog::Accepted) {
        // Attempt to unlock the existing encrypted vault.
        const auto result = vault_.unlock(dialog.master_password());

        // Continue application startup after successful authentication.
        if (result) {
            return true;
        }

        // Display the appropriate vault unlock error.
        switch (result.error()) {
        case data::UnlockVaultError::AlreadyUnlocked:
            dialog.show_error("The vault is already unlocked.");
            break;

        case data::UnlockVaultError::NotFound:
            dialog.show_error("The vault could not be found.");
            break;

        case data::UnlockVaultError::InvalidPassword:
            dialog.show_error("The master password does not meet the requirements.");
            break;

        case data::UnlockVaultError::DecryptionFailed:
            dialog.show_error("Incorrect master password or invalid vault.");
            break;

        case data::UnlockVaultError::DatabaseError:
            dialog.show_error("Unable to open the vault.");
            break;
        }
    }

    // Stop application startup if the user cancels authentication.
    return false;
}

void ApplicationController::lock_vault() {
    // Prevent locking an already locked or closing vault.
    if (!window_ || !window_->isVisible() || !vault_.is_unlocked()) {
        return;
    }

    // Prevent temporary window closures from terminating the application.
    const bool quit_on_last_window_closed = QApplication::quitOnLastWindowClosed();

    QApplication::setQuitOnLastWindowClosed(false);

    // Restore the original quit policy when the transition completes.
    const auto restore_quit_policy = qScopeGuard(
        [quit_on_last_window_closed] { QApplication::setQuitOnLastWindowClosed(quit_on_last_window_closed); });

    // Destroy the authenticated window, service and repository.
    close_main_window();

    // Close and remove the encrypted database connection.
    vault_.lock();

    try {
        // Require authentication before reconstructing the application.
        if (!unlock_vault()) {
            QApplication::quit();
            return;
        }

        // Reconstruct the authenticated application.
        open_main_window();

    } catch (const std::exception&) {
        // Destroy any partially reconstructed application components.
        close_main_window();

        // Ensure the vault does not remain unlocked after a failure.
        vault_.lock();

        QMessageBox::critical(nullptr, "Application error", "Unable to reopen the authenticated application.");

        QApplication::quit();
    }
}

// MAIN WINDOW LIFECYCLE
void ApplicationController::open_main_window() {
    // Construct the repository using the unlocked database connection.
    repository_ = std::make_unique<data::SqliteAccountRepository>(vault_.database());

    // Construct the account service.
    service_ = std::make_unique<core::AccountService>(*repository_);

    // Construct the authenticated main window.
    window_ = std::make_unique<ui::MainWindow>(*service_);

    // Defer locking until the originating window event has completed.
    connect(window_.get(), &ui::MainWindow::lock_requested, this, &ApplicationController::lock_vault,
            Qt::QueuedConnection);

    // Display the authenticated application.
    window_->show();
}

void ApplicationController::close_main_window() {
    // Destroy the authenticated components in reverse dependency order.
    window_.reset();
    service_.reset();
    repository_.reset();
}

} // namespace app
