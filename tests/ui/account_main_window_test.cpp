#include "Account.h"
#include "AccountListModel.h"
#include "AccountService.h"
#include "AccountSummary.h"
#include "Credential.h"
#include "CredentialType.h"
#include "CredentialWidget.h"
#include "InMemoryAccountRepository.h"
#include "MainWindow.h"

#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QListView>
#include <QModelIndex>
#include <QPushButton>
#include <QStringList>
#include <QWidget>
#include <QtTest>

#include <memory>
#include <utility>
#include <vector>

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

    // Credential display
    void displays_account_credentials_test();
    void change_selection_replaces_credentials_test();
    void account_without_credentials_test();
    void duplicate_account_names_display_correct_credentials_test();

private:
    // Retrieves the first model index matching the supplied value and role.
    QModelIndex find_account_index(const QString& value, int role = ui::AccountListModel::NameRole) const;

    // Retrieves the credential widgets currently displayed.
    QList<ui::CredentialWidget*> credential_widgets() const;

    // Retrieves the underlying values of the displayed credential fields.
    QStringList credential_values() const;

    // Application dependencies.
    std::unique_ptr<data::InMemoryAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::MainWindow> window_;

    // Non-owning pointers to the widgets under test.
    QListView* account_list_view_ = nullptr;
    QLabel* account_name_label_ = nullptr;
    QPushButton* edit_account_button_ = nullptr;
    QPushButton* delete_account_button_ = nullptr;

    // Container holding the displayed credential widgets.
    QWidget* credentials_container_ = nullptr;

    // Model associated with the account list view.
    ui::AccountListModel* account_list_model_ = nullptr;
};

// TEST SETUP AND CLEANUP
void AccountMainWindowTest::init() {
    // Create a fresh repository and service for each test.
    repository_ = std::make_unique<data::InMemoryAccountRepository>();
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

    edit_account_button_ = window_->findChild<QPushButton*>("editAccountButton");

    delete_account_button_ = window_->findChild<QPushButton*>("deleteAccountButton");

    credentials_container_ = window_->findChild<QWidget*>("scrollAreaWidgetContents");

    // Verify that the required widgets exist.
    QVERIFY(account_list_view_);
    QVERIFY(account_name_label_);
    QVERIFY(edit_account_button_);
    QVERIFY(delete_account_button_);
    QVERIFY(credentials_container_);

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
    edit_account_button_ = nullptr;
    delete_account_button_ = nullptr;
    credentials_container_ = nullptr;
    account_list_model_ = nullptr;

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
// INITIAL STATE
void AccountMainWindowTest::initial_empty_state_test() {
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
    // Retrieve the model index of the Gmail account.
    const auto index = find_account_index("Gmail");

    QVERIFY(index.isValid());

    // Select an account before resetting the model.
    account_list_view_->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);

    QCOMPARE(account_name_label_->text(), QString{"Gmail"});

    // Verify that credentials are displayed before resetting the model.
    QCOMPARE(credential_widgets().size(), 2);

    // Replace the current account summaries with an empty collection.
    account_list_model_->set_accounts({});

    // Verify that the model and selection have been cleared.
    QCOMPARE(account_list_model_->rowCount(), 0);
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // Verify that previously displayed credentials have been removed.
    QVERIFY(credential_widgets().isEmpty());
    QVERIFY(credential_values().isEmpty());

    // Verify that outdated account information is no longer displayed.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    // Account-specific actions should be disabled.
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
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

QTEST_MAIN(AccountMainWindowTest)

#include "account_main_window_test.moc"
