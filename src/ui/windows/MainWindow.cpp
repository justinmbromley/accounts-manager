#include "MainWindow.h"

#include "Account.h"
#include "AccountDialog.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "CredentialWidget.h"
#include "ui_MainWindow.h"

#include <QAbstractItemView>
#include <QItemSelectionModel>
#include <QKeySequence>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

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

    // Create the layout for dynamically displaying account credentials.
    credentials_layout_ = new QVBoxLayout(ui_->scrollAreaWidgetContents);

    // Keep credential widgets aligned towards the top of the scroll area.
    credentials_layout_->setAlignment(Qt::AlignTop);

    // Set the initial splitter proportions.
    ui_->mainSplitter->setSizes({330, 660});

    // Create the model and associate it with the account list view.
    account_list_model_ = new AccountListModel(this);
    ui_->accountListView->setModel(account_list_model_);

    // Restrict the account list to a single selected account.
    ui_->accountListView->setSelectionMode(QAbstractItemView::SingleSelection);

    // Initialise the account details panel to its unselected state.
    clear_account_details();

    // ACCOUNT SELECTION
    // Retrieve the selection model associated with the account list.
    auto* selection_model = ui_->accountListView->selectionModel();

    // Respond whenever the selected account changes.
    connect(selection_model, &QItemSelectionModel::selectionChanged, this, [this, selection_model]() {
        const auto indices = selection_model->selectedIndexes();

        // Pass an invalid index if no account is selected.
        on_account_selected(indices.isEmpty() ? QModelIndex{} : indices.front());
    });

    // Clear outdated account details whenever the model is reset.
    connect(account_list_model_, &QAbstractItemModel::modelReset, this, &MainWindow::clear_account_details);

    // ACCOUNT CREATION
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

// ACCOUNT SELECTION
void MainWindow::on_account_selected(const QModelIndex& index) {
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

    // Create a read-only widget for each credential.
    for (const auto& credential : account.credentials()) {
        auto* widget = new CredentialWidget(credential, ui_->scrollAreaWidgetContents);

        credentials_layout_->addWidget(widget);
    }
}

void MainWindow::clear_account_details() {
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
}

} // namespace ui
