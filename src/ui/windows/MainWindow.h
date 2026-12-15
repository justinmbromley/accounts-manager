#pragma once

#include "AccountListModel.h"
#include "ids/EntityIds.h"
#include <QMainWindow>
#include <memory>
#include <optional>

namespace core {
class Account;
class AccountService;
} // namespace core

namespace Ui {
class MainWindow;
}

namespace ui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::AccountService& service, QWidget* parent = nullptr);

    ~MainWindow() override;

private:
    /**
     * Opens a dialog for creating a new account.
     *
     * If the dialog is accepted, the entered account information
     * is passed to AccountService for validation and persistence.
     *
     * The account list is refreshed after successful creation.
     */
    void add_account();

    /**
     * Refreshes the account list using the accounts stored
     * in the repository.
     */
    void refresh_accounts();

    /**
     * Handles changes to the currently selected account.
     *
     * Retrieves the selected account through AccountService
     * and updates the account details panel.
     *
     * @param index The currently selected model index.
     */
    void on_account_selected(const QModelIndex& index);

    /**
     * Displays the account name and associated credentials
     * in the account details panel.
     *
     * @param account The account to display.
     */
    void display_account(const core::Account& account);

    // Unique identifier of the currently selected account, if any.
    std::optional<core::AccountId> selected_account_id_;

    /**
     * Clears the account details panel and disables
     * account-specific actions.
     */
    void clear_account_details();

    // Model providing account summaries to the account list view.
    AccountListModel* account_list_model_ = nullptr;

    std::unique_ptr<Ui::MainWindow> ui_;

    core::AccountService& service_;
};

} // namespace ui
