#pragma once

#include "ids/EntityIds.h"

#include <QWidget>

#include <memory>
#include <optional>

class QModelIndex;
class QVBoxLayout;

namespace core {
class Account;
class AccountService;
} // namespace core

namespace Ui {
class AccountsPage;
} // namespace Ui

namespace ui {

class AccountListModel;

/**
 * @brief Provides the account management interface for an unlocked vault.
 *
 * Coordinates account operations through AccountService and manages
 * account selection, credential display and account editing.
 */
class AccountsPage : public QWidget {
    Q_OBJECT

public:
    explicit AccountsPage(core::AccountService& service, QWidget* parent = nullptr);
    ~AccountsPage() override;

    /**
     * @brief Reports whether an account editing session is active.
     *
     * Used by the containing window to guard closing and future navigation.
     * An active session may or may not contain actual modifications.
     */
    [[nodiscard]] bool is_editing() const noexcept;

private:
    // ACCOUNT CREATION
    /** @brief Collects, creates and persists a new account. */
    void add_account();

    // ACCOUNT LIST MANAGEMENT
    /** @brief Refreshes the account list using stored account summaries. */
    void refresh_accounts();

    /** @brief Restores account selection using its unique identifier. */
    void select_account(const core::AccountId& id);

    // ACCOUNT SELECTION
    /** @brief Retrieves and displays the account referenced by the index. */
    void on_account_selected(const QModelIndex& index);

    /** @brief Displays the selected account and stores its identifier. */
    void display_account(const core::Account& account);

    /** @brief Restores the account details panel to its unselected state. */
    void clear_account_details();

    // CREDENTIAL DISPLAY
    /** @brief Removes all credential widgets from the details panel. */
    void clear_credentials();

    // CREDENTIAL VISIBILITY
    /** @brief Hides all revealed credentials, or reveals all when masked. */
    void toggle_secrets_visibility();

    /** @brief Synchronises the master visibility button with its credentials. */
    void update_visibility_button();

    // ACCOUNT EDITING
    /** @brief Retrieves the selected account and opens the editor. */
    void edit_account();

    /** @brief Validates and persists changes, retaining input on failure. */
    void save_account();

    /** @brief Discards unsaved changes and restores the account viewer. */
    void cancel_edit();

    /** @brief Switches between the account viewer and editor. */
    void set_edit_mode(bool editing);

    // ACCOUNT DELETION
    /** @brief Confirms and deletes the selected account and its credentials. */
    void delete_account();

    // MEMBER VARIABLES
    std::unique_ptr<Ui::AccountsPage> ui_;
    core::AccountService& service_;
    AccountListModel* account_list_model_ = nullptr;
    QVBoxLayout* credentials_layout_ = nullptr;
    std::optional<core::AccountId> selected_account_id_;
    std::optional<core::AccountId> editing_account_id_;
};

} // namespace ui
