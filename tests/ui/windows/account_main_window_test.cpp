#include "Account.h"
#include "AccountDialog.h"
#include "AccountEditor.h"
#include "AccountErrors.h"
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
#include "SecurityPage.h"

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
#include <QSignalSpy>
#include <QStackedWidget>
#include <QStringList>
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
    bool throw_on_remove = false;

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

    std::expected<void, core::DeleteAccountError> remove(const core::AccountId& id) override {
        if (throw_on_remove) {
            throw std::runtime_error("Forced account deletion failure");
        }
        return InMemoryAccountRepository::remove(id);
    }
};

struct ModalOptions {
    QString account_name;
    bool accept_dialog = false;
    QMessageBox::StandardButton message_button = QMessageBox::Ok;
    bool confirm_deletion = false;
};

struct ModalResult {
    int account_dialog_count = 0;
    int deletion_dialog_count = 0;
    bool deletion_cancel_is_safe = false;
    QList<QMessageBox::Icon> message_icons;
    QStringList message_titles;
    QString error;
};

// Handles synchronous modal dialogs without relying on their exact wording.
// The timer runs inside the nested event loop created by QDialog::exec().
template <typename Action> ModalResult run_modal_action(Action&& action, const ModalOptions& options = {}) {
    ModalResult result;
    QTimer timer;
    QTimer watchdog;
    watchdog.setSingleShot(true);

    QObject::connect(&timer, &QTimer::timeout, &timer, [&]() {
        auto* modal = QApplication::activeModalWidget();
        if (!modal) {
            return;
        }

        if (auto* dialog = qobject_cast<ui::AccountDialog*>(modal)) {
            ++result.account_dialog_count;
            auto* name = dialog->findChild<QLineEdit*>("accountNameLineEdit");
            auto* buttons = dialog->findChild<QDialogButtonBox*>("buttonBox");
            auto* button =
                buttons ? buttons->button(options.accept_dialog ? QDialogButtonBox::Ok : QDialogButtonBox::Cancel)
                        : nullptr;
            if (!name || !button) {
                result.error = "Required account dialog controls not found.";
                dialog->reject();
                return;
            }

            name->setText(options.account_name);
            button->click();
            if (dialog->isVisible()) {
                result.error = "Account dialog did not close.";
                dialog->reject();
            }
            return;
        }

        if (auto* box = qobject_cast<QMessageBox*>(modal)) {
            QAbstractButton* destructive = nullptr;
            int destructive_count = 0;
            for (auto* button : box->buttons()) {
                if (box->buttonRole(button) == QMessageBox::DestructiveRole &&
                    box->standardButton(button) == QMessageBox::NoButton) {
                    destructive = button;
                    ++destructive_count;
                }
            }

            QAbstractButton* button = nullptr;
            if (destructive_count > 0) {
                ++result.deletion_dialog_count;
                auto* cancel = box->button(QMessageBox::Cancel);
                result.deletion_cancel_is_safe =
                    cancel && box->defaultButton() == cancel && box->escapeButton() == cancel;
                if (destructive_count == 1 && cancel) {
                    button = options.confirm_deletion ? destructive : cancel;
                }
            } else {
                result.message_icons.push_back(box->icon());
                result.message_titles.push_back(box->windowTitle());
                button = box->button(options.message_button);
            }

            if (!button || !button->isEnabled()) {
                result.error = "Required message box button not found or disabled.";
                box->reject();
                return;
            }
            button->click();
            if (box->isVisible()) {
                result.error = "Message box did not close.";
                box->reject();
            }
            return;
        }

        result.error = "Unexpected modal widget.";
        if (auto* dialog = qobject_cast<QDialog*>(modal)) {
            dialog->reject();
        } else {
            modal->close();
        }
    });

    // Reject a modal that has not completed before the deadline.
    // A process-level timeout is also needed for a blocked GUI thread.
    QObject::connect(&watchdog, &QTimer::timeout, &watchdog, [&]() {
        result.error = "Modal action timed out.";
        if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            dialog->reject();
        }
    });

    timer.start(10);
    watchdog.start(5000);
    std::forward<Action>(action)();
    timer.stop();
    watchdog.stop();
    return result;
}

} // namespace

class AccountMainWindowTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // Selection and display
    void initial_empty_state_test();
    void select_account_test();
    void change_selection_replaces_credentials_test();
    void clear_selection_test();
    void model_reset_clears_selection_test();
    void select_missing_account_test();
    void select_account_retrieval_failure_test();
    void account_without_credentials_test();
    void duplicate_account_names_display_correct_credentials_test();

    // Creation
    void add_account_success_test();
    void add_account_cancelled_test();
    void add_account_failure_test_data();
    void add_account_failure_test();
    void add_account_refresh_failure_test();
    void add_account_keyboard_shortcut_test_data();
    void add_account_keyboard_shortcut_test();

    // Editing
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

    // Deletion
    void delete_account_success_test();
    void delete_account_cancelled_test();
    void delete_missing_account_test();
    void delete_account_exception_test();
    void delete_account_refresh_failure_test();

    // Window closing
    void close_without_editing_test();
    void close_while_editing_test_data();
    void close_while_editing_test();

    // Visibility and keyboard navigation
    void toggle_all_secrets_test();
    void individual_visibility_synchronises_button_test();
    void account_selection_resets_visibility_test();
    void toggle_secrets_button_state_test();
    void credential_tab_order_test();

    // Vault Locking
    void lock_without_editing_test();
    void lock_while_editing_test_data();
    void lock_while_editing_test();

    // Security page navigation.
    void security_navigation_test();
    void security_navigation_while_editing_test();

    void leaving_security_clears_passwords_test_data();
    void leaving_security_clears_passwords_test();

    void security_password_change_signal_test();
    void lock_from_security_test();

private:
    // Security page helpers.
    QToolButton* find_navigation_button(const QString& text) const;
    ui::SecurityPage* security_page() const;

    void populate_security_passwords();
    void verify_security_passwords_cleared();

    // Existing helpers.
    QModelIndex find_account_index(const QString& value, int role = ui::AccountListModel::NameRole) const;
    std::optional<core::AccountId> select_account(const QString& value, int role = ui::AccountListModel::NameRole);
    std::optional<core::AccountId> select_gmail();
    QList<ui::SecretEdit*> credential_fields() const;
    QStringList credential_values() const;
    ui::SecretEdit* find_credential_field(const QString& accessible_name) const;
    QLineEdit* account_name_edit() const;
    ui::CredentialListEditor* credential_list_editor() const;
    void verify_empty_account_details() const;
    bool is_editing() const;
    bool is_viewing() const;

    // Owned dependencies.
    std::unique_ptr<FailingAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::MainWindow> window_;

    // Widget observers.
    QStackedWidget* account_details_stack_ = nullptr;

    QWidget* view_page_ = nullptr;
    QWidget* edit_page_ = nullptr;

    QLabel* account_name_label_ = nullptr;
    QListView* account_list_view_ = nullptr;

    QPushButton* add_account_button_ = nullptr;
    QPushButton* edit_account_button_ = nullptr;
    QPushButton* delete_account_button_ = nullptr;
    QPushButton* toggle_secrets_button_ = nullptr;
    QPushButton* save_account_button_ = nullptr;
    QPushButton* cancel_edit_button_ = nullptr;
    QPushButton* lock_vault_button_ = nullptr;

    QWidget* credentials_container_ = nullptr;
    QWidget* account_list_panel_ = nullptr;

    ui::AccountEditor* account_editor_ = nullptr;
    ui::AccountListModel* account_list_model_ = nullptr;
};

void AccountMainWindowTest::init() {
    repository_ = std::make_unique<FailingAccountRepository>();
    service_ = std::make_unique<core::AccountService>(*repository_);

    QVERIFY(service_->create_account("Gmail", {core::Credential{core::CredentialType::Email, "user@gmail.com"},
                                               core::Credential{core::CredentialType::Password, "gmailPassword"}}));
    QVERIFY(service_->create_account("GitHub", {core::Credential{core::CredentialType::Username, "github_user"}}));
    QVERIFY(service_->create_account("Steam"));

    window_ = std::make_unique<ui::MainWindow>(*service_);

    account_details_stack_ = window_->findChild<QStackedWidget*>("accountDetailsStack");
    QVERIFY(account_details_stack_);

    view_page_ = account_details_stack_->findChild<QWidget*>("viewPage");
    edit_page_ = account_details_stack_->findChild<QWidget*>("editPage");
    QVERIFY(view_page_);
    QVERIFY(edit_page_);

    // AccountEditor also has an accountNameLabel. Look only in the viewer.
    account_name_label_ = view_page_->findChild<QLabel*>("accountNameLabel");

    account_list_view_ = window_->findChild<QListView*>("accountListView");
    add_account_button_ = window_->findChild<QPushButton*>("addAccountButton");
    edit_account_button_ = window_->findChild<QPushButton*>("editAccountButton");
    delete_account_button_ = window_->findChild<QPushButton*>("deleteAccountButton");
    credentials_container_ = view_page_->findChild<QWidget*>("scrollAreaWidgetContents");
    toggle_secrets_button_ = window_->findChild<QPushButton*>("toggleSecretsButton");
    account_editor_ = edit_page_->findChild<ui::AccountEditor*>("accountEditor");
    save_account_button_ = window_->findChild<QPushButton*>("saveAccountButton");
    cancel_edit_button_ = window_->findChild<QPushButton*>("cancelEditButton");
    account_list_panel_ = window_->findChild<QWidget*>("accountListPanel");
    lock_vault_button_ = window_->findChild<QPushButton*>("lockVaultButton");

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
    QVERIFY(account_name_edit());
    QVERIFY(credential_list_editor());
    QVERIFY(lock_vault_button_);

    account_list_model_ = qobject_cast<ui::AccountListModel*>(account_list_view_->model());
    QVERIFY(account_list_model_);
}

void AccountMainWindowTest::cleanup() {
    // Destroy dependencies in reverse construction order. Widget observers
    // are reassigned in init() and are never used after window destruction.
    window_.reset();
    service_.reset();
    repository_.reset();
}

QModelIndex AccountMainWindowTest::find_account_index(const QString& value, int role) const {
    const auto matches = account_list_model_->match(account_list_model_->index(0, 0), role, value, 1, Qt::MatchExactly);
    return matches.isEmpty() ? QModelIndex{} : matches.front();
}

std::optional<core::AccountId> AccountMainWindowTest::select_account(const QString& value, int role) {
    const auto index = find_account_index(value, role);
    if (!index.isValid()) {
        return std::nullopt;
    }
    const auto id = account_list_model_->account_id_at(index);
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    return id;
}

std::optional<core::AccountId> AccountMainWindowTest::select_gmail() { return select_account("Gmail"); }

QList<ui::SecretEdit*> AccountMainWindowTest::credential_fields() const {
    return credentials_container_->findChildren<ui::SecretEdit*>();
}

QStringList AccountMainWindowTest::credential_values() const {
    QStringList values;
    for (const auto* field : credential_fields()) {
        values.push_back(field->text());
    }
    return values;
}

ui::SecretEdit* AccountMainWindowTest::find_credential_field(const QString& accessible_name) const {
    for (auto* field : credential_fields()) {
        if (field->accessibleName() == accessible_name) {
            return field;
        }
    }
    return nullptr;
}

QLineEdit* AccountMainWindowTest::account_name_edit() const {
    return account_editor_->findChild<QLineEdit*>("accountNameLineEdit");
}

ui::CredentialListEditor* AccountMainWindowTest::credential_list_editor() const {
    return account_editor_->findChild<ui::CredentialListEditor*>("credentialListEditor");
}

void AccountMainWindowTest::verify_empty_account_details() const {
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});
    QVERIFY(credential_fields().isEmpty());
    QVERIFY(credentials_container_->findChildren<ui::CredentialWidget*>().isEmpty());
    QVERIFY(!credentials_container_->findChild<QLabel*>("emptyCredentialsLabel"));
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
    QVERIFY(!toggle_secrets_button_->isEnabled());
}

bool AccountMainWindowTest::is_editing() const {
    return account_details_stack_->currentWidget() == edit_page_ && !account_list_panel_->isEnabled();
}

bool AccountMainWindowTest::is_viewing() const {
    return account_details_stack_->currentWidget() == view_page_ && account_list_panel_->isEnabled();
}

// SELECTION AND DISPLAY
void AccountMainWindowTest::initial_empty_state_test() {
    QCOMPARE(account_list_model_->rowCount(), 3);
    QVERIFY(is_viewing());
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::select_account_test() {
    QVERIFY(select_gmail().has_value());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());

    const auto values = credential_values();
    QCOMPARE(values.size(), 2);
    QVERIFY(values.contains("user@gmail.com"));
    QVERIFY(values.contains("gmailPassword"));
}

void AccountMainWindowTest::change_selection_replaces_credentials_test() {
    QVERIFY(select_gmail().has_value());
    QVERIFY(credential_values().contains("gmailPassword"));

    QVERIFY(select_account("GitHub").has_value());
    QCOMPARE(account_name_label_->text(), QString{"GitHub"});
    QCOMPARE(credential_values(), QStringList{"github_user"});
}

void AccountMainWindowTest::clear_selection_test() {
    QVERIFY(select_gmail().has_value());
    account_list_view_->selectionModel()->clearSelection();
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::model_reset_clears_selection_test() {
    QVERIFY(select_gmail().has_value());
    account_list_model_->set_accounts({});
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::select_missing_account_test() {
    QVERIFY(select_gmail().has_value());
    const auto index = find_account_index("GitHub");
    QVERIFY(index.isValid());
    const auto id = account_list_model_->account_id_at(index);
    QVERIFY(id.has_value());

    // Deliberately leave a stale summary in the list.
    QVERIFY(service_->delete_account(*id).has_value());
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
    // Regression: the view and selected_account_id_ must agree.
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
}

void AccountMainWindowTest::select_account_retrieval_failure_test() {
    QVERIFY(select_gmail().has_value());
    const auto index = find_account_index("GitHub");
    QVERIFY(index.isValid());
    repository_->throw_on_find = true;
    const auto result = run_modal_action(
        [&]() { account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect); });
    repository_->throw_on_find = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Critical});
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // Retrying the same row must work, not just switching to a different row.
    QVERIFY(select_account("GitHub").has_value());
    QCOMPARE(credential_values(), QStringList{"github_user"});
}

void AccountMainWindowTest::account_without_credentials_test() {
    QVERIFY(select_gmail().has_value());
    QVERIFY(select_account("Steam").has_value());
    QCOMPARE(account_name_label_->text(), QString{"Steam"});
    QVERIFY(credential_fields().isEmpty());
    QVERIFY(credentials_container_->findChild<QLabel*>("emptyCredentialsLabel"));
    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());

    QVERIFY(select_gmail().has_value());
    QVERIFY(!credentials_container_->findChild<QLabel*>("emptyCredentialsLabel"));
    QVERIFY(credential_values().contains("gmailPassword"));
}

void AccountMainWindowTest::duplicate_account_names_display_correct_credentials_test() {
    QVERIFY(service_->create_account("Gmail", {core::Credential{core::CredentialType::Email, "work@gmail.com"},
                                               core::Credential{core::CredentialType::Password, "workPassword"}}));
    account_list_model_->set_accounts(service_->find_accounts_by_name(QString{}));

    const auto personal = select_account("user@gmail.com", ui::AccountListModel::IdentifierRole);
    QVERIFY(personal.has_value());
    const auto personal_values = credential_values();
    QCOMPARE(personal_values.size(), 2);
    QVERIFY(personal_values.contains("user@gmail.com"));
    QVERIFY(personal_values.contains("gmailPassword"));

    const auto work = select_account("work@gmail.com", ui::AccountListModel::IdentifierRole);
    QVERIFY(work.has_value());
    QVERIFY(*personal != *work);
    const auto work_values = credential_values();
    QCOMPARE(work_values.size(), 2);
    QVERIFY(work_values.contains("work@gmail.com"));
    QVERIFY(work_values.contains("workPassword"));
}

// CREATION
void AccountMainWindowTest::add_account_success_test() {
    QVERIFY(select_gmail().has_value());
    const auto result =
        run_modal_action([&]() { add_account_button_->click(); }, {.account_name = "Discord", .accept_dialog = true});
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_icons.isEmpty());

    const auto accounts = service_->find_accounts_by_name("Discord");
    QCOMPARE(accounts.size(), 1);
    const auto index = find_account_index("Discord");
    QVERIFY(index.isValid());
    QVERIFY(account_list_model_->account_id_at(index) == std::optional{accounts.front().id});
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::add_account_cancelled_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto result = run_modal_action([&]() { add_account_button_->click(); }, {.account_name = "Discord"});
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_icons.isEmpty());
    QVERIFY(service_->find_accounts_by_name("Discord").empty());
    QVERIFY(!find_account_index("Discord").isValid());
    QVERIFY(account_list_view_->selectionModel()->hasSelection());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(credential_values().contains("gmailPassword"));
}

void AccountMainWindowTest::add_account_failure_test_data() {
    QTest::addColumn<bool>("throws");
    QTest::newRow("expected-error") << false;
    QTest::newRow("exception") << true;
}

void AccountMainWindowTest::add_account_failure_test() {
    QFETCH(bool, throws);
    repository_->reject_add = !throws;
    repository_->throw_on_add = throws;
    const auto result =
        run_modal_action([&]() { add_account_button_->click(); }, {.account_name = "Discord", .accept_dialog = true});
    repository_->reject_add = false;
    repository_->throw_on_add = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.account_dialog_count, 1);
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{throws ? QMessageBox::Critical : QMessageBox::Warning});
    QVERIFY(service_->find_accounts_by_name("Discord").empty());
    QVERIFY(!find_account_index("Discord").isValid());
    QCOMPARE(account_list_model_->rowCount(), 3);
}

void AccountMainWindowTest::add_account_refresh_failure_test() {
    QVERIFY(select_gmail().has_value());
    repository_->throw_on_search = true;
    const auto result =
        run_modal_action([&]() { add_account_button_->click(); }, {.account_name = "Discord", .accept_dialog = true});
    repository_->throw_on_search = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.account_dialog_count, 1);
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Warning});
    QCOMPARE(result.message_titles, QStringList{"Account list refresh failed"});
    // Persistence succeeded even though the list remains stale.
    QCOMPARE(service_->find_accounts_by_name("Discord").size(), 1);
    QVERIFY(!find_account_index("Discord").isValid());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(account_list_view_->selectionModel()->hasSelection());
}

void AccountMainWindowTest::add_account_keyboard_shortcut_test_data() {
    QTest::addColumn<int>("key");
    QTest::newRow("return") << static_cast<int>(Qt::Key_Return);
    QTest::newRow("enter") << static_cast<int>(Qt::Key_Enter);
}

void AccountMainWindowTest::add_account_keyboard_shortcut_test() {
    QFETCH(int, key);
    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    add_account_button_->setFocus();
    QTRY_VERIFY(add_account_button_->hasFocus());

    // The creation workflow is tested separately; just verify the shortcut opens it.
    const auto result = run_modal_action([&]() { QTest::keyClick(add_account_button_, static_cast<Qt::Key>(key)); });
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.account_dialog_count, 1);
    QVERIFY(result.message_icons.isEmpty());
}

// EDITING
void AccountMainWindowTest::edit_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());

    toggle_secrets_button_->click();
    auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(password->is_revealed());

    edit_account_button_->click();
    QVERIFY(is_editing());
    QCOMPARE(account_editor_->account_name(), original->name());
    QVERIFY(account_editor_->credentials() == original->credentials());
    // Re-entering the viewer must not expose a previously revealed password.
    cancel_edit_button_->click();
    password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(!password->is_revealed());
}

void AccountMainWindowTest::edit_missing_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    QVERIFY(service_->delete_account(*id).has_value());

    const auto result = run_modal_action([&]() { edit_account_button_->click(); });
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Warning});
    QVERIFY(is_viewing());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
}

void AccountMainWindowTest::edit_account_retrieval_failure_test() {
    QVERIFY(select_gmail().has_value());
    repository_->throw_on_find = true;
    const auto result = run_modal_action([&]() { edit_account_button_->click(); });
    repository_->throw_on_find = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Critical});
    QVERIFY(is_viewing());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    edit_account_button_->click();
    QVERIFY(is_editing());
}

void AccountMainWindowTest::save_account_success_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Personal Gmail");
    save_account_button_->click();

    const auto updated = service_->find_account_by_id(*id);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->name(), QString{"Personal Gmail"});
    QVERIFY(is_viewing());
    QCOMPARE(account_name_label_->text(), QString{"Personal Gmail"});
    QVERIFY(account_list_view_->selectionModel()->hasSelection());
    QVERIFY(account_list_model_->account_id_at(account_list_view_->currentIndex()) == id);
    // A completed editing session should not retain the previous credentials.
    QVERIFY(account_editor_->credentials().empty());
    QVERIFY(account_editor_->account_name().isEmpty());
}

void AccountMainWindowTest::save_modified_credentials_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();

    // Row interactions belong in the credential list editor tests; this checks
    // that the complete edited collection reaches the service and viewer.
    auto credentials = original->credentials();
    credentials.erase(credentials.begin());
    credentials.front().value = QString{"changedPassword"};
    credentials.insert(credentials.begin(), core::Credential{core::CredentialType::Username, "new_user"});
    credential_list_editor()->set_credentials(credentials);
    save_account_button_->click();

    const auto updated = service_->find_account_by_id(*id);
    QVERIFY(updated.has_value());
    QVERIFY(updated->credentials() == credentials);
    QVERIFY(is_viewing());
    const auto values = credential_values();
    QCOMPARE(values.size(), 2);
    QVERIFY(values.contains("new_user"));
    QVERIFY(values.contains("changedPassword"));
    const auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(!password->is_revealed());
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
    QVERIFY(result.message_icons.isEmpty());
    QVERIFY(is_editing());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
}

void AccountMainWindowTest::save_account_failure_test_data() {
    QTest::addColumn<bool>("throws");
    QTest::newRow("expected-error") << false;
    QTest::newRow("exception") << true;
}

void AccountMainWindowTest::save_account_failure_test() {
    QFETCH(bool, throws);
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    edit_account_button_->click();
    account_name_edit()->setText("Unsaved Gmail");

    auto credentials = original->credentials();
    credentials.emplace_back(core::CredentialType::Pin, "1234");
    credential_list_editor()->set_credentials(credentials);

    repository_->reject_update = !throws;
    repository_->throw_on_update = throws;
    const auto result = run_modal_action([&]() { save_account_button_->click(); });
    repository_->reject_update = false;
    repository_->throw_on_update = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{throws ? QMessageBox::Critical : QMessageBox::Warning});
    QVERIFY(is_editing());
    QCOMPARE(account_editor_->account_name(), QString{"Unsaved Gmail"});
    QVERIFY(account_editor_->credentials() == credentials);
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());

    // A retry must save the retained input, including newly added credentials.
    save_account_button_->click();
    QVERIFY(is_viewing());
    const auto updated = service_->find_account_by_id(*id);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->name(), QString{"Unsaved Gmail"});
    QVERIFY(updated->credentials() == credentials);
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
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Warning});
    QCOMPARE(result.message_titles, QStringList{"Account list refresh failed"});
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), QString{"Personal Gmail"});
    QVERIFY(is_viewing());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // The list still has the old summary. Selecting it must load the latest data.
    QVERIFY(select_gmail() == id);
    QCOMPARE(account_name_label_->text(), QString{"Personal Gmail"});
}

void AccountMainWindowTest::save_account_keyboard_shortcut_test() {
    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    edit_account_button_->click();
    QTRY_VERIFY(account_name_edit()->hasFocus());
    account_name_edit()->setText("Shortcut Gmail");

    QTest::keyClick(account_name_edit(), Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY(is_viewing());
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
    credential_list_editor()->clear();
    cancel_edit_button_->click();

    QVERIFY(is_viewing());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(account_list_view_->selectionModel()->hasSelection());
    QVERIFY(account_list_model_->account_id_at(account_list_view_->currentIndex()) == id);
    QVERIFY(account_editor_->account_name().isEmpty());
    QVERIFY(account_editor_->credentials().empty());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
}

// DELETION
void AccountMainWindowTest::delete_account_success_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto result = run_modal_action([&]() { delete_account_button_->click(); }, {.confirm_deletion = true});

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.deletion_dialog_count, 1);
    QVERIFY(result.message_icons.isEmpty());
    QVERIFY(!service_->find_account_by_id(*id).has_value());
    QVERIFY(!find_account_index("Gmail").isValid());
    QCOMPARE(account_list_model_->rowCount(), 2);
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::delete_account_cancelled_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    const auto result = run_modal_action([&]() { delete_account_button_->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.deletion_dialog_count, 1);
    QVERIFY(result.deletion_cancel_is_safe);
    QVERIFY(result.message_icons.isEmpty());
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QVERIFY(stored->credentials() == original->credentials());
    QVERIFY(account_list_view_->selectionModel()->hasSelection());
    QVERIFY(account_list_model_->account_id_at(account_list_view_->currentIndex()) == id);
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(credential_values().contains("gmailPassword"));
}

void AccountMainWindowTest::delete_missing_account_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    // Simulate deletion elsewhere while the window still displays the account.
    QVERIFY(service_->delete_account(*id).has_value());
    const auto result = run_modal_action([&]() { delete_account_button_->click(); }, {.confirm_deletion = true});

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.deletion_dialog_count, 1);
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Warning});
    QVERIFY(!find_account_index("Gmail").isValid());
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::delete_account_exception_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());
    repository_->throw_on_remove = true;
    const auto result = run_modal_action([&]() { delete_account_button_->click(); }, {.confirm_deletion = true});
    repository_->throw_on_remove = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.deletion_dialog_count, 1);
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Critical});
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QVERIFY(stored->credentials() == original->credentials());
    QVERIFY(find_account_index("Gmail").isValid());
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QVERIFY(delete_account_button_->isEnabled());
    QVERIFY(credential_values().contains("gmailPassword"));
}

void AccountMainWindowTest::delete_account_refresh_failure_test() {
    const auto id = select_gmail();
    QVERIFY(id.has_value());
    repository_->throw_on_search = true;
    const auto result = run_modal_action([&]() { delete_account_button_->click(); }, {.confirm_deletion = true});
    repository_->throw_on_search = false;

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.deletion_dialog_count, 1);
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Warning});
    QCOMPARE(result.message_titles, QStringList{"Account list refresh failed"});
    QVERIFY(!service_->find_account_by_id(*id).has_value());
    QVERIFY(find_account_index("Gmail").isValid());
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());
    verify_empty_account_details();
    if (QTest::currentTestFailed()) {
        return;
    }
}

// WINDOW CLOSING
void AccountMainWindowTest::close_without_editing_test() {
    window_->show();
    bool closed = false;
    const auto result = run_modal_action([&]() { closed = window_->close(); });
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QVERIFY(result.message_icons.isEmpty());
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
    const auto result = run_modal_action([&]() { closed = window_->close(); },
                                         {.message_button = discard ? QMessageBox::Discard : QMessageBox::Cancel});
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Question});
    QCOMPARE(closed, discard);
    QCOMPARE(window_->isVisible(), !discard);
    const auto stored = service_->find_account_by_id(*id);
    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());
    if (!discard) {
        QVERIFY(is_editing());
        QCOMPARE(account_editor_->account_name(), QString{"Unsaved Gmail"});
    }
}

// VISIBILITY AND KEYBOARD NAVIGATION
void AccountMainWindowTest::toggle_all_secrets_test() {
    const auto index = find_account_index("Gmail");
    QVERIFY(index.isValid());
    const auto id = account_list_model_->account_id_at(index);
    QVERIFY(id.has_value());
    const auto account = service_->find_account_by_id(*id);
    QVERIFY(account.has_value());
    auto credentials = account->credentials();
    credentials.emplace_back(core::CredentialType::Pin, "1234");
    credentials.emplace_back(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"});
    QVERIFY(service_->update_account(*id, account->name(), credentials).has_value());
    QVERIFY(select_gmail().has_value());

    const auto fields = credential_fields();
    QCOMPARE(fields.size(), 5);
    int sensitive_count = 0;
    for (const auto* field : fields) {
        sensitive_count += field->is_secret() ? 1 : 0;
        QVERIFY(!field->is_revealed());
        QCOMPARE(field->echoMode(), field->is_secret() ? QLineEdit::Password : QLineEdit::Normal);
    }
    QCOMPARE(sensitive_count, 3);
    QVERIFY(toggle_secrets_button_->isEnabled());

    toggle_secrets_button_->click();
    for (const auto* field : fields) {
        QCOMPARE(field->is_revealed(), field->is_secret());
        QCOMPARE(field->echoMode(), QLineEdit::Normal);
    }

    toggle_secrets_button_->click();
    for (const auto* field : fields) {
        QVERIFY(!field->is_revealed());
        QCOMPARE(field->echoMode(), field->is_secret() ? QLineEdit::Password : QLineEdit::Normal);
    }
}

void AccountMainWindowTest::individual_visibility_synchronises_button_test() {
    QVERIFY(select_gmail().has_value());
    auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(password->is_secret());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    password->set_revealed(true);
    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    // When any secret is visible, the master action must hide rather than reveal.
    toggle_secrets_button_->click();
    QVERIFY(!password->is_revealed());
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    toggle_secrets_button_->click();
    QVERIFY(password->is_revealed());
    password->set_revealed(false);
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::account_selection_resets_visibility_test() {
    QVERIFY(select_gmail().has_value());
    toggle_secrets_button_->click();
    const auto* password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(password->is_revealed());

    QVERIFY(select_account("GitHub").has_value());
    QVERIFY(select_gmail().has_value());
    password = find_credential_field("Password");
    QVERIFY(password);
    QVERIFY(!password->is_revealed());
    QCOMPARE(password->echoMode(), QLineEdit::Password);
    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountMainWindowTest::toggle_secrets_button_state_test() {
    QVERIFY(!toggle_secrets_button_->isEnabled());
    QVERIFY(select_gmail().has_value());
    QVERIFY(toggle_secrets_button_->isEnabled());
    QVERIFY(select_account("GitHub").has_value());
    QVERIFY(!toggle_secrets_button_->isEnabled());
    QVERIFY(select_account("Steam").has_value());
    QVERIFY(!toggle_secrets_button_->isEnabled());
    QVERIFY(select_gmail().has_value());
    QVERIFY(toggle_secrets_button_->isEnabled());
    account_list_view_->selectionModel()->clearSelection();
    QVERIFY(!toggle_secrets_button_->isEnabled());
}

void AccountMainWindowTest::credential_tab_order_test() {
    const auto index = find_account_index("Gmail");
    QVERIFY(index.isValid());
    const auto id = account_list_model_->account_id_at(index);
    QVERIFY(id.has_value());
    const auto account = service_->find_account_by_id(*id);
    QVERIFY(account.has_value());
    auto credentials = account->credentials();
    credentials.emplace_back(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"});
    QVERIFY(service_->update_account(*id, account->name(), credentials).has_value());

    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    QVERIFY(select_gmail().has_value());

    // Build the expected order independently of CredentialWidget::tab_widgets().
    QList<QWidget*> expected{toggle_secrets_button_};
    const QStringList field_names{"Email", "Password", "Security question", "Security question answer"};
    for (const auto& name : field_names) {
        auto* field = find_credential_field(name);
        QVERIFY(field);
        QToolButton* copy_button = nullptr;
        for (auto* button : credentials_container_->findChildren<QToolButton*>("copyCredentialButton")) {
            if (button->accessibleName() == QString{"Copy %1"}.arg(name)) {
                copy_button = button;
                break;
            }
        }
        QVERIFY(copy_button);
        expected.append(field);
        expected.append(copy_button);
    }
    expected.append(delete_account_button_);

    for (auto* widget : expected) {
        QTRY_VERIFY_WITH_TIMEOUT(widget->isVisible(), 1000);
    }
    toggle_secrets_button_->setFocus();
    QTRY_VERIFY_WITH_TIMEOUT(toggle_secrets_button_->hasFocus(), 1000);

    for (qsizetype i = 1; i < expected.size(); ++i) {
        QTest::keyClick(expected.at(i - 1), Qt::Key_Tab);
        QTRY_COMPARE_WITH_TIMEOUT(QApplication::focusWidget(), expected.at(i), 500);
    }
    for (qsizetype i = expected.size() - 1; i > 0; --i) {
        QTest::keyClick(expected.at(i), Qt::Key_Backtab, Qt::ShiftModifier);
        QTRY_COMPARE_WITH_TIMEOUT(QApplication::focusWidget(), expected.at(i - 1), 500);
    }
}

// Vault locking
void AccountMainWindowTest::lock_without_editing_test() {
    window_->show();

    QSignalSpy lock_spy(window_.get(), &ui::MainWindow::lock_requested);

    QVERIFY(lock_spy.isValid());
    QVERIFY(lock_vault_button_->isEnabled());

    const auto result = run_modal_action([&]() { lock_vault_button_->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QVERIFY(result.message_icons.isEmpty());

    QCOMPARE(lock_spy.count(), 1);

    // Prevent duplicate requests during the lock transition.
    QVERIFY(!lock_vault_button_->isEnabled());

    lock_vault_button_->click();

    QCOMPARE(lock_spy.count(), 1);
}

void AccountMainWindowTest::lock_while_editing_test_data() {
    QTest::addColumn<bool>("discard");

    QTest::newRow("discard") << true;
    QTest::newRow("cancel") << false;
}

void AccountMainWindowTest::lock_while_editing_test() {
    QFETCH(bool, discard);

    window_->show();

    const auto id = select_gmail();
    QVERIFY(id.has_value());

    const auto original = service_->find_account_by_id(*id);
    QVERIFY(original.has_value());

    // Begin an editing session with unsaved changes.
    edit_account_button_->click();
    account_name_edit()->setText("Unsaved Gmail");

    QVERIFY(is_editing());

    QSignalSpy lock_spy(window_.get(), &ui::MainWindow::lock_requested);

    QVERIFY(lock_spy.isValid());

    // Request locking and interact with the confirmation.
    const auto result = run_modal_action([&]() { lock_vault_button_->click(); },
                                         {.message_button = discard ? QMessageBox::Discard : QMessageBox::Cancel});

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    QCOMPARE(result.message_icons, QList<QMessageBox::Icon>{QMessageBox::Question});

    // Locking must only be requested after confirmation.
    QCOMPARE(lock_spy.count(), discard ? 1 : 0);

    QCOMPARE(lock_vault_button_->isEnabled(), !discard);

    // Unsaved changes must never be persisted by locking.
    const auto stored = service_->find_account_by_id(*id);

    QVERIFY(stored.has_value());
    QCOMPARE(stored->name(), original->name());
    QVERIFY(stored->credentials() == original->credentials());

    // Cancelling must preserve the active editing session.
    if (!discard) {
        QVERIFY(window_->isVisible());
        QVERIFY(is_editing());

        QCOMPARE(account_editor_->account_name(), QString{"Unsaved Gmail"});
    }
}

// SECURITY TEST HELPERS
QToolButton* AccountMainWindowTest::find_navigation_button(const QString& text) const {

    for (auto* button : window_->findChildren<QToolButton*>()) {
        if (button->text() == text) {
            return button;
        }
    }

    return nullptr;
}

ui::SecurityPage* AccountMainWindowTest::security_page() const { return window_->findChild<ui::SecurityPage*>(); }

void AccountMainWindowTest::populate_security_passwords() {
    auto* page = security_page();

    QVERIFY(page);

    auto* change_button = page->findChild<QPushButton*>("changeMasterPasswordButton");

    auto* current = page->findChild<ui::SecretEdit*>("currentPasswordEdit");

    auto* replacement = page->findChild<ui::SecretEdit*>("newPasswordEdit");

    auto* confirmation = page->findChild<ui::SecretEdit*>("confirmationEdit");

    QVERIFY(change_button);
    QVERIFY(current);
    QVERIFY(replacement);
    QVERIFY(confirmation);

    change_button->click();

    QVERIFY(page->is_editing());

    current->setText("current-master-password");
    replacement->setText("new-master-password");
    confirmation->setText("new-master-password");

    // Simulate revealed passwords.
    current->set_revealed(true);
    replacement->set_revealed(true);
    confirmation->set_revealed(true);

    QVERIFY(current->is_revealed());
    QVERIFY(replacement->is_revealed());
    QVERIFY(confirmation->is_revealed());
}

void AccountMainWindowTest::verify_security_passwords_cleared() {
    auto* page = security_page();

    QVERIFY(page);
    QVERIFY(!page->is_editing());

    for (const auto* name : {"currentPasswordEdit", "newPasswordEdit", "confirmationEdit"}) {

        auto* edit = page->findChild<ui::SecretEdit*>(name);

        QVERIFY(edit);
        QVERIFY(edit->text().isEmpty());

        QCOMPARE(edit->echoMode(), QLineEdit::Password);
        QVERIFY(!edit->is_revealed());
    }

    auto* error_label = page->findChild<QLabel*>("passwordErrorLabel");

    QVERIFY(error_label);
    QVERIFY(error_label->text().isEmpty());
    QVERIFY(error_label->isHidden());
}

// SECURITY PAGE NAVIGATION
void AccountMainWindowTest::security_navigation_test() {
    window_->show();

    auto* stack = window_->findChild<QStackedWidget*>("applicationStack");

    auto* accounts_button = find_navigation_button("Accounts");

    auto* security_button = find_navigation_button("Security");

    auto* page = security_page();

    QVERIFY(stack);
    QVERIFY(accounts_button);
    QVERIFY(security_button);
    QVERIFY(page);

    // Accounts must remain the initial application page.
    auto* initial_page = stack->currentWidget();

    QVERIFY(initial_page != page);
    QVERIFY(accounts_button->isChecked());

    // Security navigation must be available.
    QVERIFY(security_button->isEnabled());

    security_button->click();

    QCOMPARE(stack->currentWidget(), page);

    QVERIFY(security_button->isChecked());
    QVERIFY(!accounts_button->isChecked());

    // The password form must initially be closed.
    QVERIFY(!page->is_editing());

    // Verify navigation back to Accounts.
    accounts_button->click();

    QCOMPARE(stack->currentWidget(), initial_page);

    QVERIFY(accounts_button->isChecked());
    QVERIFY(!security_button->isChecked());
}

void AccountMainWindowTest::security_navigation_while_editing_test() {
    window_->show();

    auto* stack = window_->findChild<QStackedWidget*>("applicationStack");

    auto* accounts_button = find_navigation_button("Accounts");

    auto* security_button = find_navigation_button("Security");

    QVERIFY(stack);
    QVERIFY(accounts_button);
    QVERIFY(security_button);
    QVERIFY(security_button->isEnabled());

    auto* accounts_page = stack->currentWidget();

    QVERIFY(select_gmail().has_value());

    edit_account_button_->click();

    QVERIFY(is_editing());

    account_name_edit()->setText("Unsaved Gmail");

    const auto result = run_modal_action([&]() { security_button->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    // Navigation must be rejected.
    QCOMPARE(stack->currentWidget(), accounts_page);

    QVERIFY(accounts_button->isChecked());
    QVERIFY(!security_button->isChecked());

    // Unsaved changes must be preserved.
    QVERIFY(is_editing());

    QCOMPARE(account_name_edit()->text(), QString{"Unsaved Gmail"});
}

void AccountMainWindowTest::leaving_security_clears_passwords_test_data() {
    QTest::addColumn<QString>("destination");

    QTest::newRow("accounts") << QString{"Accounts"};
    QTest::newRow("import") << QString{"Import"};
    QTest::newRow("export") << QString{"Export"};
}

void AccountMainWindowTest::leaving_security_clears_passwords_test() {
    QFETCH(QString, destination);

    window_->show();

    auto* stack = window_->findChild<QStackedWidget*>("applicationStack");

    auto* page = security_page();

    auto* destination_button = find_navigation_button(destination);

    QVERIFY(stack);
    QVERIFY(page);
    QVERIFY(destination_button);
    QVERIFY(destination_button->isEnabled());

    // Establish the Security page independently of its navigation.
    stack->setCurrentWidget(page);

    populate_security_passwords();
    if (QTest::currentTestFailed()) {
        return;
    }

    page->show_error("Example password error.");

    // Leave the Security page.
    destination_button->click();

    QVERIFY(stack->currentWidget() != page);

    QVERIFY(destination_button->isChecked());

    // Sensitive inputs must not remain in the hidden page.
    verify_security_passwords_cleared();
    if (QTest::currentTestFailed()) {
        return;
    }

    // Returning must not restore the previous password inputs.
    stack->setCurrentWidget(page);

    verify_security_passwords_cleared();
    if (QTest::currentTestFailed()) {
        return;
    }
}

void AccountMainWindowTest::security_password_change_signal_test() {
    window_->show();

    auto* stack = window_->findChild<QStackedWidget*>("applicationStack");

    auto* page = security_page();

    QVERIFY(stack);
    QVERIFY(page);

    stack->setCurrentWidget(page);

    populate_security_passwords();
    if (QTest::currentTestFailed()) {
        return;
    }

    auto* submit_button = page->findChild<QPushButton*>("submitPasswordButton");

    QVERIFY(submit_button);

    QSignalSpy page_spy(page, &ui::SecurityPage::change_master_password_requested);

    QSignalSpy window_spy(window_.get(), &ui::MainWindow::change_master_password_requested);

    QVERIFY(page_spy.isValid());
    QVERIFY(window_spy.isValid());

    submit_button->click();

    // The request originates from SecurityPage.
    QCOMPARE(page_spy.count(), 1);

    // MainWindow must forward the request.
    QCOMPARE(window_spy.count(), 1);
}

void AccountMainWindowTest::lock_from_security_test() {
    window_->show();

    auto* stack = window_->findChild<QStackedWidget*>("applicationStack");

    auto* page = security_page();

    QVERIFY(stack);
    QVERIFY(page);

    stack->setCurrentWidget(page);

    populate_security_passwords();
    if (QTest::currentTestFailed()) {
        return;
    }

    page->show_error("Example password error.");

    QSignalSpy lock_spy(window_.get(), &ui::MainWindow::lock_requested);

    QVERIFY(lock_spy.isValid());

    const auto result = run_modal_action([&]() { lock_vault_button_->click(); });

    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

    // Locking should not require a password form confirmation.
    QVERIFY(result.message_icons.isEmpty());

    QCOMPARE(lock_spy.count(), 1);

    QVERIFY(!lock_vault_button_->isEnabled());

    verify_security_passwords_cleared();
    if (QTest::currentTestFailed()) {
        return;
    }
}

QTEST_MAIN(AccountMainWindowTest)

#include "account_main_window_test.moc"
