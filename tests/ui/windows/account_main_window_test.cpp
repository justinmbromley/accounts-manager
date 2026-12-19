#include "Account.h"
#include "AccountDialog.h"
#include "AccountEditor.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "Credential.h"
#include "CredentialListEditor.h"
#include "CredentialType.h"
#include "CredentialWidget.h"
#include "InMemoryAccountRepository.h"
#include "MainWindow.h"
#include "SecretEdit.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialogButtonBox>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListView>
#include <QMessageBox>
#include <QModelIndex>
#include <QPushButton>
#include <QStringList>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <QtTest>

#include <expected>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

class FailingAccountRepository : public data::InMemoryAccountRepository {
public:
    bool reject_add = false;
    bool throw_on_add = false;
    bool throw_on_find = false;
    bool throw_on_search = false;
    bool reject_update = false;
    bool throw_on_update = false;

    std::expected<void, core::CreateAccountError> add(const core::Account& account) override {
        if (throw_on_add) {
            throw std::runtime_error("Forced account creation failure");
        }

        if (reject_add) {
            return std::unexpected(core::CreateAccountError::AlreadyExists);
        }

        return InMemoryAccountRepository::add(account);
    }

    std::optional<core::Account> find_by_id(const core::AccountId& id) const override {
        if (throw_on_find) {
            throw std::runtime_error("Forced account retrieval failure");
        }

        return InMemoryAccountRepository::find_by_id(id);
    }

    std::vector<core::AccountSummary> find_accounts_by_name(const QString& query) const override {
        if (throw_on_search) {
            throw std::runtime_error("Forced account list refresh failure");
        }

        return InMemoryAccountRepository::find_accounts_by_name(query);
    }

    std::expected<void, core::UpdateAccountError> update(const core::Account& account) override {
        if (throw_on_update) {
            throw std::runtime_error("Forced account update failure");
        }

        if (reject_update) {
            return std::unexpected(core::UpdateAccountError::NotFound);
        }

        return InMemoryAccountRepository::update(account);
    }
};

struct ModalResult {
    int account_dialog_count = 0;
    QStringList message_titles;
    QStringList message_texts;
    QString error;
};

template <typename Action>
ModalResult run_modal_action(Action&& action, const QString& account_name = {}, bool accept_dialog = false,
                             QMessageBox::StandardButton message_button = QMessageBox::Ok) {
    ModalResult result;

    QTimer timer;

    QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
        auto* modal = QApplication::activeModalWidget();

        if (!modal) {
            return;
        }

        // Handle account creation dialogs.
        if (auto* dialog = qobject_cast<ui::AccountDialog*>(modal)) {
            ++result.account_dialog_count;

            auto* name_field = dialog->findChild<QLineEdit*>("accountNameLineEdit");

            auto* button_box = dialog->findChild<QDialogButtonBox*>("buttonBox");

            if (!name_field || !button_box) {
                result.error = "Required account dialog widgets not found.";

                dialog->reject();
                return;
            }

            name_field->setText(account_name);

            // Retrieve the appropriate confirmation or cancellation button.
            auto* button = button_box->button(accept_dialog ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel);

            if (!button) {
                result.error = "Required dialog button not found.";

                dialog->reject();
                return;
            }

            // Simulate the user's action.
            button->click();

            // Prevent the test from hanging if the dialog fails to close.
            if (dialog->isVisible()) {
                result.error = "Account dialog did not close.";

                dialog->reject();
            }

            return;
        }

        // Record and dismiss warning or error message boxes.
        if (auto* message_box = qobject_cast<QMessageBox*>(modal)) {
            result.message_titles.push_back(message_box->windowTitle());
            result.message_texts.push_back(message_box->text());

            if (auto* button = message_box->button(message_button)) {
                button->click();
            } else {
                result.error = "Required message box button not found.";
                message_box->reject();
            }

            return;
        }
        // Prevent unexpected modal widgets from blocking the test.
        result.error = "Unexpected modal widget.";

        modal->close();
    });

    timer.start(10);

    std::forward<Action>(action)();

    timer.stop();

    return result;
}

} // namespace

class AccountMainWindowTest : public QObject {
    Q_OBJECT

private slots:
    // Test setup and cleanup.
    void init();
    void cleanup();

    // Account selection tests.
    void initial_empty_state_test();
    void select_account_test();
    void change_selected_account_test();
    void clear_selection_test();
    void model_reset_clears_selection_test();

    // Account selection failure tests.
    void select_missing_account_test();
    void select_account_retrieval_failure_test();

    // Account creation tests.
    void add_account_success_test();
    void add_account_cancelled_test();
    void add_account_failure_test();
    void add_account_exception_test();
    void add_account_refresh_failure_test();

    // Keyboard interaction tests.
    void add_account_keyboard_shortcut_test_data();
    void add_account_keyboard_shortcut_test();

    // Account editing and saving.
    void edit_account_test();
    void edit_missing_account_test();
    void edit_account_retrieval_failure_test();
    void save_account_success_test();
    void save_modified_credentials_test();
    void save_invalid_account_test();
    void save_account_failure_test_data();
    void save_account_failure_test();
    void save_account_refresh_failure_test();
    void save_account_keyboard_shortcut_test();
    void cancel_edit_test();

    // Window closing.
    void close_without_editing_test();
    void close_while_editing_test_data();
    void close_while_editing_test();

    // Credential display
    void displays_account_credentials_test();
    void change_selection_replaces_credentials_test();
    void account_without_credentials_test();
    void duplicate_account_names_display_correct_credentials_test();

    // Account-wide credential visibility
    void toggle_all_secrets_test();
    void individual_visibility_synchronises_button_test();
    void account_selection_resets_visibility_test();
    void toggle_secrets_button_state_test();

    // Credential keyboard navigation
    void credential_tab_order_test();

private:
    // Retrieves the first model index matching the supplied value and role.
    QModelIndex find_account_index(const QString& value, int role = ui::AccountListModel::NameRole) const;

    // Retrieves the credential widgets currently displayed.
    QList<ui::CredentialWidget*> credential_widgets() const;

    // Retrieves the underlying values of the displayed credential fields.
    QStringList credential_values() const;

    QList<ui::SecretEdit*> credential_fields() const;
    ui::SecretEdit* find_credential_field(const QString& accessible_name) const;
    std::optional<core::AccountId> select_gmail();
    QLineEdit* account_name_edit() const;

    // Application dependencies.
    std::unique_ptr<FailingAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::MainWindow> window_;

    // Non-owning pointers to the widgets under test.
    QListView* account_list_view_ = nullptr;
    QLabel* account_name_label_ = nullptr;
    QPushButton* add_account_button_ = nullptr;
    QPushButton* edit_account_button_ = nullptr;
    QPushButton* delete_account_button_ = nullptr;

    // Container holding the displayed credential widgets.
    QWidget* credentials_container_ = nullptr;

    // Model associated with the account list view.
    ui::AccountListModel* account_list_model_ = nullptr;

    // Secrets view
    QPushButton* toggle_secrets_button_ = nullptr;

    // Account editing controls.
    ui::AccountEditor* account_editor_ = nullptr;
    QPushButton* save_account_button_ = nullptr;
    QPushButton* cancel_edit_button_ = nullptr;
    QWidget* account_list_panel_ = nullptr;
    QStackedWidget* account_details_stack_ = nullptr;
    QWidget* edit_page_ = nullptr;
    QWidget* view_page_ = nullptr;
};

// TEST SETUP AND CLEANUP
void AccountMainWindowTest::init() {
    // Create a fresh repository and service for each test.
    repository_ = std::make_unique<FailingAccountRepository>();
    service_ = std::make_unique<core::AccountService>(*repository_);

    // Populate the repository with accounts containing different credentials.
    QVERIFY(service_
                ->create_account("Gmail", {core::Credential{core::CredentialType::Email, "user@gmail.com"},
                                           core::Credential{core::CredentialType::Password, "gmailPassword"}})
                .has_value());

    QVERIFY(service_->create_account("GitHub", {core::Credential{core::CredentialType::Username, "github_user"}})
                .has_value());

    // Create an account without any credentials.
    QVERIFY(service_->create_account("Steam").has_value());

    // Construct the main window using the populated repository.
    window_ = std::make_unique<ui::MainWindow>(*service_);

    // Retrieve the widgets defined in MainWindow.ui.
    account_list_view_ = window_->findChild<QListView*>("accountListView");

    account_name_label_ = window_->findChild<QLabel*>("accountNameLabel");

    add_account_button_ = window_->findChild<QPushButton*>("addAccountButton");

    edit_account_button_ = window_->findChild<QPushButton*>("editAccountButton");

    delete_account_button_ = window_->findChild<QPushButton*>("deleteAccountButton");

    credentials_container_ = window_->findChild<QWidget*>("scrollAreaWidgetContents");

    toggle_secrets_button_ = window_->findChild<QPushButton*>("toggleSecretsButton");

    account_editor_ = window_->findChild<ui::AccountEditor*>("accountEditor");
    save_account_button_ = window_->findChild<QPushButton*>("saveAccountButton");
    cancel_edit_button_ = window_->findChild<QPushButton*>("cancelEditButton");
    account_list_panel_ = window_->findChild<QWidget*>("accountListPanel");
    account_details_stack_ = window_->findChild<QStackedWidget*>("accountDetailsStack");
    edit_page_ = window_->findChild<QWidget*>("editPage");
    view_page_ = window_->findChild<QWidget*>("viewPage");

    // Verify that the required widgets exist.
    QVERIFY(account_list_view_);
    QVERIFY(account_name_label_);
    QVERIFY(add_account_button_);
    QVERIFY(edit_account_button_);
    QVERIFY(delete_account_button_);
    QVERIFY(credentials_container_);
    QVERIFY(toggle_secrets_button_);
    QVERIFY(account_editor_);
    QVERIFY(save_account_button_);
    QVERIFY(cancel_edit_button_);
    QVERIFY(account_list_panel_);
    QVERIFY(account_details_stack_);
    QVERIFY(edit_page_);
    QVERIFY(view_page_);
    QVERIFY(account_name_edit());

    // Retrieve the account list model from the list view.
    account_list_model_ = qobject_cast<ui::AccountListModel*>(account_list_view_->model());

    QVERIFY(account_list_model_);

    // All three sample accounts should have been loaded.
    QCOMPARE(account_list_model_->rowCount(), 3);
}

void AccountMainWindowTest::cleanup() {
    // Reset non-owning pointers before destroying the window.
    account_list_view_ = nullptr;
    account_name_label_ = nullptr;
    add_account_button_ = nullptr;
    edit_account_button_ = nullptr;
    delete_account_button_ = nullptr;
    credentials_container_ = nullptr;
    account_list_model_ = nullptr;
    toggle_secrets_button_ = nullptr;
    account_editor_ = nullptr;
    save_account_button_ = nullptr;
    cancel_edit_button_ = nullptr;
    account_list_panel_ = nullptr;
    account_details_stack_ = nullptr;
    edit_page_ = nullptr;
    view_page_ = nullptr;

    // Destroy dependencies in reverse construction order.
    window_.reset();
    service_.reset();
    repository_.reset();
}

// HELPER FUNCTIONS
QModelIndex AccountMainWindowTest::find_account_index(const QString& value, int role) const {
    // Search the model for the first exact match in the requested role.
    const auto matches = account_list_model_->match(account_list_model_->index(0, 0), role, value, 1, Qt::MatchExactly);

    // Return an invalid index if no matching account was found.
    if (matches.isEmpty()) {
        return {};
    }

    return matches.front();
}

QList<ui::CredentialWidget*> AccountMainWindowTest::credential_widgets() const {
    // Retrieve the credential widgets within the details panel.
    return credentials_container_->findChildren<ui::CredentialWidget*>();
}

QStringList AccountMainWindowTest::credential_values() const {
    QStringList values;

    // Retrieve every displayed credential widget.
    for (const auto* widget : credential_widgets()) {
        // Retrieve the read-only fields belonging to the credential.
        const auto fields = widget->findChildren<QLineEdit*>();

        // Collect the underlying credential values.
        for (const auto* field : fields) {
            values.push_back(field->text());
        }
    }

    return values;
}

QList<ui::SecretEdit*> AccountMainWindowTest::credential_fields() const {
    return credentials_container_->findChildren<ui::SecretEdit*>();
}

std::optional<core::AccountId> AccountMainWindowTest::select_gmail() {
    const auto index = find_account_index("Gmail");

    if (!index.isValid()) {
        return std::nullopt;
    }

    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    return account_list_model_->account_id_at(index);
}

QLineEdit* AccountMainWindowTest::account_name_edit() const {
    return account_editor_->findChild<QLineEdit*>("accountNameLineEdit");
}

ui::SecretEdit* AccountMainWindowTest::find_credential_field(const QString& accessible_name) const {

    for (auto* field : credential_fields()) {
        if (field->accessibleName() == accessible_name) {
            return field;
        }
    }

    return nullptr;
}

// INITIAL STATE
void AccountMainWindowTest::initial_empty_state_test() {
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());

    // No account should initially be selected.
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // The details panel should display its default heading.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    // Actions requiring a selected account should be disabled.
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());

    // No credentials should be displayed initially.
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());
}

// ACCOUNT SELECTION
void AccountMainWindowTest::select_account_test() {
    // Retrieve the model index of the Gmail account.
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    // Select the account through Qt's selection model.
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    // Verify that the account is selected.
    QVERIFY(account_list_view_->selectionModel()->isSelected(index));

    // Verify that the selected account's name is displayed.
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Account-specific actions should now be available.
    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());
}

void AccountMainWindowTest::change_selected_account_test() {
    // Retrieve the model indices of both accounts.
    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");

    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Select the Gmail account.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Change the selection to the GitHub account.
    selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect);

    // Verify that the selection has changed.
    QVERIFY(!selection_model->isSelected(gmail_index));
    QVERIFY(selection_model->isSelected(github_index));

    // Verify that the displayed account has changed.
    QCOMPARE(account_name_label_->text(), QString{"GitHub"});
}

// CLEARING ACCOUNT DETAILS
void AccountMainWindowTest::clear_selection_test() {
    // Retrieve the model index of the Gmail account.
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Select an account before clearing the selection.
    selection_model->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Verify that credentials are displayed before clearing the selection.
    QCOMPARE(credential_widgets().size(), 2);

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());

    // Clear the current account selection.
    selection_model->clearSelection();

    // Verify that all previously displayed credentials have been removed.
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    // Verify that no account remains selected.
    QVERIFY(!selection_model->hasSelection());

    // Verify that the default account heading is restored.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    // Account-specific actions should be disabled.
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
}

void AccountMainWindowTest::model_reset_clears_selection_test() {
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    // Verify the state before resetting the model.
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());

    // Reset the model.
    account_list_model_->set_accounts({});

    // Verify that the model and selection have been cleared.
    QCOMPARE(account_list_model_->rowCount(), 0);
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // Verify that previous credentials have been removed.
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    // Account-specific actions should now be disabled.
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
}
void AccountMainWindowTest::select_missing_account_test() {
    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");

    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Select Gmail and display its credentials.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    // Retrieve the identity of the GitHub account.
    const auto github_id = account_list_model_->account_id_at(github_index);

    QVERIFY(github_id.has_value());

    // Remove GitHub without refreshing the account list model.
    QVERIFY(service_->delete_account(github_id.value()).has_value());

    QVERIFY(!service_->find_account_by_id(github_id.value()).has_value());

    // The model still contains the outdated account summary.
    QCOMPARE(account_list_model_->rowCount(), 3);

    // Attempt to select the account that no longer exists.
    selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect);

    // Previously displayed account information must be cleared.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
}

void AccountMainWindowTest::select_account_retrieval_failure_test() {
    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");

    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Display a valid account before forcing a retrieval failure.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    // Force subsequent repository retrievals to throw.
    repository_->throw_on_find = true;

    const auto result = run_modal_action(
        [&]() { selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect); });

    repository_->throw_on_find = false;

    // Verify that the appropriate error message was displayed.
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 0);

    QCOMPARE(result.message_titles, QStringList{"Account retrieval failed"});

    QCOMPARE(result.message_texts, QStringList{"An unexpected error occurred while retrieving the account."});

    // No outdated or partially retrieved credentials should remain.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());

    // Verify that account selection can recover after the failure.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);
}

void AccountMainWindowTest::add_account_success_test() {
    const auto gmail_index = find_account_index("Gmail");

    QVERIFY(gmail_index.isValid());

    // Select an existing account before creating another.
    account_list_view_->selectionModel()->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    const QString name = "Discord";

    // Open and accept the account creation dialog.
    const auto result = run_modal_action([&]() { add_account_button_->click(); }, name, true);

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_titles.isEmpty());

    // Verify that the account was persisted.
    const auto accounts = service_->find_accounts_by_name(name);

    QCOMPARE(accounts.size(), 1);
    QCOMPARE(accounts.front().name, name);

    // Verify that the model was refreshed.
    QCOMPARE(account_list_model_->rowCount(), 4);

    const auto index = find_account_index(name);

    QVERIFY(index.isValid());

    // Verify that the model references the persisted account.
    const auto account_id = account_list_model_->account_id_at(index);

    QVERIFY(account_id.has_value());

    QCOMPARE(account_id.value(), accounts.front().id);

    // Refreshing the model should clear the previous selection.
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(credential_widgets().isEmpty());

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
}

void AccountMainWindowTest::add_account_cancelled_test() {
    const auto gmail_index = find_account_index("Gmail");

    QVERIFY(gmail_index.isValid());

    // Select an account before opening the creation dialog.
    account_list_view_->selectionModel()->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    const QString name = "Discord";

    const auto result = run_modal_action([&]() { add_account_button_->click(); }, name, false);

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_titles.isEmpty());

    // No new account should have been persisted.
    QVERIFY(service_->find_accounts_by_name(name).empty());

    QCOMPARE(service_->list_accounts().size(), std::size_t{3});

    // The account list should remain unchanged.
    QCOMPARE(account_list_model_->rowCount(), 3);

    QVERIFY(!find_account_index(name).isValid());

    // Cancelling should preserve the existing selection and details.
    QVERIFY(account_list_view_->selectionModel()->isSelected(gmail_index));

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);
}

void AccountMainWindowTest::add_account_failure_test() {
    repository_->reject_add = true;

    const QString name = "Discord";

    const auto result = run_modal_action([&]() { add_account_button_->click(); }, name, true);

    repository_->reject_add = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);

    // An expected creation failure should display a warning.
    QCOMPARE(result.message_titles, QStringList{"Account creation failed"});

    QCOMPARE(result.message_texts, QStringList{"Unable to create the account."});

    // Verify that no account was created.
    QVERIFY(service_->find_accounts_by_name(name).empty());

    QCOMPARE(service_->list_accounts().size(), std::size_t{3});

    // Verify that the account list remains unchanged.
    QCOMPARE(account_list_model_->rowCount(), 3);

    QVERIFY(!find_account_index(name).isValid());
}

void AccountMainWindowTest::add_account_exception_test() {
    repository_->throw_on_add = true;

    const QString name = "Discord";

    const auto result = run_modal_action([&]() { add_account_button_->click(); }, name, true);

    repository_->throw_on_add = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);

    // An unexpected exception should display a critical error.
    QCOMPARE(result.message_titles, QStringList{"Account creation failed"});

    QCOMPARE(result.message_texts, QStringList{"An unexpected error occurred while creating the account."});

    // Verify that no account was persisted.
    QVERIFY(service_->find_accounts_by_name(name).empty());

    QCOMPARE(service_->list_accounts().size(), std::size_t{3});

    // The existing model should remain unchanged.
    QCOMPARE(account_list_model_->rowCount(), 3);

    QVERIFY(!find_account_index(name).isValid());
}

void AccountMainWindowTest::add_account_refresh_failure_test() {
    const auto gmail_index = find_account_index("Gmail");

    QVERIFY(gmail_index.isValid());

    // Select an existing account.
    account_list_view_->selectionModel()->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Allow account creation but prevent listing accounts.
    repository_->throw_on_search = true;

    const QString name = "Discord";

    const auto result = run_modal_action([&]() { add_account_button_->click(); }, name, true);

    repository_->throw_on_search = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);

    // The error should specifically concern refreshing the account list.
    QCOMPARE(result.message_titles, QStringList{"Account list refresh failed"});

    QCOMPARE(result.message_texts,
             QStringList{"The account was created, but the account list could not be refreshed."});

    // Verify that the account was successfully persisted despite
    // the subsequent refresh failure.
    const auto accounts = service_->find_accounts_by_name(name);

    QCOMPARE(accounts.size(), 1);
    QCOMPARE(accounts.front().name, name);

    QCOMPARE(service_->list_accounts().size(), std::size_t{4});

    // The model should still contain the original three accounts.
    QCOMPARE(account_list_model_->rowCount(), 3);

    QVERIFY(!find_account_index(name).isValid());

    // Existing account details should remain intact because
    // the model was never reset.
    QVERIFY(account_list_view_->selectionModel()->isSelected(gmail_index));

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    QCOMPARE(credential_widgets().size(), 2);
}

void AccountMainWindowTest::add_account_keyboard_shortcut_test_data() {
    QTest::addColumn<int>("key");

    QTest::newRow("return") << static_cast<int>(Qt::Key_Return);
    QTest::newRow("enter") << static_cast<int>(Qt::Key_Enter);
}

void AccountMainWindowTest::add_account_keyboard_shortcut_test() {
    QFETCH(int, key);

    // Show and activate the main window.
    window_->show();
    window_->activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(window_.get()));

    // Give the Add account button keyboard focus.
    add_account_button_->setFocus();

    QTRY_VERIFY(add_account_button_->hasFocus());

    const QString name = "Discord";

    // Activate the account creation dialog using the keyboard.
    const auto result =
        run_modal_action([&]() { QTest::keyClick(add_account_button_, static_cast<Qt::Key>(key)); }, name, true);

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_titles.isEmpty());

    // Verify that the account list was refreshed.
    QCOMPARE(account_list_model_->rowCount(), 4);

    QVERIFY(find_account_index(name).isValid());

    // Verify that the account was persisted.
    const auto accounts = service_->find_accounts_by_name(name);

    QCOMPARE(accounts.size(), 1);
    QCOMPARE(accounts.front().name, name);
}
// ACCOUNT EDITING
void AccountMainWindowTest::edit_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());

    // Start with a revealed password in the details view.
    toggle_secrets_button_->click();
    auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(password->is_revealed());

    edit_account_button_->click();

    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
    QVERIFY(!account_list_panel_->isEnabled());
    QVERIFY(!account_list_view_->isEnabled());
    QVERIFY(!add_account_button_->isEnabled());
    QCOMPARE(account_editor_->account_name(), original->name());
    QVERIFY(account_editor_->credentials() == original->credentials());
    QVERIFY(!password->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::edit_missing_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    QVERIFY(service_->delete_account(*id).has_value());

    const auto result = run_modal_action([&]() { edit_account_button_->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_titles, QStringList{"Account retrieval failed"});
    QCOMPARE(result.message_texts, QStringList{"The selected account no longer exists."});
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(!edit_account_button_->isEnabled());
}

void AccountMainWindowTest::edit_account_retrieval_failure_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    repository_->throw_on_find = true;
    const auto result = run_modal_action([&]() { edit_account_button_->click(); });
    repository_->throw_on_find = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_titles, QStringList{"Account retrieval failed"});
    QCOMPARE(result.message_texts, QStringList{"An unexpected error occurred while loading the account for editing."});
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(account_editor_->account_name().isEmpty());
    QVERIFY(account_editor_->credentials().empty());

    // Editing can be retried after recovery.
    edit_account_button_->click();
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
}

void AccountMainWindowTest::save_account_success_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);

    account_name_edit()->setText("  Personal Gmail  ");
    save_account_button_->click();

    const auto updated = service_->find_account_by_id(*id);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->name(), QString{"Personal Gmail"});
    QCOMPARE(updated->id(), original->id());
    QCOMPARE(updated->created_at(), original->created_at());
    QVERIFY(updated->credentials() == original->credentials());

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());
    QCOMPARE(account_name_label_->text(), QString{"Personal Gmail"});
    QCOMPARE(account_list_model_->rowCount(), 3);
    QVERIFY(!find_account_index("Gmail").isValid());
    const auto index = find_account_index("Personal Gmail");
    QVERIFY(index.isValid());
    QVERIFY(account_list_view_->selectionModel()->isSelected(index));
    QVERIFY(account_list_model_->account_id_at(index) == id);
    QVERIFY(account_editor_->account_name().isEmpty());
    QVERIFY(account_editor_->credentials().empty());
    const auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(!password->is_revealed());
}

void AccountMainWindowTest::save_modified_credentials_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);

    // Exercise saving a complete collection; row interaction is tested separately.
    auto credentials = original->credentials();
    credentials.erase(credentials.begin());
    credentials.front().value = QString{"changedPassword"};
    credentials.insert(credentials.begin(), core::Credential{core::CredentialType::Username, "new_user"});
    auto* list = account_editor_->findChild<ui::CredentialListEditor*>("credentialListEditor");
    QVERIFY(list);
    list->set_credentials(credentials);
    save_account_button_->click();

    const auto updated = service_->find_account_by_id(*id);
    QVERIFY(updated.has_value());
    QVERIFY(updated->credentials() == credentials);
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    const auto values = credential_values();
    QCOMPARE(values.size(), 2);
    QVERIFY(values.contains("new_user"));
    QVERIFY(values.contains("changedPassword"));
}

void AccountMainWindowTest::save_invalid_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("   ");

    const auto result = run_modal_action([&]() { save_account_button_->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QVERIFY(result.message_titles.isEmpty());
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
    QVERIFY(!account_list_panel_->isEnabled());
    auto* error = account_editor_->findChild<QLabel*>("accountNameErrorLabel");
    QVERIFY(error);
    QVERIFY(!error->isHidden());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
    QCOMPARE(stored->updated_at(), original->updated_at());
}

void AccountMainWindowTest::save_account_failure_test_data() {
    QTest::addColumn<bool>("throws");
    QTest::addColumn<QString>("message");
    QTest::newRow("expected-error") << false << QString{"Unable to update the account."};
    QTest::newRow("exception") << true << QString{"An unexpected error occurred while updating the account."};
}

void AccountMainWindowTest::save_account_failure_test() {
    QFETCH(bool, throws);
    QFETCH(QString, message);
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Unsaved Gmail");

    repository_->reject_update = !throws;
    repository_->throw_on_update = throws;
    const auto result = run_modal_action([&]() { save_account_button_->click(); });
    repository_->reject_update = false;
    repository_->throw_on_update = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_titles, QStringList{"Account update failed"});
    QCOMPARE(result.message_texts, QStringList{message});
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
    QVERIFY(!account_list_panel_->isEnabled());
    QCOMPARE(account_editor_->account_name(), QString{"Unsaved Gmail"});
    QVERIFY(account_editor_->credentials() == original->credentials());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
    QCOMPARE(stored->updated_at(), original->updated_at());

    // Retrying must save the retained input.
    save_account_button_->click();
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QCOMPARE(account_name_label_->text(), QString{"Unsaved Gmail"});
}

void AccountMainWindowTest::save_account_refresh_failure_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Personal Gmail");
    repository_->throw_on_search = true;
    const auto result = run_modal_action([&]() { save_account_button_->click(); });
    repository_->throw_on_search = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_titles, QStringList{"Account list refresh failed"});
    QCOMPARE(result.message_texts, QStringList{"The account was updated, but the account list could not be refreshed."});
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), QString{"Personal Gmail"});
    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());
    QVERIFY(account_editor_->account_name().isEmpty());
    QVERIFY(account_editor_->credentials().empty());
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(find_account_index("Gmail").isValid());
    QVERIFY(!find_account_index("Personal Gmail").isValid());
}

void AccountMainWindowTest::save_account_keyboard_shortcut_test() {
    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    edit_account_button_->click();
    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
    QTRY_VERIFY(account_name_edit()->hasFocus());
    account_name_edit()->setText("Shortcut Gmail");
    QTest::keyClick(account_name_edit(), Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE(account_details_stack_->currentWidget(), view_page_);
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), QString{"Shortcut Gmail"});
}

void AccountMainWindowTest::cancel_edit_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Unsaved Gmail");
    auto* list = account_editor_->findChild<ui::CredentialListEditor*>("credentialListEditor");
    QVERIFY(list);
    list->clear();
    cancel_edit_button_->click();

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);
    QVERIFY(account_list_panel_->isEnabled());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    const auto index = find_account_index("Gmail");
    QVERIFY(index.isValid());
    QVERIFY(account_list_view_->selectionModel()->isSelected(index));
    QVERIFY(account_editor_->account_name().isEmpty());
    QVERIFY(account_editor_->credentials().empty());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
    QCOMPARE(stored->updated_at(), original->updated_at());
}

// WINDOW CLOSING
void AccountMainWindowTest::close_without_editing_test() {
    window_->show();
    bool closed = false;
    const auto result = run_modal_action([&]() { closed = window_->close(); });
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QVERIFY(result.message_titles.isEmpty());
    QVERIFY(closed);
    QVERIFY(!window_->isVisible());
}

void AccountMainWindowTest::close_while_editing_test_data() {
    QTest::addColumn<bool>("discard");
    QTest::newRow("discard") << true;
    QTest::newRow("cancel") << false;
}

void AccountMainWindowTest::close_while_editing_test() {
    QFETCH(bool, discard);
    window_->show();
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Unsaved Gmail");

    bool closed = false;
    const auto result = run_modal_action([&]() { closed = window_->close(); }, {}, false,
                                         discard ? QMessageBox::Discard : QMessageBox::Cancel);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_titles, QStringList{"Discard changes?"});
    QCOMPARE(result.message_texts, QStringList{"Any unsaved changes will be lost. Close the application?"});
    QCOMPARE(closed, discard);
    QCOMPARE(window_->isVisible(), !discard);
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
    QCOMPARE(stored->updated_at(), original->updated_at());

    if (!discard) {
        QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
        QCOMPARE(account_editor_->account_name(), QString{"Unsaved Gmail"});
        QVERIFY(!account_list_panel_->isEnabled());
    }
}

// CREDENTIAL DISPLAY
void AccountMainWindowTest::displays_account_credentials_test() {
    // Retrieve the model index of the Gmail account.
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    // Select the account.
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    // Verify that the correct account is displayed.
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Gmail contains two credentials.
    QCOMPARE(credential_widgets().size(), 2);

    // Retrieve the displayed credential values.
    const auto values = credential_values();

    QCOMPARE(values.size(), 2);

    // Verify that both credentials are displayed.
    QVERIFY(values.contains("user@gmail.com"));
    QVERIFY(values.contains("gmailPassword"));
}

void AccountMainWindowTest::change_selection_replaces_credentials_test() {
    // Retrieve the model indices of both accounts.
    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");

    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Select Gmail.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(credential_widgets().size(), 2);

    const auto gmail_values = credential_values();

    QVERIFY(gmail_values.contains("user@gmail.com"));
    QVERIFY(gmail_values.contains("gmailPassword"));

    // Change the selected account to GitHub.
    selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"GitHub"});

    // Only GitHub's credential should remain.
    QCOMPARE(credential_widgets().size(), 1);

    QCOMPARE(credential_values(), QStringList{"github_user"});
}

void AccountMainWindowTest::account_without_credentials_test() {
    const auto gmail_index = find_account_index("Gmail");
    const auto steam_index = find_account_index("Steam");

    QVERIFY(gmail_index.isValid());
    QVERIFY(steam_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();

    // Select an account containing credentials.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(credential_widgets().size(), 2);

    // Select an account without credentials.
    selection_model->setCurrentIndex(steam_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Steam"});

    // Accounts without credentials can still be edited or deleted.
    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());

    // No previous credentials should remain.
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    // Verify that the empty credentials message is displayed.
    const auto* label = credentials_container_->findChild<QLabel*>("emptyCredentialsLabel");

    QVERIFY(label);

    QCOMPARE(label->text(), QString{"No credentials associated with this account."});

    // Select an account containing credentials again.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    // The empty credentials message should be removed.
    QVERIFY(!credentials_container_->findChild<QLabel*>("emptyCredentialsLabel"));

    QCOMPARE(credential_widgets().size(), 2);
}

void AccountMainWindowTest::duplicate_account_names_display_correct_credentials_test() {
    // Create another Gmail account with different credentials.
    const auto result =
        service_->create_account("Gmail", {core::Credential{core::CredentialType::Email, "work@gmail.com"},
                                           core::Credential{core::CredentialType::Password, "workPassword"}});

    QVERIFY(result.has_value());

    // Repopulate the model with the updated repository contents.
    std::vector<core::AccountSummary> summaries;

    const auto accounts = service_->list_accounts();

    summaries.reserve(accounts.size());

    for (const auto& account : accounts) {
        summaries.push_back(core::to_account_summary(account));
    }

    account_list_model_->set_accounts(std::move(summaries));

    QCOMPARE(account_list_model_->rowCount(), 4);

    // Find both Gmail accounts using their distinct identifiers.
    const auto personal_index = find_account_index("user@gmail.com", ui::AccountListModel::IdentifierRole);

    const auto work_index = find_account_index("work@gmail.com", ui::AccountListModel::IdentifierRole);

    QVERIFY(personal_index.isValid());
    QVERIFY(work_index.isValid());

    // Verify that the indices refer to different accounts.
    QVERIFY(personal_index != work_index);

    auto* selection_model = account_list_view_->selectionModel();

    // Select the personal Gmail account.
    selection_model->setCurrentIndex(personal_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    const auto personal_values = credential_values();

    QCOMPARE(personal_values.size(), 2);

    QVERIFY(personal_values.contains("user@gmail.com"));
    QVERIFY(personal_values.contains("gmailPassword"));
    QVERIFY(!personal_values.contains("workPassword"));

    // Select the work Gmail account.
    selection_model->setCurrentIndex(work_index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    const auto work_values = credential_values();

    QCOMPARE(work_values.size(), 2);

    // Verify that credentials belong to the correct account.
    QVERIFY(work_values.contains("work@gmail.com"));
    QVERIFY(work_values.contains("workPassword"));

    // Personal credentials must no longer be displayed.
    QVERIFY(!work_values.contains("user@gmail.com"));
    QVERIFY(!work_values.contains("gmailPassword"));
}

void AccountMainWindowTest::toggle_all_secrets_test() {
    const auto index = find_account_index("Gmail");
    QVERIFY(index.isValid());

    const auto account_id = account_list_model_->account_id_at(index);
    QVERIFY(account_id.has_value());

    const auto account = service_->find_account_by_id(*account_id);
    QVERIFY(account.has_value());

    auto credentials = account->credentials();
    credentials.emplace_back(core::CredentialType::Pin, "1234");
    credentials.emplace_back(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"});
    QVERIFY(service_->update_account(*account_id, account->name(), credentials).has_value());

    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    const auto fields = credential_fields();

    QCOMPARE(fields.size(), 5);

    int sensitive_count = 0;

    for (const auto* field : fields) {
        if (field->is_secret()) {
            ++sensitive_count;
        }

        QVERIFY(!field->is_revealed());

        QCOMPARE(field->echoMode(), field->is_secret() ? QLineEdit::Password : QLineEdit::Normal);
    }

    QCOMPARE(sensitive_count, 3);

    QVERIFY(toggle_secrets_button_->isEnabled());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    // Reveal all sensitive credentials.
    toggle_secrets_button_->click();

    for (const auto* field : fields) {
        QCOMPARE(field->is_revealed(), field->is_secret());
        QCOMPARE(field->echoMode(), QLineEdit::Normal);
    }

    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    // Mask all sensitive credentials.
    toggle_secrets_button_->click();

    for (const auto* field : fields) {
        QVERIFY(!field->is_revealed());

        QCOMPARE(field->echoMode(), field->is_secret() ? QLineEdit::Password : QLineEdit::Normal);
    }

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::individual_visibility_synchronises_button_test() {
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    auto* field = find_credential_field("Password");

    QVERIFY(field);
    QVERIFY(field->is_secret());
    QVERIFY(!field->is_revealed());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    // Reveal an individual credential.
    field->set_revealed(true);

    QVERIFY(field->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    // Hide it using the master button.
    toggle_secrets_button_->click();

    QVERIFY(!field->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    // Reveal it using the master button.
    toggle_secrets_button_->click();

    QVERIFY(field->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    // Hide the individual credential.
    field->set_revealed(false);

    QVERIFY(!field->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::account_selection_resets_visibility_test() {
    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");
    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());

    auto* selection_model = account_list_view_->selectionModel();
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);
    toggle_secrets_button_->click();

    const auto* revealed = find_credential_field("Password");
    QVERIFY(revealed);
    QVERIFY(revealed->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect);
    QVERIFY(!toggle_secrets_button_->isEnabled());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);
    QVERIFY(toggle_secrets_button_->isEnabled());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    const auto* field = find_credential_field("Password");

    QVERIFY(field);
    QVERIFY(field->is_secret());
    QVERIFY(!field->is_revealed());

    QCOMPARE(field->echoMode(), QLineEdit::Password);
}

void AccountMainWindowTest::toggle_secrets_button_state_test() {
    auto* selection_model = account_list_view_->selectionModel();

    const auto gmail_index = find_account_index("Gmail");
    const auto github_index = find_account_index("GitHub");
    const auto steam_index = find_account_index("Steam");

    QVERIFY(gmail_index.isValid());
    QVERIFY(github_index.isValid());
    QVERIFY(steam_index.isValid());

    // No account is initially selected.
    QVERIFY(!toggle_secrets_button_->isEnabled());

    // Gmail contains a sensitive credential.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QVERIFY(toggle_secrets_button_->isEnabled());

    // GitHub contains only an ordinary credential.
    selection_model->setCurrentIndex(github_index, QItemSelectionModel::ClearAndSelect);

    QVERIFY(!toggle_secrets_button_->isEnabled());

    // Steam contains no credentials.
    selection_model->setCurrentIndex(steam_index, QItemSelectionModel::ClearAndSelect);

    QVERIFY(!toggle_secrets_button_->isEnabled());

    // Return to an account containing sensitive credentials.
    selection_model->setCurrentIndex(gmail_index, QItemSelectionModel::ClearAndSelect);

    QVERIFY(toggle_secrets_button_->isEnabled());

    // Clear the current selection.
    selection_model->clearSelection();

    QVERIFY(!toggle_secrets_button_->isEnabled());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::credential_tab_order_test() {
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    const auto account_id = account_list_model_->account_id_at(index);

    QVERIFY(account_id.has_value());

    const auto account = service_->find_account_by_id(*account_id);

    QVERIFY(account.has_value());

    // Preserve the existing credentials.
    auto credentials = account->credentials();

    // Include a compound credential in the focus chain.
    credentials.emplace_back(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"});

    QVERIFY(service_->update_account(*account_id, account->name(), credentials).has_value());

    // Show and activate the main window.
    window_->show();
    window_->activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(window_.get()));

    // Display the selected account.
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    const auto widgets = credential_widgets();

    QCOMPARE(widgets.size(), 3);

    auto* email_field = find_credential_field("Email");
    auto* password_field = find_credential_field("Password");
    auto* question_field = find_credential_field("Security question");
    auto* answer_field = find_credential_field("Security question answer");

    QVERIFY(email_field);
    QVERIFY(password_field);
    QVERIFY(question_field);
    QVERIFY(answer_field);

    // Construct the expected focus order independently of tab_widgets().
    QList<QWidget*> expected{toggle_secrets_button_};

    const QList<QLineEdit*> fields{email_field, password_field, question_field, answer_field};

    for (auto* field : fields) {
        auto* copy_button = field->parentWidget()->findChild<QToolButton*>("copyCredentialButton");

        QVERIFY(copy_button);

        expected.append(field);
        expected.append(copy_button);
    }

    expected.append(delete_account_button_);

    // Wait for dynamically created credential controls to become visible.
    for (auto* tab_widget : expected) {
        QTRY_VERIFY_WITH_TIMEOUT(tab_widget->isVisible(), 1000);
    }

    // Begin navigation at the master visibility button.
    toggle_secrets_button_->setFocus();

    QTRY_VERIFY_WITH_TIMEOUT(toggle_secrets_button_->hasFocus(), 1000);

    // Verify forward keyboard navigation.
    for (qsizetype i = 1; i < expected.size(); ++i) {
        QTest::keyClick(expected.at(i - 1), Qt::Key_Tab);

        QTRY_COMPARE_WITH_TIMEOUT(QApplication::focusWidget(), expected.at(i), 500);
    }

    // Verify reverse keyboard navigation.
    for (qsizetype i = expected.size() - 1; i > 0; --i) {
        QTest::keyClick(expected.at(i), Qt::Key_Backtab, Qt::ShiftModifier);

        QTRY_COMPARE_WITH_TIMEOUT(QApplication::focusWidget(), expected.at(i - 1), 500);
    }
}
QTEST_MAIN(AccountMainWindowTest)

#include "account_main_window_test.moc"
