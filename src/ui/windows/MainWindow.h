#pragma once

#include "ids/EntityIds.h"

#include <QMainWindow>

#include <memory>
#include <optional>

class QModelIndex;
class QVBoxLayout;
class QCloseEvent;

namespace core {
class Account;
class AccountService;
} // namespace core

namespace Ui {
class MainWindow;
} // namespace Ui

namespace ui {

class AccountListModel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::AccountService& service, QWidget* parent = nullptr);

    ~MainWindow() override;

protected:
    /**
     * Confirms before closing the application when an
     * account is being edited.
     *
     * @param event The window close event.
     */
    void closeEvent(QCloseEvent* event) override;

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

    // CREDENTIAL DISPLAY

    /**
     * Removes all credential widgets from the account details panel.
     *
     * Used when changing the selected account or clearing the
     * account details panel.
     */
    void clear_credentials();

    // CREDENTIAL VISIBILITY

    /**
     * Toggles the visibility of all sensitive credentials
     * belonging to the selected account.
     *
     * If any sensitive credential is visible, all are masked.
     * Otherwise, all sensitive credentials are revealed.
     */
    void toggle_secrets_visibility();

    /**
     * Synchronises the master visibility button with the current
     * visibility state of the displayed credentials.
     *
     * Updates the button's text, icon and tooltip, and disables
     * it when no sensitive credentials are available.
     */
    void update_visibility_button();

    // ACCOUNT EDITING
    /**
     * Opens the selected account in the account editor.
     *
     * Retrieves the latest account information, populates the
     * editor and prevents account navigation during editing.
     */
    void edit_account();

    /**
     * Validates and persists the edited account.
     *
     * Preserves unsaved input if persistence fails.
     * Restores the account selection after a successful update.
     */
    void save_account();

    /**
     * Discards unsaved changes and restores the account viewer.
     *
     * Does not modify the stored account.
     */
    void cancel_edit();

    /**
     * Switches between the account viewer and editor.
     *
     * @param editing Whether editing mode should be active.
     */
    void set_edit_mode(bool editing);

    // ACCOUNT LIST MANAGEMENT
    /**
     * Selects an account using its unique identifier.
     *
     * Used to restore selection after refreshing the account list.
     *
     * @param id The identifier of the account to select.
     */
    void select_account(const core::AccountId& id);

    // ACCOUNT DELETION
    /**
     * Confirms and deletes the currently selected account.
     *
     * All credentials associated with the account are also
     * removed. The account list is refreshed after successful
     * deletion.
     */
    void delete_account();

    // MEMBER VARIABLES

    // Provides access to the widgets defined in MainWindow.ui.
    std::unique_ptr<Ui::MainWindow> ui_;

    // Service responsible for account operations.
    core::AccountService& service_;

    // Model providing account summaries to the account list view.
    AccountListModel* account_list_model_ = nullptr;

    // Layout containing the credentials of the selected account.
    QVBoxLayout* credentials_layout_ = nullptr;

    // Unique identifier of the currently selected account.
    std::optional<core::AccountId> selected_account_id_;

    // Unique identifier of the account currently being edited.
    std::optional<core::AccountId> editing_account_id_;
};

} // namespace ui
