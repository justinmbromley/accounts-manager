#include "MainWindow.h"

#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "ui_MainWindow.h"

#include <utility>
#include <vector>

namespace ui {

MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()),
    service_(service) {

    ui_->setupUi(this);

    // Set the initial splitter proportions.
    ui_->mainSplitter->setSizes({330, 660});

    // Create the model and associate it with the account list view.
    account_list_model_ = new AccountListModel(this);
    ui_->accountListView->setModel(account_list_model_);

    // Disable actions until an account is selected.
    ui_->editAccountButton->setEnabled(false);
    ui_->deleteAccountButton->setEnabled(false);

    // Populate the account list with existing accounts.
    refresh_accounts();
}

MainWindow::~MainWindow() = default;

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

} // namespace ui
