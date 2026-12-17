#include "MainWindow.h"

#include "Account.h"
#include "AccountDialog.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "CredentialWidget.h"
#include "ui_MainWindow.h"

#include <QAbstractItemView>
#include <QIcon>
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

    ui_->setupUi(this);

    // Navigate through credential fields rather than the scroll area itself.
    ui_->credentialsScrollArea->setFocusPolicy(Qt::NoFocus);

    // CREDENTIAL LAYOUT
    // Arrange credential widgets vertically at the top of the details panel.
    credentials_layout_ = new QVBoxLayout(ui_->scrollAreaWidgetContents);
    credentials_layout_->setAlignment(Qt::AlignTop);

    // Set the initial splitter proportions.
    ui_->mainSplitter->setSizes({330, 660});

    // ACCOUNT LIST
    // Configure the account list model and selection behaviour.
    account_list_model_ = new AccountListModel(this);

    ui_->accountListView->setModel(account_list_model_);
    ui_->accountListView->setSelectionMode(QAbstractItemView::SingleSelection);

    // ACCOUNT SELECTION
    auto* selection_model = ui_->accountListView->selectionModel();

    // Display the selected account or clear the details if none is selected.
    connect(selection_model, &QItemSelectionModel::selectionChanged, this, [this, selection_model]() {
        const auto indices = selection_model->selectedIndexes();

        on_account_selected(indices.isEmpty() ? QModelIndex{} : indices.front());
    });

    // Clear outdated details whenever the account list is reset.
    connect(account_list_model_, &QAbstractItemModel::modelReset, this, &MainWindow::clear_account_details);

    // ACCOUNT CREATION
    connect(ui_->addAccountButton, &QPushButton::clicked, this, &MainWindow::add_account);

    // Allow Enter and Return to activate the focused add account button.
    auto* add_account_shortcut = new QShortcut(ui_->addAccountButton);

    add_account_shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});

    add_account_shortcut->setContext(Qt::WidgetShortcut);
    add_account_shortcut->setAutoRepeat(false);

    connect(add_account_shortcut, &QShortcut::activated, ui_->addAccountButton, &QPushButton::click);

    // CREDENTIAL VISIBILITY
    // Toggle all sensitive credentials belonging to the selected account.
    connect(ui_->toggleSecretsButton, &QPushButton::clicked, this, &MainWindow::toggle_secrets_visibility);

    // INITIAL STATE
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

} // namespace ui
