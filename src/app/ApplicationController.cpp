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
#include <QMetaObject>
#include <QPointer>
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

        case data::CreateVaultError::VaultInUse:
            dialog.show_error("The vault is currently in use by another instance.");
            break;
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

            case data::UnlockVaultError::VaultInUse:
                dialog.show_error("The vault is currently in use by another instance.");
                break;
            }
        }

        // Stop application startup if the user cancels authentication.
        return false;
    }

    void ApplicationController::lock_vault() {
        // Prevent overlapping or invalid vault lifecycle transitions.
        if (password_change_transition_pending_ || !window_ || !window_->isVisible() || !vault_.is_unlocked()) {
            return;
        }

        // Existing implementation continues...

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

    void ApplicationController::change_master_password() {
        // Only accept requests from an active password change form.
        if (!window_ || !window_->isVisible() || !window_->is_changing_master_password() ||
            password_change_transition_pending_) {
            return;
        }

        using Error = data::ChangeMasterPasswordError;

        // Retrieve the passwords directly without storing them
        // in controller state or passing them through signals.
        const auto result =
            vault_.change_master_password(window_->current_master_password(), window_->new_master_password());

        QString failure_message;

        if (!result) {
            switch (result.error()) {
            case Error::InvalidCurrentPassword:
                window_->show_password_change_error("The current master password is invalid.");
                return;

            case Error::IncorrectCurrentPassword:
                window_->show_password_change_error("Incorrect current master password.");
                return;

            case Error::InvalidNewPassword:
                window_->show_password_change_error("The new master password is invalid.");
                return;

            case Error::PasswordUnchanged:
                window_->show_password_change_error("The new master password must be different.");
                return;

            case Error::DatabaseError:
                window_->show_password_change_error("Unable to verify the current master password.");
                return;

            case Error::VaultLocked:
                failure_message = "The vault is no longer unlocked.";
                break;

            case Error::RekeyFailed:
                failure_message = "Unable to complete the master password change. "
                                  "The resulting encryption state could not be confirmed.";
                break;

            case Error::VerificationFailed:
                failure_message = "Unable to verify the vault after changing its master password.";
                break;
            }
        }

        // Clear sensitive inputs before ending the authenticated session.
        window_->reset_password_change();

        // Prevent further interaction during the transition.
        password_change_transition_pending_ = true;
        window_->setEnabled(false);

        const QPointer<ui::MainWindow> originating_window(window_.get());

        // Defer destruction until the originating UI event has completed.
        QMetaObject::invokeMethod(
            this,
            [this, originating_window, failure_message] {
                password_change_transition_pending_ = false;

                // Ignore requests belonging to a previous window.
                if (!originating_window || originating_window.data() != window_.get()) {
                    return;
                }

                if (failure_message.isEmpty() && window_->isVisible() && vault_.is_unlocked()) {

                    // Require authentication using the new master password.
                    lock_vault();
                    return;
                }

                // Do not continue using a potentially inconsistent vault.
                QApplication::setQuitOnLastWindowClosed(false);

                close_main_window();
                vault_.lock();

                if (!failure_message.isEmpty()) {
                    QMessageBox::critical(nullptr, "Vault security error", failure_message);
                }

                QApplication::quit();
            },
            Qt::QueuedConnection);
    }

    // MAIN WINDOW LIFECYCLE
    void ApplicationController::open_main_window() {
        // Construct the repository using the unlocked database connection.
        repository_ = std::make_unique<data::SqliteAccountRepository>(vault_.database());

        // Construct the account service.
        service_ = std::make_unique<core::AccountService>(*repository_);

        // Construct the authenticated main window.
        window_ = std::make_unique<ui::MainWindow>(*service_);

        // Populate the vault information.
        const auto info = vault_.information();

        window_->set_vault_information(info.path, info.cipher_version, info.file_size_bytes);

        // Defer locking until the originating window event has completed.
        connect(window_.get(), &ui::MainWindow::lock_requested, this, &ApplicationController::lock_vault,
                Qt::QueuedConnection);

        // Handle master password change requests.
        connect(window_.get(), &ui::MainWindow::change_master_password_requested, this,
                &ApplicationController::change_master_password);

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
