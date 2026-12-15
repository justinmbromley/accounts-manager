#include "MainWindow.h"

#include "AccountDialog.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "ui_MainWindow.h"

#include <QKeySequence>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>

#include <exception>
#include <utility>
#include <vector>

namespace ui {

MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()),
    service_(service) {

    // Initialise the widgets defined in MainWindow.ui.
    ui_->setupUi(this);

    // Set the initial splitter proportions.
    ui_->mainSplitter->setSizes({330, 660});

    // Create the model and associate it with the account list view.
    account_list_model_ = new AccountListModel(this);
    ui_->accountListView->setModel(account_list_model_);

    // Disable actions until an account is selected.
    ui_->editAccountButton->setEnabled(false);
    ui_->deleteAccountButton->setEnabled(false);

    // Open the account creation dialog when the button is clicked.
    connect(ui_->addAccountButton, &QPushButton::clicked, this, &MainWindow::add_account);

    // Allow Enter and Return to activate the Add account button
    // when it has keyboard focus.
    auto* add_account_shortcut = new QShortcut(ui_->addAccountButton);

    add_account_shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});

    // Restrict the shortcut to when the button has keyboard focus.
    add_account_shortcut->setContext(Qt::WidgetShortcut);

    // Prevent repeated activation when the key is held down.
    add_account_shortcut->setAutoRepeat(false);

    // Activate the button when the keyboard shortcut is triggered.
    connect(add_account_shortcut, &QShortcut::activated, ui_->addAccountButton, &QPushButton::click);

    // Populate the account list with existing accounts.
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

// ACCOUNT LIST MANAGEMENT

void MainWindow::refresh_accounts() {
    // Retrieve all accounts through the account service.
    const auto accounts = service_.list_accounts();

    // Convert the accounts into summaries for presentation.
    std::vector<core::AccountSummary> summaries;
    summaries.reserve(accounts.size());

    for (const auto& account : accounts) {
        summaries.push_back(core::to_account_summary(account));
    }

    // Replace the account summaries displayed by the model.
    account_list_model_->set_accounts(std::move(summaries));
}

void on_account_selected(const QModelIndex& index) {}

void display_account(const core::Account& account) {}

void clear_account_details() {}

} // namespace ui
