#include "AccountEditor.h"

#include "Account.h"
#include "Credential.h"
#include "CredentialListEditor.h"
#include "CredentialType.h"

#include <QLabel>
#include <QLineEdit>
#include <QtTest>

namespace {

QLineEdit* name_field(const ui::AccountEditor& editor) { return editor.findChild<QLineEdit*>("accountNameLineEdit"); }

QLabel* name_error(const ui::AccountEditor& editor) { return editor.findChild<QLabel*>("accountNameErrorLabel"); }

ui::CredentialListEditor* credential_list(const ui::AccountEditor& editor) {
    return editor.findChild<ui::CredentialListEditor*>("credentialListEditor");
}

} // namespace

class AccountEditorTest : public QObject {
    Q_OBJECT

private slots:
    void initial_state_test();

    // Account information
    void set_account_test();
    void set_account_replaces_previous_test();
    void clear_test();
    void account_name_trimmed_test();

    // Validation
    void valid_account_test_data();
    void valid_account_test();
    void invalid_account_name_test();
    void invalid_credential_test();

    // Keyboard navigation
    void focus_account_name_test();
};

// INITIAL STATE
void AccountEditorTest::initial_state_test() {
    ui::AccountEditor editor;

    const auto* error = name_error(editor);
    QVERIFY(error);

    QVERIFY(editor.account_name().isEmpty());
    QVERIFY(editor.credentials().empty());
    QVERIFY(error->isHidden());
}

// ACCOUNT INFORMATION
void AccountEditorTest::set_account_test() {
    ui::AccountEditor editor;

    const core::Account account{"Gmail",
                                {core::Credential{core::CredentialType::Email, QString{"user@gmail.com"}},
                                 core::Credential{core::CredentialType::Password, QString{"examplePassword"}}}};

    editor.set_account(account);

    QCOMPARE(editor.account_name(), account.name());
    QVERIFY(editor.credentials() == account.credentials());
}

void AccountEditorTest::set_account_replaces_previous_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    const auto* error = name_error(editor);

    QVERIFY(field);
    QVERIFY(error);

    const core::Account first{"Gmail", {core::Credential{core::CredentialType::Password, QString{"gmailPassword"}}}};

    const core::Account second{"GitHub", {core::Credential{core::CredentialType::Username, QString{"github_user"}}}};

    editor.set_account(first);

    // Leave the previous account in an invalid editing state.
    field->clear();

    QVERIFY(!editor.validate());
    QVERIFY(!error->isHidden());

    editor.set_account(second);

    QCOMPARE(editor.account_name(), second.name());
    QVERIFY(editor.credentials() == second.credentials());
    QVERIFY(error->isHidden());
}

void AccountEditorTest::clear_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    const auto* error = name_error(editor);

    QVERIFY(field);
    QVERIFY(error);

    const core::Account account{"Gmail",
                                {core::Credential{core::CredentialType::Password, QString{"examplePassword"}}}};

    editor.set_account(account);

    field->clear();

    QVERIFY(!editor.validate());
    QVERIFY(!error->isHidden());

    // Restore the name and introduce an error again.
    field->setText("Gmail");
    field->clear();

    QVERIFY(!editor.validate());

    editor.clear();

    QVERIFY(editor.account_name().isEmpty());
    QVERIFY(editor.credentials().empty());
    QVERIFY(error->isHidden());

    // Clearing must not introduce a new validation error.
    editor.clear();

    QVERIFY(error->isHidden());
}

void AccountEditorTest::account_name_trimmed_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    QVERIFY(field);

    field->setText("  Personal Gmail  ");

    QCOMPARE(editor.account_name(), QString{"Personal Gmail"});
}

// VALIDATION
void AccountEditorTest::valid_account_test_data() {
    QTest::addColumn<bool>("with_credentials");

    QTest::newRow("without-credentials") << false;
    QTest::newRow("with-credentials") << true;
}

void AccountEditorTest::valid_account_test() {
    QFETCH(bool, with_credentials);

    ui::AccountEditor editor;

    auto* field = name_field(editor);
    auto* list = credential_list(editor);
    const auto* error = name_error(editor);

    QVERIFY(field);
    QVERIFY(list);
    QVERIFY(error);

    field->setText("Gmail");

    if (with_credentials) {
        list->set_credentials({core::Credential{core::CredentialType::Password, QString{"examplePassword"}}});
    }

    QVERIFY(editor.validate());
    QVERIFY(error->isHidden());
}

void AccountEditorTest::invalid_account_name_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    const auto* error = name_error(editor);

    QVERIFY(field);
    QVERIFY(error);

    // Do not introduce validation errors while initially typing.
    field->setText("   ");

    QVERIFY(error->isHidden());

    // Explicit validation must display the error.
    QVERIFY(!editor.validate());
    QVERIFY(!error->isHidden());

    // An invalid edit must retain the existing error.
    field->setText(" ");

    QVERIFY(!error->isHidden());

    // Correcting the input must remove the error immediately.
    field->setText("Gmail");

    QVERIFY(error->isHidden());

    // New errors should not appear until validation is requested.
    field->clear();

    QVERIFY(error->isHidden());

    QVERIFY(!editor.validate());
    QVERIFY(!error->isHidden());
}

void AccountEditorTest::invalid_credential_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    auto* list = credential_list(editor);
    const auto* error = name_error(editor);

    QVERIFY(field);
    QVERIFY(list);
    QVERIFY(error);

    field->setText("Gmail");

    // A valid account name must not override credential validation.
    list->set_credentials({core::Credential{core::CredentialType::Password, QString{}}});

    QVERIFY(!editor.validate());
    QVERIFY(error->isHidden());

    // Correcting the credential must allow validation to succeed.
    list->set_credentials({core::Credential{core::CredentialType::Password, QString{"examplePassword"}}});

    QVERIFY(editor.validate());
}

// KEYBOARD NAVIGATION
void AccountEditorTest::focus_account_name_test() {
    ui::AccountEditor editor;

    auto* field = name_field(editor);
    QVERIFY(field);

    editor.show();
    editor.activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(&editor));

    editor.focus_account_name();

    QTRY_VERIFY(field->hasFocus());
}

QTEST_MAIN(AccountEditorTest)

#include "account_editor_test.moc"
