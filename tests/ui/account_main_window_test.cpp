#include "AccountListModel.h"
#include "AccountService.h"
#include "InMemoryAccountRepository.h"
#include "MainWindow.h"

#include <QItemSelectionModel>
#include <QLabel>
#include <QListView>
#include <QPushButton>
#include <QtTest>

#include <memory>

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

private:
    // Retrieves the model index of an account by its name.
    QModelIndex find_account_index(const QString& name) const;

    // Application dependencies.
    std::unique_ptr<data::InMemoryAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::MainWindow> window_;

    // Non-owning pointers to the widgets under test.
    QListView* account_list_view_ = nullptr;
    QLabel* account_name_label_ = nullptr;
    QPushButton* edit_account_button_ = nullptr;
    QPushButton* delete_account_button_ = nullptr;

    // Model associated with the account list view.
    ui::AccountListModel* account_list_model_ = nullptr;
};

// TEST SETUP AND CLEANUP

void AccountMainWindowTest::init() {
    // Create a fresh repository and service for each test.
    repository_ = std::make_unique<data::InMemoryAccountRepository>();
    service_ = std::make_unique<core::AccountService>(*repository_);

    // Populate the repository with sample accounts.
    QVERIFY(service_->create_account("Gmail").has_value());
    QVERIFY(service_->create_account("GitHub").has_value());

    // Construct the main window using the populated repository.
    window_ = std::make_unique<ui::MainWindow>(*service_);

    // Retrieve the widgets defined in MainWindow.ui.
    account_list_view_ = window_->findChild<QListView*>("accountListView");

    account_name_label_ = window_->findChild<QLabel*>("accountNameLabel");

    edit_account_button_ = window_->findChild<QPushButton*>("editAccountButton");

    delete_account_button_ = window_->findChild<QPushButton*>("deleteAccountButton");

    // Verify that the required widgets exist.
    QVERIFY(account_list_view_);
    QVERIFY(account_name_label_);
    QVERIFY(edit_account_button_);
    QVERIFY(delete_account_button_);

    // Retrieve the account list model from the list view.
    account_list_model_ = qobject_cast<ui::AccountListModel*>(account_list_view_->model());

    QVERIFY(account_list_model_);

    // Both sample accounts should have been loaded.
    QCOMPARE(account_list_model_->rowCount(), 2);
}

void AccountMainWindowTest::cleanup() {
    // Reset non-owning pointers before destroying the window.
    account_list_view_ = nullptr;
    account_name_label_ = nullptr;
    edit_account_button_ = nullptr;
    delete_account_button_ = nullptr;
    account_list_model_ = nullptr;

    // Destroy dependencies in reverse construction order.
    window_.reset();
    service_.reset();
    repository_.reset();
}

// HELPER FUNCTIONS

QModelIndex AccountMainWindowTest::find_account_index(const QString& name) const {
    // Search the model for the first account with an exact name match.
    const auto matches = account_list_model_->match(account_list_model_->index(0, 0), ui::AccountListModel::NameRole,
                                                    name, 1, Qt::MatchExactly);

    // Return an invalid index if no matching account was found.
    if (matches.isEmpty()) {
        return {};
    }

    return matches.front();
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

    // Clear the current account selection.
    selection_model->clearSelection();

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

    // Replace the current account summaries with an empty collection.
    account_list_model_->set_accounts({});

    // Verify that the model and selection have been cleared.
    QCOMPARE(account_list_model_->rowCount(), 0);
    QVERIFY(!account_list_view_->selectionModel()->hasSelection());

    // Verify that outdated account information is no longer displayed.
    QCOMPARE(account_name_label_->text(), QString{"No account selected"});

    // Account-specific actions should be disabled.
    QVERIFY(!edit_account_button_->isEnabled());
    QVERIFY(!delete_account_button_->isEnabled());
}

QTEST_MAIN(AccountMainWindowTest)

#include "account_main_window_test.moc"
