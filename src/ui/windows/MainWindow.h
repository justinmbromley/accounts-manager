#pragma once

#include "ids/EntityIds.h"

#include <QMainWindow>

#include <memory>
#include <optional>

class QModelIndex;
class QVBoxLayout;

namespace core {
class Account;
class AccountService;
} // namespace core

namespace Ui {
class MainWindow;
}

namespace ui {

class AccountListModel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::AccountService& service, QWidget* parent = nullptr);

    ~MainWindow() override;

private:
    // ACCOUNT CREATION

    /**
     * Opens a dialog for creating a new account.
     *
     * If the dialog is accepted, the entered account information
     * is passed to AccountService for validation and persistence.
     *
     * The account list is refreshed after successful creation.
     */
    void add_account();

    // ACCOUNT LIST MANAGEMENT

    /**
     * Refreshes the account list using the accounts stored
     * in the repository.
     *
     * Converts the retrieved accounts into summaries and replaces
     * the contents of the account list model.
     */
    void refresh_accounts();

    // ACCOUNT SELECTION

    /**
     * Handles changes to the currently selected account.
     *
     * Retrieves the selected account through AccountService
     * and updates the account details panel.
     *
     * Clears the account details if the index is invalid
     * or the account cannot be retrieved.
     *
     * @param index The currently selected model index.
     */
    void on_account_selected(const QModelIndex& index);

    /**
     * Displays the selected account in the account details panel
     * and stores its unique identifier.
     *
     * @param account The account to display.
     */
    void display_account(const core::Account& account);

    /**
     * Restores the account details panel to its unselected state.
     *
     * Resets the selected account identifier, clears displayed
     * account information and disables account-specific actions.
     */
    void clear_account_details();

    /**
     * Removes all credential widgets from the account details panel.
     *
     * Used when changing the selected account or clearing the
     * account details panel.
     */
    void clear_credentials();

    // Layout containing the credentials of the selected account.
    QVBoxLayout* credentials_layout_ = nullptr;

    // MEMBER VARIABLES

    // Provides access to the widgets defined in MainWindow.ui.
    std::unique_ptr<Ui::MainWindow> ui_;

    // Service responsible for account operations.
    core::AccountService& service_;

    // Model providing account summaries to the account list view.
    AccountListModel* account_list_model_ = nullptr;

    // Unique identifier of the currently selected account, if any.
    std::optional<core::AccountId> selected_account_id_;
};

} // namespace ui
