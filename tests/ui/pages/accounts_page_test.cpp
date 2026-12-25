#include "Account.h"
#include "AccountDialog.h"
#include "AccountEditor.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountsPage.h"
#include "Credential.h"
#include "CredentialType.h"
#include "CredentialWidget.h"
#include "InMemoryAccountRepository.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QtTest>

#include <functional>
#include <memory>
#include <optional>
#include <variant>

class AccountsPageTest : public QObject {
    Q_OBJECT

private slots:
    // TEST SETUP AND CLEANUP
    void init();
    void cleanup();

    // INITIAL STATE
    void initial_state_test();

    // ACCOUNT SELECTION
    void select_account_test();
    void change_selection_replaces_credentials_test();
    void clear_selection_test();
    void model_reset_clears_selection_test();
    void select_missing_account_test();
    void account_without_credentials_test();
    void change_selected_account_test();

    // CREDENTIAL VISIBILITY
    void toggle_secrets_visibility_test();
    void changing_selection_hides_secrets_test();
    void entering_edit_mode_hides_secrets_test();
    void displays_account_credentials_test();
    void toggle_disabled_without_credentials_test();

    // ACCOUNT CREATION
    void add_account_success_test();
    void add_account_cancelled_test();

    // ACCOUNT EDITING
    void enter_edit_mode_test();
    void cancel_edit_preserves_account_test();
    void save_account_test();
    void invalid_account_edit_test();
    void edit_mode_disables_account_list_test();
    void cancel_edit_test();

    // ACCOUNT DELETION
    void delete_account_success_test();
    void delete_account_cancelled_test();

private:
    // HELPERS
    QModelIndex find_account_index(const core::AccountId& id) const;

    bool select_account(const core::AccountId& id);

    QList<ui::CredentialWidget*> credential_widgets() const;

    bool any_secrets_visible() const;

    bool run_dialog_action(QPushButton* button, const std::function<bool(QDialog*)>& action);

    // APPLICATION DEPENDENCIES
    std::unique_ptr<data::InMemoryAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::AccountsPage> page_;

    // ACCOUNT IDENTIFIERS
    std::optional<core::AccountId> gmail_id_;
    std::optional<core::AccountId> github_id_;
    std::optional<core::AccountId> steam_id_;

    // ACCOUNT LIST
    QListView* account_list_view_ = nullptr;
    ui::AccountListModel* account_list_model_ = nullptr;
    QWidget* account_list_panel_ = nullptr;

    // ACCOUNT DETAILS
    QLabel* account_name_label_ = nullptr;
    QWidget* credentials_container_ = nullptr;
    QStackedWidget* account_details_stack_ = nullptr;
    QWidget* view_page_ = nullptr;
    QWidget* edit_page_ = nullptr;

    // ACCOUNT EDITOR
    ui::AccountEditor* account_editor_ = nullptr;

    // ACCOUNT ACTIONS
    QPushButton* add_account_button_ = nullptr;
    QPushButton* edit_account_button_ = nullptr;
    QPushButton* delete_account_button_ = nullptr;
    QPushButton* save_account_button_ = nullptr;
    QPushButton* cancel_edit_button_ = nullptr;
    QPushButton* toggle_secrets_button_ = nullptr;
};

// TEST SETUP AND CLEANUP
void AccountsPageTest::init() {
    repository_ = std::make_unique<data::InMemoryAccountRepository>();

    service_ = std::make_unique<core::AccountService>(*repository_);

    // Create an account with multiple credentials.
    const auto gmail = service_->create_account(
        "Gmail", {core::Credential{core::CredentialType::Email, QString{"user@gmail.com"}},
                  core::Credential{core::CredentialType::Password, QString{"gmail-password"}}});

    QVERIFY(gmail.has_value());

    gmail_id_ = gmail.value();

    // Create an account containing a single credential.
    const auto github =
        service_->create_account("GitHub", {core::Credential{core::CredentialType::Username, QString{"github_user"}}});

    QVERIFY(github.has_value());

    github_id_ = github.value();

    // Create an account without credentials.
    const auto steam = service_->create_account("Steam");

    QVERIFY(steam.has_value());

    steam_id_ = steam.value();

    // Construct the page independently of MainWindow.
    page_ = std::make_unique<ui::AccountsPage>(*service_);

    // ACCOUNT LIST
    account_list_view_ = page_->findChild<QListView*>("accountListView");

    account_list_panel_ = page_->findChild<QWidget*>("accountListPanel");

    QVERIFY(account_list_view_);
    QVERIFY(account_list_panel_);

    // ACCOUNT DETAILS
    account_details_stack_ = page_->findChild<QStackedWidget*>("accountDetailsStack");

    QVERIFY(account_details_stack_);

    view_page_ = account_details_stack_->findChild<QWidget*>("viewPage");

    edit_page_ = account_details_stack_->findChild<QWidget*>("editPage");

    QVERIFY(view_page_);
    QVERIFY(edit_page_);

    account_name_label_ = view_page_->findChild<QLabel*>("accountNameLabel");

    credentials_container_ = view_page_->findChild<QWidget*>("scrollAreaWidgetContents");

    // ACCOUNT EDITOR
    account_editor_ = edit_page_->findChild<ui::AccountEditor*>("accountEditor");

    // ACCOUNT ACTIONS
    add_account_button_ = account_list_panel_->findChild<QPushButton*>("addAccountButton");

    edit_account_button_ = view_page_->findChild<QPushButton*>("editAccountButton");

    delete_account_button_ = view_page_->findChild<QPushButton*>("deleteAccountButton");

    toggle_secrets_button_ = view_page_->findChild<QPushButton*>("toggleSecretsButton");

    save_account_button_ = edit_page_->findChild<QPushButton*>("saveAccountButton");

    cancel_edit_button_ = edit_page_->findChild<QPushButton*>("cancelEditButton");

    // VERIFY REQUIRED WIDGETS
    QVERIFY(account_list_view_);
    QVERIFY(account_list_panel_);
    QVERIFY(account_name_label_);
    QVERIFY(credentials_container_);
    QVERIFY(account_details_stack_);
    QVERIFY(view_page_);
    QVERIFY(edit_page_);
    QVERIFY(account_editor_);
    QVERIFY(add_account_button_);
    QVERIFY(edit_account_button_);
    QVERIFY(delete_account_button_);
    QVERIFY(save_account_button_);
    QVERIFY(cancel_edit_button_);
    QVERIFY(toggle_secrets_button_);

    account_list_model_ = qobject_cast<ui::AccountListModel*>(account_list_view_->model());

    QVERIFY(account_list_model_);

    QCOMPARE(account_list_model_->rowCount(), 3);
}

void AccountsPageTest::cleanup() {
    // Destroy the page before its dependencies.
    page_.reset();
    service_.reset();
    repository_.reset();

    gmail_id_.reset();
    github_id_.reset();
    steam_id_.reset();
}

// HELPERS
QModelIndex AccountsPageTest::find_account_index(const core::AccountId& id) const {

    for (int row = 0; row < account_list_model_->rowCount(); ++row) {
        const auto index = account_list_model_->index(row, 0);

        const auto account_id = account_list_model_->account_id_at(index);

        if (account_id && *account_id == id) {
            return index;
        }
    }

    return {};
}

bool AccountsPageTest::select_account(const core::AccountId& id) {

    const auto index = find_account_index(id);

    if (!index.isValid()) {
        return false;
    }

    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    return true;
}

QList<ui::CredentialWidget*> AccountsPageTest::credential_widgets() const {

    return credentials_container_->findChildren<ui::CredentialWidget*>(QString{}, Qt::FindDirectChildrenOnly);
}

bool AccountsPageTest::any_secrets_visible() const {
    for (const auto* widget : credential_widgets()) {
        if (widget->has_visible_secrets()) {
            return true;
        }
    }

    return false;
}

bool AccountsPageTest::run_dialog_action(QPushButton* button, const std::function<bool(QDialog*)>& action) {

    bool handled = false;
    bool successful = false;

    QTimer timer;

    timer.setInterval(10);

    connect(&timer, &QTimer::timeout, this, [&]() {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());

        if (!dialog) {
            return;
        }

        // Close unexpected additional dialogs.
        if (handled) {
            successful = false;
            dialog->reject();
            return;
        }

        handled = true;

        successful = action(dialog);

        // Prevent the test from hanging if the expected
        // dialog or controls could not be identified.
        if (!successful && dialog->isVisible()) {
            dialog->reject();
        }
    });

    timer.start();

    button->click();

    timer.stop();

    return handled && successful;
}

// INITIAL STATE
void AccountsPageTest::initial_state_test() {
    QVERIFY(!page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(account_list_panel_->isEnabled());

    QVERIFY(add_account_button_->isEnabled());
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
    QVERIFY(!toggle_secrets_button_->isEnabled());

    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    QVERIFY(credential_widgets().isEmpty());
}

// ACCOUNT SELECTION
void AccountsPageTest::select_account_test() {
    QVERIFY(select_account(*gmail_id_));

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());
    QVERIFY(toggle_secrets_button_->isEnabled());

    QVERIFY(!page_->is_editing());
    QVERIFY(!any_secrets_visible());
}

void AccountsPageTest::change_selected_account_test() {
    QVERIFY(select_account(*gmail_id_));

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    QVERIFY(select_account(*github_id_));

    QCOMPARE(account_name_label_->text(), QString{"GitHub"});

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());
}

void AccountsPageTest::clear_selection_test() {
    QVERIFY(select_account(*gmail_id_));

    account_list_view_->selectionModel()->clear();

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
    QVERIFY(!toggle_secrets_button_->isEnabled());

    QVERIFY(credential_widgets().isEmpty());
}

void AccountsPageTest::model_reset_clears_selection_test() {
    QVERIFY(select_account(*gmail_id_));

    QVERIFY(edit_account_button_->isEnabled());

    account_list_model_->set_accounts(service_->find_accounts_by_name(QString{}));

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
    QVERIFY(credential_widgets().isEmpty());
}

void AccountsPageTest::select_missing_account_test() {
    // Remove an account without refreshing the page's model.
    const auto result = service_->delete_account(*gmail_id_);

    QVERIFY(result.has_value());

    // The stale model still contains the removed account.
    QVERIFY(select_account(*gmail_id_));

    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());

    QVERIFY(credential_widgets().isEmpty());
}

// CREDENTIAL DISPLAY
void AccountsPageTest::displays_account_credentials_test() {
    QVERIFY(select_account(*gmail_id_));

    const auto widgets = credential_widgets();

    QCOMPARE(widgets.size(), 2);

    QVERIFY(toggle_secrets_button_->isEnabled());

    QVERIFY(!any_secrets_visible());
}

void AccountsPageTest::change_selection_replaces_credentials_test() {
    QVERIFY(select_account(*gmail_id_));

    QCOMPARE(credential_widgets().size(), 2);

    QVERIFY(select_account(*github_id_));

    QCOMPARE(credential_widgets().size(), 1);

    QCOMPARE(account_name_label_->text(), QString{"GitHub"});
}

void AccountsPageTest::account_without_credentials_test() {
    QVERIFY(select_account(*steam_id_));

    QVERIFY(credential_widgets().isEmpty());

    const auto* empty_label = credentials_container_->findChild<QLabel*>("emptyCredentialsLabel");

    QVERIFY(empty_label);

    QCOMPARE(empty_label->text(), QString{"No credentials associated with this account."});

    QVERIFY(!toggle_secrets_button_->isEnabled());

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());
}

// CREDENTIAL VISIBILITY
void AccountsPageTest::toggle_secrets_visibility_test() {
    QVERIFY(select_account(*gmail_id_));

    QVERIFY(toggle_secrets_button_->isEnabled());
    QVERIFY(!any_secrets_visible());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});

    // Reveal credentials.
    toggle_secrets_button_->click();

    QVERIFY(any_secrets_visible());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Hide all"});

    // Mask credentials again.
    toggle_secrets_button_->click();

    QVERIFY(!any_secrets_visible());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountsPageTest::changing_selection_hides_secrets_test() {
    QVERIFY(select_account(*gmail_id_));

    toggle_secrets_button_->click();

    QVERIFY(any_secrets_visible());

    // Switch to another account.
    QVERIFY(select_account(*github_id_));

    QVERIFY(!any_secrets_visible());

    // Return to the original account.
    QVERIFY(select_account(*gmail_id_));

    QVERIFY(!any_secrets_visible());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountsPageTest::toggle_disabled_without_credentials_test() {
    QVERIFY(select_account(*gmail_id_));

    QVERIFY(toggle_secrets_button_->isEnabled());

    QVERIFY(select_account(*steam_id_));

    QVERIFY(!toggle_secrets_button_->isEnabled());
    QVERIFY(!any_secrets_visible());
}

// ACCOUNT CREATION
void AccountsPageTest::add_account_success_test() {
    const bool handled = run_dialog_action(add_account_button_, [](QDialog* dialog) {
        auto* account_dialog = qobject_cast<ui::AccountDialog*>(dialog);

        if (!account_dialog) {
            return false;
        }

        auto* name_edit = account_dialog->findChild<QLineEdit*>("accountNameLineEdit");

        if (!name_edit) {
            return false;
        }

        name_edit->setText("Netflix");

        account_dialog->accept();

        return account_dialog->result() == QDialog::Accepted;
    });

    QVERIFY(handled);

    QCOMPARE(account_list_model_->rowCount(), 4);

    const auto accounts = service_->find_accounts_by_name("Netflix");

    QCOMPARE(accounts.size(), 1);
    QCOMPARE(accounts.front().name, QString{"Netflix"});
}

void AccountsPageTest::add_account_cancelled_test() {
    const bool handled = run_dialog_action(add_account_button_, [](QDialog* dialog) {
        auto* account_dialog = qobject_cast<ui::AccountDialog*>(dialog);

        if (!account_dialog) {
            return false;
        }

        dialog->reject();

        return true;
    });

    QVERIFY(handled);

    QCOMPARE(account_list_model_->rowCount(), 3);
    QCOMPARE(service_->list_accounts().size(), 3);
}

// ACCOUNT EDITING
void AccountsPageTest::enter_edit_mode_test() {
    QVERIFY(select_account(*gmail_id_));

    edit_account_button_->click();

    QVERIFY(page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);
    QCOMPARE(account_editor_->account_name(), QString{"Gmail"});
    QCOMPARE(account_editor_->credentials().size(), 2);

    // Account navigation must be unavailable while editing.
    QVERIFY(!account_list_panel_->isEnabled());
    QVERIFY(!account_list_view_->isEnabled());
    QVERIFY(!add_account_button_->isEnabled());
}

void AccountsPageTest::edit_mode_disables_account_list_test() {
    QVERIFY(select_account(*gmail_id_));

    edit_account_button_->click();

    QVERIFY(page_->is_editing());

    QVERIFY(!account_list_panel_->isEnabled());
    QVERIFY(!account_list_view_->isEnabled());
    QVERIFY(!add_account_button_->isEnabled());
}

void AccountsPageTest::entering_edit_mode_hides_secrets_test() {
    QVERIFY(select_account(*gmail_id_));

    toggle_secrets_button_->click();

    QVERIFY(any_secrets_visible());

    edit_account_button_->click();

    QVERIFY(page_->is_editing());
    QVERIFY(!any_secrets_visible());

    cancel_edit_button_->click();

    QVERIFY(!page_->is_editing());
    QVERIFY(!any_secrets_visible());

    QCOMPARE(toggle_secrets_button_->text(), QString{"Show all"});
}

void AccountsPageTest::cancel_edit_test() {
    QVERIFY(select_account(*gmail_id_));

    edit_account_button_->click();

    QVERIFY(page_->is_editing());

    cancel_edit_button_->click();

    QVERIFY(!page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);

    QVERIFY(account_list_panel_->isEnabled());
    QVERIFY(add_account_button_->isEnabled());

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
}

void AccountsPageTest::cancel_edit_preserves_account_test() {
    QVERIFY(select_account(*gmail_id_));

    const auto original = service_->find_account_by_id(*gmail_id_);

    QVERIFY(original.has_value());

    edit_account_button_->click();

    QVERIFY(page_->is_editing());

    account_editor_->set_account(core::Account{
        "Modified Gmail", {core::Credential{core::CredentialType::Password, QString{"modified-password"}}}});

    cancel_edit_button_->click();

    // Verify that the page returns to its viewing state.
    QVERIFY(!page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);

    QVERIFY(account_list_panel_->isEnabled());
    QVERIFY(add_account_button_->isEnabled());

    // Verify that unsaved changes were discarded.
    const auto persisted = service_->find_account_by_id(*gmail_id_);

    QVERIFY(persisted.has_value());
    QVERIFY(*persisted == *original);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});
    QCOMPARE(credential_widgets().size(), 2);
}

void AccountsPageTest::save_account_test() {
    QVERIFY(select_account(*gmail_id_));

    edit_account_button_->click();

    QVERIFY(page_->is_editing());

    account_editor_->set_account(
        core::Account{"Updated Gmail",
                      {core::Credential{core::CredentialType::Email, QString{"updated@gmail.com"}},
                       core::Credential{core::CredentialType::Password, QString{"updated-password"}}}});

    save_account_button_->click();

    QVERIFY(!page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), view_page_);

    QVERIFY(account_list_panel_->isEnabled());

    // Verify that the account has been persisted.
    const auto updated = service_->find_account_by_id(*gmail_id_);

    QVERIFY(updated.has_value());

    QCOMPARE(updated->name(), QString{"Updated Gmail"});

    QCOMPARE(updated->credentials().size(), 2);

    const auto& credentials = updated->credentials();

    QCOMPARE(credentials.at(0).type, core::CredentialType::Email);

    QCOMPARE(credentials.at(1).type, core::CredentialType::Password);

    QVERIFY(std::holds_alternative<QString>(credentials.at(0).value));

    QVERIFY(std::holds_alternative<QString>(credentials.at(1).value));

    QCOMPARE(std::get<QString>(credentials.at(0).value), QString{"updated@gmail.com"});

    QCOMPARE(std::get<QString>(credentials.at(1).value), QString{"updated-password"});

    // Saving must restore selection.
    QCOMPARE(account_name_label_->text(), QString{"Updated Gmail"});

    QVERIFY(account_list_view_->selectionModel()->hasSelection());

    const auto selected_id = account_list_model_->account_id_at(account_list_view_->currentIndex());

    QVERIFY(selected_id.has_value());
    QVERIFY(*selected_id == *gmail_id_);

    QCOMPARE(account_list_model_->rowCount(), 3);
    QCOMPARE(credential_widgets().size(), 2);
}

void AccountsPageTest::invalid_account_edit_test() {
    QVERIFY(select_account(*gmail_id_));

    const auto original = service_->find_account_by_id(*gmail_id_);

    QVERIFY(original.has_value());

    edit_account_button_->click();

    // Clear the editor, leaving the account name invalid.
    account_editor_->clear();

    save_account_button_->click();

    // Invalid input must not terminate the editing session.
    QVERIFY(page_->is_editing());

    QCOMPARE(account_details_stack_->currentWidget(), edit_page_);

    QVERIFY(!account_list_panel_->isEnabled());

    // The original account must remain unchanged.
    const auto persisted = service_->find_account_by_id(*gmail_id_);

    QVERIFY(persisted.has_value());
    QVERIFY(*persisted == *original);
}

// ACCOUNT DELETION
void AccountsPageTest::delete_account_success_test() {
    QVERIFY(select_account(*gmail_id_));

    const bool handled = run_dialog_action(delete_account_button_, [](QDialog* dialog) {
        auto* confirmation = qobject_cast<QMessageBox*>(dialog);

        if (!confirmation) {
            return false;
        }

        for (auto* button : confirmation->buttons()) {
            if (confirmation->buttonRole(button) == QMessageBox::DestructiveRole) {

                button->click();

                return true;
            }
        }

        return false;
    });

    QVERIFY(handled);

    // Verify repository state.
    QVERIFY(!service_->find_account_by_id(*gmail_id_).has_value());

    QCOMPARE(service_->list_accounts().size(), 2);

    // Verify the refreshed account model.
    QCOMPARE(account_list_model_->rowCount(), 2);

    QVERIFY(!find_account_index(*gmail_id_).isValid());

    // Verify that stale account details have been cleared.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    QVERIFY(credential_widgets().isEmpty());

    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
    QVERIFY(!toggle_secrets_button_->isEnabled());
}

void AccountsPageTest::delete_account_cancelled_test() {
    QVERIFY(select_account(*gmail_id_));

    const bool handled = run_dialog_action(delete_account_button_, [](QDialog* dialog) {
        auto* confirmation = qobject_cast<QMessageBox*>(dialog);

        if (!confirmation) {
            return false;
        }

        auto* cancel_button = confirmation->button(QMessageBox::Cancel);

        if (!cancel_button) {
            return false;
        }

        cancel_button->click();

        return true;
    });

    QVERIFY(handled);

    // The account must remain in the repository.
    QVERIFY(service_->find_account_by_id(*gmail_id_).has_value());

    QCOMPARE(service_->list_accounts().size(), 3);
    QCOMPARE(account_list_model_->rowCount(), 3);

    // The selected account must remain visible.
    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    QCOMPARE(credential_widgets().size(), 2);

    QVERIFY(edit_account_button_->isEnabled());
    QVERIFY(delete_account_button_->isEnabled());
}

QTEST_MAIN(AccountsPageTest)

#include "accounts_page_test.moc"
