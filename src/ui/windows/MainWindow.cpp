#include "MainWindow.h"

#include "Account.h"
#include "AccountDialog.h"
#include "AccountErrors.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "CredentialWidget.h"
#include "ui_MainWindow.h"

#include <QAbstractItemView>
#include <QCloseEvent>
#include <QIcon>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <exception>
#include <utility>
#include <vector>

namespace ui {

MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()),
    service_(service) {

    ui_->setupUi(this);

    // LAYOUT
    ui_->mainSplitter->setSizes({330, 660});
    ui_->credentialsScrollArea->setFocusPolicy(Qt::NoFocus);

    credentials_layout_ = new QVBoxLayout(ui_->scrollAreaWidgetContents);
    credentials_layout_->setAlignment(Qt::AlignTop);

    // ACCOUNT LIST
    account_list_model_ = new AccountListModel(this);

    ui_->accountListView->setModel(account_list_model_);
    ui_->accountListView->setSelectionMode(QAbstractItemView::SingleSelection);

    // ACCOUNT SELECTION
    auto* selection_model = ui_->accountListView->selectionModel();

    connect(selection_model, &QItemSelectionModel::selectionChanged, this, [this, selection_model]() {
        const auto indices = selection_model->selectedIndexes();

        on_account_selected(indices.isEmpty() ? QModelIndex{} : indices.front());
    });

    // Clear outdated account details whenever the model is reset.
    connect(account_list_model_, &QAbstractItemModel::modelReset, this, &MainWindow::clear_account_details);

    // ACCOUNT ACTIONS
    connect(ui_->addAccountButton, &QPushButton::clicked, this, &MainWindow::add_account);
    connect(ui_->editAccountButton, &QPushButton::clicked, this, &MainWindow::edit_account);
    connect(ui_->saveAccountButton, &QPushButton::clicked, this, &MainWindow::save_account);
    connect(ui_->cancelEditButton, &QPushButton::clicked, this, &MainWindow::cancel_edit);
    connect(ui_->deleteAccountButton, &QPushButton::clicked, this, &MainWindow::delete_account);

    // CREDENTIAL VISIBILITY
    connect(ui_->toggleSecretsButton, &QPushButton::clicked, this, &MainWindow::toggle_secrets_visibility);

    // KEYBOARD SHORTCUTS
    // Activate the focused add account button with Enter or Return.
    auto* add_account_shortcut = new QShortcut(ui_->addAccountButton);
    add_account_shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
    add_account_shortcut->setContext(Qt::WidgetShortcut);
    add_account_shortcut->setAutoRepeat(false);

    connect(add_account_shortcut, &QShortcut::activated, ui_->addAccountButton, &QPushButton::click);

    // Allow Ctrl+S to save changes while editing.
    auto* save_shortcut = new QShortcut(QKeySequence::Save, ui_->editPage);
    save_shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    save_shortcut->setAutoRepeat(false);

    connect(save_shortcut, &QShortcut::activated, this, &MainWindow::save_account);

    // INITIAL STATE
    set_edit_mode(false);
    clear_account_details();
    refresh_accounts();
}

MainWindow::~MainWindow() = default;

// ACCOUNT CREATION
void MainWindow::add_account() {
    // Construct a dialog for collecting the new account information.
    AccountDialog dialog{this};

    // Stop account creation if the user cancels or closes the dialog.
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    try {
        // Create and persist the account through the service.
        const auto result = service_.create_account(dialog.account_name(), dialog.credentials());

        // Report account creation failures returned by the service.
        if (!result.has_value()) {
            QMessageBox::warning(this, "Account creation failed", "Unable to create the account.");

            return;
        }
    } catch (const std::exception&) {
        // Handle unexpected failures such as database errors.
        QMessageBox::critical(this, "Account creation failed",
                              "An unexpected error occurred while creating the account.");

        return;
    }

    try {
        // Refresh the account list after successful creation.
        refresh_accounts();
    } catch (const std::exception&) {
        // The account was saved, but the list could not be refreshed.
        QMessageBox::warning(this, "Account list refresh failed",
                             "The account was created, but the account list could not be refreshed.");
    }
}

// ACCOUNT EDITING
void MainWindow::edit_account() {
    // Prevent editing without a selected account.
    if (!selected_account_id_ || editing_account_id_) {
        return;
    }

    try {
        // Retrieve the latest account information.
        const auto account = service_.find_account_by_id(*selected_account_id_);

        if (!account) {
            clear_account_details();

            QMessageBox::warning(this, "Account retrieval failed", "The selected account no longer exists.");

            return;
        }

        // Populate the editor with the existing account.
        ui_->accountEditor->set_account(*account);

        // Preserve the identity of the account being edited.
        editing_account_id_ = account->id();

        // Hide any previously revealed credentials.
        const auto widgets =
            ui_->scrollAreaWidgetContents->findChildren<CredentialWidget*>(QString{}, Qt::FindDirectChildrenOnly);

        for (auto* widget : widgets) {
            widget->set_secrets_visible(false);
        }

        update_visibility_button();

        // Display the editor.
        set_edit_mode(true);

        ui_->accountEditor->focus_account_name();

    } catch (const std::exception&) {
        QMessageBox::critical(this, "Account retrieval failed",
                              "An unexpected error occurred while loading "
                              "the account for editing.");
    }
}

void MainWindow::save_account() {
    // Ensure an account is currently being edited.
    if (!editing_account_id_) {
        return;
    }

    // Validate the entered account information.
    if (!ui_->accountEditor->validate()) {
        return;
    }

    // Preserve the account identity before refreshing the model.
    const auto account_id = *editing_account_id_;

    try {
        // Persist the updated account through the service.
        const auto result =
            service_.update_account(account_id, ui_->accountEditor->account_name(), ui_->accountEditor->credentials());

        // Preserve the editor's contents if saving fails.
        if (!result) {
            QMessageBox::warning(this, "Account update failed", "Unable to update the account.");

            return;
        }

    } catch (const std::exception&) {
        QMessageBox::critical(this, "Account update failed",
                              "An unexpected error occurred while updating "
                              "the account.");

        return;
    }

    // Clear the editing state after successful persistence.
    editing_account_id_.reset();

    // Remove the previous editor contents.
    ui_->accountEditor->clear();

    // Return to the account details page.
    set_edit_mode(false);

    try {
        // Refresh summaries and restore the selected account.
        refresh_accounts();
        select_account(account_id);

    } catch (const std::exception&) {
        // Prevent outdated information from remaining visible.
        clear_account_details();

        QMessageBox::warning(this, "Account list refresh failed",
                             "The account was updated, but the account list "
                             "could not be refreshed.");
    }
}

// ACCOUNT SELECTION
void MainWindow::on_account_selected(const QModelIndex& index) {
    // Do not replace the displayed account during editing.
    if (editing_account_id_) {
        return;
    }

    // Retrieve the unique identifier of the selected account.
    const auto account_id = account_list_model_->account_id_at(index);

    // Clear the details if the index does not reference a valid account.
    if (!account_id.has_value()) {
        clear_account_details();
        return;
    }

    try {
        // Retrieve the complete account through the service.
        const auto account = service_.find_account_by_id(account_id.value());

        // The selected account may no longer exist in the repository.
        if (!account.has_value()) {
            clear_account_details();
            return;
        }

        // Display the retrieved account in the details panel.
        display_account(account.value());

    } catch (const std::exception&) {
        // Prevent outdated account information from remaining visible.
        clear_account_details();

        // Report unexpected account retrieval failures.
        QMessageBox::critical(this, "Account retrieval failed",
                              "An unexpected error occurred while retrieving the account.");
    }
}

void MainWindow::cancel_edit() {
    if (!editing_account_id_) {
        return;
    }

    // Discard all unsaved changes.
    editing_account_id_.reset();

    ui_->accountEditor->clear();

    // Restore the original account details page.
    set_edit_mode(false);

    ui_->editAccountButton->setFocus(Qt::OtherFocusReason);
}

void MainWindow::set_edit_mode(bool editing) {
    // Prevent navigation and account creation during editing.
    ui_->accountListPanel->setEnabled(!editing);

    // Switch between the account viewer and editor.
    ui_->accountDetailsStack->setCurrentWidget(editing ? ui_->editPage : ui_->viewPage);
}

// ACCOUNT LIST MANAGEMENT
void MainWindow::refresh_accounts() {
    // Retrieve account summaries without loading unnecessary credentials.
    auto summaries = service_.find_accounts_by_name(QString{});

    // Replace the account summaries displayed by the model.
    account_list_model_->set_accounts(std::move(summaries));
}

void MainWindow::select_account(const core::AccountId& id) {
    // Locate the account using its unique identity.
    for (int row = 0; row < account_list_model_->rowCount(); ++row) {

        const auto index = account_list_model_->index(row, 0);
        const auto account_id = account_list_model_->account_id_at(index);

        if (!account_id || *account_id != id) {
            continue;
        }

        // Restore the account selection.
        ui_->accountListView->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

        // Ensure the selected account is visible.
        ui_->accountListView->scrollTo(index);

        return;
    }

    // Clear the details if the account could not be located.
    clear_account_details();
}

void MainWindow::display_account(const core::Account& account) {
    // Remove credentials belonging to the previously selected account.
    clear_credentials();

    // Store the unique identity of the selected account.
    selected_account_id_ = account.id();

    // Enable actions requiring a selected account.
    ui_->editAccountButton->setEnabled(true);
    ui_->deleteAccountButton->setEnabled(true);

    // Ensure user-provided account names are interpreted as plain text.
    ui_->accountNameLabel->setTextFormat(Qt::PlainText);

    // Display the selected account's name in the details panel.
    ui_->accountNameLabel->setText(account.name());

    // Display an empty state if the account has no credentials.
    if (account.credentials().empty()) {
        auto* label = new QLabel("No credentials associated with this account.", ui_->scrollAreaWidgetContents);

        label->setObjectName("emptyCredentialsLabel");

        credentials_layout_->addWidget(label);

        return;
    }

    // Begin keyboard navigation after the master visibility button.
    QWidget* previous_widget = ui_->toggleSecretsButton;

    // Create a read-only widget for each credential.
    for (const auto& credential : account.credentials()) {
        auto* widget = new CredentialWidget(credential, ui_->scrollAreaWidgetContents);

        // Synchronise the master visibility button.
        connect(widget, &CredentialWidget::visibility_changed, this, &MainWindow::update_visibility_button);

        credentials_layout_->addWidget(widget);

        // Insert the credential's controls into the keyboard focus chain.
        for (auto* tab_widget : widget->tab_widgets()) {
            QWidget::setTabOrder(previous_widget, tab_widget);
            previous_widget = tab_widget;
        }
    }

    // The delete button follows the final credential control.
    QWidget::setTabOrder(previous_widget, ui_->deleteAccountButton);

    // Configure the master visibility button.
    update_visibility_button();
}

// CREDENTIAL VISIBILITY
void MainWindow::toggle_secrets_visibility() {
    // Retrieve the credential widgets belonging to the selected account.
    const auto widgets =
        ui_->scrollAreaWidgetContents->findChildren<CredentialWidget*>(QString{}, Qt::FindDirectChildrenOnly);

    // Determine whether any sensitive credential is currently visible.
    bool any_visible = false;

    for (const auto* widget : widgets) {
        if (widget->has_visible_secrets()) {
            any_visible = true;
            break;
        }
    }

    // Hide all credentials if any are visible; otherwise reveal all.
    for (auto* widget : widgets) {
        widget->set_secrets_visible(!any_visible);
    }

    // Synchronise the master visibility button.
    update_visibility_button();
}

void MainWindow::update_visibility_button() {
    // Retrieve the credential widgets belonging to the selected account.
    const auto widgets =
        ui_->scrollAreaWidgetContents->findChildren<CredentialWidget*>(QString{}, Qt::FindDirectChildrenOnly);

    bool has_secrets = false;
    bool any_visible = false;

    // Determine the combined visibility state of the credentials.
    for (const auto* widget : widgets) {
        has_secrets |= widget->has_secrets();
        any_visible |= widget->has_visible_secrets();
    }

    // Disable the action when no sensitive credentials are available.
    ui_->toggleSecretsButton->setEnabled(has_secrets);

    // Update the action according to the current visibility state.
    const QString description = any_visible ? "Hide all" : "Show all";

    ui_->toggleSecretsButton->setText(description);

    ui_->toggleSecretsButton->setIcon(QIcon::fromTheme(any_visible ? "view-hidden" : "view-visible"));

    ui_->toggleSecretsButton->setToolTip(any_visible ? "Hide all sensitive credentials"
                                                     : "Show all sensitive credentials");
}

void MainWindow::clear_account_details() {
    // Clear the account list selection without re-entering the selection handler.
    auto* selection_model = ui_->accountListView->selectionModel();

    {
        const QSignalBlocker blocker{selection_model};

        selection_model->clear();
    }

    // Reset the identity of the currently selected account.
    selected_account_id_.reset();

    // Remove all previously displayed credentials.
    clear_credentials();

    // Restore the default account details heading.
    ui_->accountNameLabel->setText("No account selected");

    // Disable actions that require a selected account.
    ui_->editAccountButton->setEnabled(false);
    ui_->deleteAccountButton->setEnabled(false);
}

void MainWindow::clear_credentials() {
    // Remove every item from the credentials layout.
    while (auto* item = credentials_layout_->takeAt(0)) {
        // Destroy the widget and its child widgets.
        delete item->widget();

        // Destroy the layout item itself.
        delete item;
    }

    // Reset the master visibility button.
    update_visibility_button();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    // Confirm before discarding an active editing session.
    if (editing_account_id_) {
        const auto result =
            QMessageBox::question(this, "Discard changes?", "Any unsaved changes will be lost. Close the application?",
                                  QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);

        if (result != QMessageBox::Discard) {
            event->ignore();
            return;
        }
    }

    QMainWindow::closeEvent(event);
}

// ACCOUNT DELETION
void MainWindow::delete_account() {
    // Prevent deletion without a selected account or during editing.
    if (!selected_account_id_ || editing_account_id_) {
        return;
    }

    // Preserve the identity of the account being deleted.
    const auto account_id = *selected_account_id_;

    // Confirm before permanently deleting the account.
    QMessageBox confirmation{this};

    confirmation.setIcon(QMessageBox::Warning);
    confirmation.setWindowTitle("Delete account?");
    confirmation.setTextFormat(Qt::PlainText);

    confirmation.setText(QString("Delete \"%1\"?").arg(ui_->accountNameLabel->text()));

    confirmation.setInformativeText("All credentials associated with this account will also be deleted.\n\n"
                                    "This action cannot be undone.");

    auto* delete_button = confirmation.addButton("Delete account", QMessageBox::DestructiveRole);

    auto* cancel_button = confirmation.addButton(QMessageBox::Cancel);

    // Prevent accidental deletion through Enter or Escape.
    confirmation.setDefaultButton(cancel_button);
    confirmation.setEscapeButton(cancel_button);

    confirmation.exec();

    // Stop account deletion unless explicitly confirmed.
    if (confirmation.clickedButton() != delete_button) {
        return;
    }

    try {
        // Delete the account through the service.
        const auto result = service_.delete_account(account_id);

        if (!result) {
            if (result.error() != core::DeleteAccountError::NotFound) {
                QMessageBox::warning(this, "Account deletion failed", "Unable to delete the account.");

                return;
            }

            QMessageBox::warning(this, "Account deletion failed", "The selected account no longer exists.");
        }

    } catch (const std::exception&) {
        QMessageBox::critical(this, "Account deletion failed",
                              "An unexpected error occurred while deleting "
                              "the account.");

        return;
    }

    // Remove the outdated account selection and details.
    ui_->accountListView->selectionModel()->clear();
    clear_account_details();

    try {
        // Refresh the account list after deletion.
        refresh_accounts();

    } catch (const std::exception&) {
        QMessageBox::warning(this, "Account list refresh failed",
                             "The account no longer exists, but the account "
                             "list could not be refreshed.");
    }
}

} // namespace ui
