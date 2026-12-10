#include "AccountDialog.h"
#include "Credential.h"
#include "CredentialType.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

#include <memory>
#include <variant>

class AccountDialogTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // INITIAL STATE
    void initial_state_test();

    // ACCOUNT NAME
    void account_name_test();
    void account_name_trimmed_test();

    // CREDENTIAL ROW MANAGEMENT
    void credentials_initially_empty_test();
    void add_credential_row_test();
    void add_multiple_credential_rows_test();
    void remove_credential_row_test();

    // CREDENTIAL RETRIEVAL
    void credentials_string_value_test();
    void credentials_secret_qa_test();
    void credentials_multiple_test();
    void credentials_preserve_whitespace_test();

    // CREDENTIAL INPUT CONFIGURATION
    void password_input_masked_test();
    void secret_qa_answer_field_visible_test();
    void credential_type_change_clears_input_test();

    // CONFIRMATION BUTTON
    void accept_button_enabled_test();
    void accept_button_disabled_test();
    void accept_button_whitespace_test();
    void accept_button_empty_credential_test();
    void accept_button_valid_credential_test();
    void accept_button_incomplete_secret_qa_test();
    void accept_button_invalid_credential_removed_test();

    // DIALOG ACCEPTANCE
    void accept_valid_name_test();
    void accept_empty_name_test();
    void accept_whitespace_name_test();
    void accept_valid_credentials_test();
    void accept_invalid_credential_test();

    // BUTTON INTERACTIONS
    void confirmation_button_test();
    void cancel_button_test();

private:
    // Simulates adding a credential and retrieves the new row.
    QWidget* add_credential_row();

    // Selects a credential type within the specified row.
    bool select_credential_type(QWidget* row, core::CredentialType type);

    std::unique_ptr<ui::AccountDialog> dialog_;

    // Non-owning pointers to widgets managed by the dialog.
    QLineEdit* name_line_edit_ = nullptr;
    QPushButton* accept_button_ = nullptr;
    QPushButton* cancel_button_ = nullptr;
    QPushButton* add_credential_button_ = nullptr;
};

// TEST SETUP
void AccountDialogTest::init() {
    // Create a fresh dialog before each test.
    dialog_ = std::make_unique<ui::AccountDialog>();

    // Retrieve the account name input.
    name_line_edit_ = dialog_->findChild<QLineEdit*>("accountNameLineEdit");

    QVERIFY(name_line_edit_);

    // Retrieve the dialog's button box.
    const auto* button_box = dialog_->findChild<QDialogButtonBox*>("buttonBox");

    QVERIFY(button_box);

    // Retrieve the confirmation and cancellation buttons.
    accept_button_ = button_box->button(QDialogButtonBox::Ok);
    cancel_button_ = button_box->button(QDialogButtonBox::Cancel);

    QVERIFY(accept_button_);
    QVERIFY(cancel_button_);

    // Retrieve the button responsible for adding credential rows.
    add_credential_button_ = dialog_->findChild<QPushButton*>("addCredentialButton");

    QVERIFY(add_credential_button_);
}

void AccountDialogTest::cleanup() {
    // Clear non-owning pointers before destroying the dialog.
    name_line_edit_ = nullptr;
    accept_button_ = nullptr;
    cancel_button_ = nullptr;
    add_credential_button_ = nullptr;

    dialog_.reset();
}

// TEST HELPERS
QWidget* AccountDialogTest::add_credential_row() {
    // Record the number of credential rows before adding another.
    const auto previous_count = dialog_->findChildren<QComboBox*>("credentialTypeComboBox").size();

    // Simulate the user clicking the add credential button.
    add_credential_button_->click();

    // Retrieve the credential type selectors after the interaction.
    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    // Exactly one credential row should have been added.
    if (combo_boxes.size() != previous_count + 1) {
        return nullptr;
    }

    // The combo box's parent widget contains the credential row.
    return combo_boxes.back()->parentWidget();
}

bool AccountDialogTest::select_credential_type(QWidget* row, core::CredentialType type) {
    // Retrieve the credential type selector belonging to this row.
    auto* combo_box = row->findChild<QComboBox*>("credentialTypeComboBox");

    if (!combo_box) {
        return false;
    }

    // Find the item associated with the requested credential type.
    const int index = combo_box->findData(static_cast<int>(type));

    if (index == -1) {
        return false;
    }

    combo_box->setCurrentIndex(index);

    return true;
}

// INITIAL STATE
void AccountDialogTest::initial_state_test() {
    // The dialog should initially contain no account information.
    QVERIFY(name_line_edit_->text().isEmpty());
    QVERIFY(dialog_->account_name().isEmpty());
    QVERIFY(dialog_->credentials().empty());

    // Confirmation should be disabled until valid input is entered.
    QVERIFY(!accept_button_->isEnabled());

    // Cancellation and credential creation should remain available.
    QVERIFY(cancel_button_->isEnabled());
    QVERIFY(add_credential_button_->isEnabled());
}

// ACCOUNT NAME
void AccountDialogTest::account_name_test() {
    const QString name = "Gmail";

    name_line_edit_->setText(name);

    QCOMPARE(dialog_->account_name(), name);
}

void AccountDialogTest::account_name_trimmed_test() {
    name_line_edit_->setText("   Personal Gmail   ");

    // Leading and trailing whitespace should be removed,
    // while spaces within the account name should be preserved.
    QCOMPARE(dialog_->account_name(), QString{"Personal Gmail"});
}

// CREDENTIAL ROW MANAGEMENT

void AccountDialogTest::credentials_initially_empty_test() {
    // Credentials are optional and no rows should exist initially.
    QVERIFY(dialog_->credentials().empty());

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QVERIFY(combo_boxes.empty());
}

void AccountDialogTest::add_credential_row_test() {
    // Simulate adding a credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    // Verify that the row contains the required input widgets.
    QVERIFY(row->findChild<QComboBox*>("credentialTypeComboBox"));
    QVERIFY(row->findChild<QLineEdit*>("credentialValueLineEdit"));
    QVERIFY(row->findChild<QPushButton*>("removeCredentialButton"));

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 1);
}

void AccountDialogTest::add_multiple_credential_rows_test() {
    // Add three independent credential rows.
    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    auto* third = add_credential_row();
    QVERIFY(third);

    // Each credential must have its own container widget.
    QVERIFY(first != second);
    QVERIFY(first != third);
    QVERIFY(second != third);

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 3);
}

void AccountDialogTest::remove_credential_row_test() {
    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    // Configure the second credential so its contents can be verified.
    QVERIFY(select_credential_type(second, core::CredentialType::Email));

    auto* value_line_edit = second->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    // Retrieve the remove button belonging to the first row.
    auto* remove_button = first->findChild<QPushButton*>("removeCredentialButton");

    QVERIFY(remove_button);

    // Remove only the first credential.
    remove_button->click();

    // Process widgets scheduled for destruction using deleteLater().
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 1);

    // Verify that the remaining credential was not modified.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});
    QCOMPARE(credentials.front().type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(credentials.front().value));

    QCOMPARE(std::get<QString>(credentials.front().value), QString{"user@example.com"});
}

// CREDENTIAL RETRIEVAL
void AccountDialogTest::credentials_string_value_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    // Retrieve the credential constructed from the dialog input.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    const auto& credential = credentials.front();

    QCOMPARE(credential.type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(credential.value));

    QCOMPARE(std::get<QString>(credential.value), QString{"user@example.com"});
}

void AccountDialogTest::credentials_secret_qa_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* question_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_line_edit);
    QVERIFY(answer_line_edit);

    question_line_edit->setText("What is your favourite colour?");
    answer_line_edit->setText("Blue");

    // Retrieve the structured security question credential.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    const auto& credential = credentials.front();

    QCOMPARE(credential.type, core::CredentialType::SecretQA);

    QVERIFY(std::holds_alternative<core::SecretQA>(credential.value));

    const auto& secret_qa = std::get<core::SecretQA>(credential.value);

    QCOMPARE(secret_qa.question, QString{"What is your favourite colour?"});

    QCOMPARE(secret_qa.answer, QString{"Blue"});
}

void AccountDialogTest::credentials_multiple_test() {
    // Create the email credential.
    auto* email_row = add_credential_row();

    QVERIFY(email_row);
    QVERIFY(select_credential_type(email_row, core::CredentialType::Email));

    auto* email_line_edit = email_row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(email_line_edit);

    email_line_edit->setText("user@example.com");

    // Create the password credential.
    auto* password_row = add_credential_row();

    QVERIFY(password_row);
    QVERIFY(select_credential_type(password_row, core::CredentialType::Password));

    auto* password_line_edit = password_row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(password_line_edit);

    password_line_edit->setText("examplePassword");

    // Verify that both credentials are retrieved in insertion order.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{2});

    QCOMPARE(credentials[0].type, core::CredentialType::Email);
    QCOMPARE(credentials[1].type, core::CredentialType::Password);

    QVERIFY(std::holds_alternative<QString>(credentials[0].value));
    QVERIFY(std::holds_alternative<QString>(credentials[1].value));

    QCOMPARE(std::get<QString>(credentials[0].value), QString{"user@example.com"});

    QCOMPARE(std::get<QString>(credentials[1].value), QString{"examplePassword"});
}

void AccountDialogTest::credentials_preserve_whitespace_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    const QString password = "  examplePassword  ";

    value_line_edit->setText(password);

    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    QVERIFY(std::holds_alternative<QString>(credentials.front().value));

    // Unlike account names, credential values must not be trimmed.
    QCOMPARE(std::get<QString>(credentials.front().value), password);
}

// CREDENTIAL INPUT CONFIGURATION
void AccountDialogTest::password_input_masked_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    // Passwords must not be displayed as ordinary text.
    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Password);
}

void AccountDialogTest::secret_qa_answer_field_visible_test() {
    auto* row = add_credential_row();

    QVERIFY(row);

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_line_edit);

    // Ordinary credentials should not display an answer field.
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    QVERIFY(answer_line_edit->isHidden());

    // Security questions require a second input field.
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    QVERIFY(!answer_line_edit->isHidden());

    // Security question answers should be masked.
    QCOMPARE(answer_line_edit->echoMode(), QLineEdit::Password);

    // Changing back to an ordinary credential hides the answer.
    QVERIFY(select_credential_type(row, core::CredentialType::Username));

    QVERIFY(answer_line_edit->isHidden());
}

void AccountDialogTest::credential_type_change_clears_input_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("examplePassword");

    // Changing the type must not expose the previous password.
    QVERIFY(select_credential_type(row, core::CredentialType::Username));

    QVERIFY(value_line_edit->text().isEmpty());

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Normal);
}

// CONFIRMATION BUTTON
void AccountDialogTest::accept_button_enabled_test() {
    QVERIFY(!accept_button_->isEnabled());

    // A valid name alone is sufficient to create an account.
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_disabled_test() {
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    // Removing the account name should disable confirmation.
    name_line_edit_->clear();

    QVERIFY(!accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_whitespace_test() {
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    // Whitespace alone should not constitute a valid name.
    name_line_edit_->setText("   ");

    QVERIFY(!accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_empty_credential_test() {
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    // Adding an incomplete credential should disable confirmation.
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(!accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_valid_credential_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);
    QVERIFY(!accept_button_->isEnabled());

    // Completing the credential should enable confirmation.
    value_line_edit->setText("user@example.com");

    QVERIFY(accept_button_->isEnabled());

    // Whitespace-only credential values should be rejected.
    value_line_edit->setText("   ");

    QVERIFY(!accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_incomplete_secret_qa_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* question_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_line_edit);
    QVERIFY(answer_line_edit);

    // A security question without an answer is incomplete.
    question_line_edit->setText("Favourite colour?");

    QVERIFY(!accept_button_->isEnabled());

    // Both fields must contain valid input.
    answer_line_edit->setText("Blue");

    QVERIFY(accept_button_->isEnabled());

    // Removing the question should make the credential invalid again.
    question_line_edit->clear();

    QVERIFY(!accept_button_->isEnabled());
}

void AccountDialogTest::accept_button_invalid_credential_removed_test() {
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    // Adding an empty credential makes the dialog invalid.
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(!accept_button_->isEnabled());

    auto* remove_button = row->findChild<QPushButton*>("removeCredentialButton");

    QVERIFY(remove_button);

    // Remove the invalid credential.
    remove_button->click();

    // The dialog should become valid because credentials are optional.
    QVERIFY(dialog_->credentials().empty());
    QVERIFY(accept_button_->isEnabled());
}

// DIALOG ACCEPTANCE
void AccountDialogTest::accept_valid_name_test() {
    name_line_edit_->setText("Gmail");

    // An account should be accepted without any credentials.
    QVERIFY(dialog_->credentials().empty());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    dialog_->accept();

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::accept_empty_name_test() {
    dialog_->show();

    QVERIFY(dialog_->isVisible());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to accept the dialog without entering a name.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

void AccountDialogTest::accept_whitespace_name_test() {
    dialog_->show();

    name_line_edit_->setText("   ");

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to accept a whitespace-only account name.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

void AccountDialogTest::accept_valid_credentials_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Accept an account containing valid credentials.
    dialog_->accept();

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::accept_invalid_credential_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    // Add an incomplete credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Calling accept() directly must not bypass validation.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

// BUTTON INTERACTIONS
void AccountDialogTest::confirmation_button_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Simulate the user clicking the confirmation button.
    QTest::mouseClick(accept_button_, Qt::LeftButton);

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
    QVERIFY(!dialog_->isVisible());
}

void AccountDialogTest::cancel_button_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    QSignalSpy rejected_spy{dialog_.get(), &QDialog::rejected};
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(rejected_spy.isValid());
    QVERIFY(accepted_spy.isValid());

    // Simulate the user cancelling account creation.
    QTest::mouseClick(cancel_button_, Qt::LeftButton);

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Rejected));
    QCOMPARE(rejected_spy.count(), 1);
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(!dialog_->isVisible());
}

QTEST_MAIN(AccountDialogTest)

#include "account_dialog_test.moc"
