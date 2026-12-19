#include "AccountDialog.h"

#include "Credential.h"
#include "CredentialType.h"

#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

#include <variant>

namespace {

QLineEdit* account_name_field(const ui::AccountDialog& dialog) {
    return dialog.findChild<QLineEdit*>("accountNameLineEdit");
}

QLabel* account_name_error(const ui::AccountDialog& dialog) {
    return dialog.findChild<QLabel*>("accountNameErrorLabel");
}

QPushButton* add_button(const ui::AccountDialog& dialog) {
    return dialog.findChild<QPushButton*>("addCredentialButton");
}

QPushButton* dialog_button(const ui::AccountDialog& dialog, QDialogButtonBox::StandardButton button) {

    auto* box = dialog.findChild<QDialogButtonBox*>("buttonBox");

    return box ? box->button(button) : nullptr;
}

struct CredentialRow {
    QWidget* container = nullptr;
    QComboBox* type = nullptr;
    QLineEdit* value = nullptr;
    QLineEdit* answer = nullptr;
    QLabel* error = nullptr;
    QPushButton* remove = nullptr;

    explicit operator bool() const { return container && type && value && answer && error && remove; }

    bool set_type(core::CredentialType credential_type) const {
        const int index = type->findData(static_cast<int>(credential_type));

        if (index < 0) {
            return false;
        }

        type->setCurrentIndex(index);

        return true;
    }
};

CredentialRow credential_row(const ui::AccountDialog& dialog, qsizetype index) {

    const auto types = dialog.findChildren<QComboBox*>("credentialTypeComboBox");

    if (index < 0 || index >= types.size()) {
        return {};
    }

    auto* type = types.at(index);
    auto* container = type->parentWidget();

    return {.container = container,
            .type = type,
            .value = container->findChild<QLineEdit*>("credentialValueLineEdit"),
            .answer = container->findChild<QLineEdit*>("credentialAnswerLineEdit"),
            .error = container->findChild<QLabel*>("credentialErrorLabel"),
            .remove = container->findChild<QPushButton*>("removeCredentialButton")};
}

} // namespace

class AccountDialogTest : public QObject {
    Q_OBJECT

private slots:
    // Initial state.
    void initial_state_test();

    // Dialog acceptance.
    void accept_without_credentials_test();
    void accept_with_credentials_test();

    // Validation.
    void invalid_account_name_test_data();
    void invalid_account_name_test();

    void invalid_credentials_test_data();
    void invalid_credentials_test();

    void validation_error_lifecycle_test();

    // Credential management.
    void remove_credential_test();
    void change_credential_type_test();

    // Credential visibility.
    void credential_visibility_test();

    // Dialog cancellation.
    void cancel_dialog_test();
};

// INITIAL STATE
void AccountDialogTest::initial_state_test() {
    ui::AccountDialog dialog;

    const auto* error = account_name_error(dialog);
    const auto* add = add_button(dialog);

    QVERIFY(error);
    QVERIFY(add);

    QVERIFY(dialog.account_name().isEmpty());
    QVERIFY(dialog.credentials().empty());

    QVERIFY(error->isHidden());
    QVERIFY(add->isEnabled());
}

// DIALOG ACCEPTANCE
void AccountDialogTest::accept_without_credentials_test() {
    ui::AccountDialog dialog;

    auto* name = account_name_field(dialog);
    auto* accept = dialog_button(dialog, QDialogButtonBox::Ok);

    QVERIFY(name);
    QVERIFY(accept);

    QSignalSpy spy{&dialog, &QDialog::accepted};
    QVERIFY(spy.isValid());

    name->setText("  Gmail  ");

    accept->click();

    QCOMPARE(spy.size(), 1);
    QCOMPARE(dialog.result(), int{QDialog::Accepted});

    QCOMPARE(dialog.account_name(), QString{"Gmail"});
    QVERIFY(dialog.credentials().empty());
}

void AccountDialogTest::accept_with_credentials_test() {
    using core::CredentialType;

    ui::AccountDialog dialog;

    auto* name = account_name_field(dialog);
    auto* add = add_button(dialog);
    auto* accept = dialog_button(dialog, QDialogButtonBox::Ok);

    QVERIFY(name);
    QVERIFY(add);
    QVERIFY(accept);

    name->setText("Gmail");

    add->click();
    add->click();
    add->click();

    const auto email = credential_row(dialog, 0);
    const auto password = credential_row(dialog, 1);
    const auto qa = credential_row(dialog, 2);

    QVERIFY(email);
    QVERIFY(password);
    QVERIFY(qa);

    QVERIFY(email.set_type(CredentialType::Email));
    QVERIFY(password.set_type(CredentialType::Password));
    QVERIFY(qa.set_type(CredentialType::SecretQA));

    email.value->setText("user@example.com");
    password.value->setText("examplePassword");
    qa.value->setText("Favourite colour?");
    qa.answer->setText("Blue");

    QSignalSpy spy{&dialog, &QDialog::accepted};
    QVERIFY(spy.isValid());

    accept->click();

    QCOMPARE(spy.size(), 1);
    QCOMPARE(dialog.result(), int{QDialog::Accepted});

    const auto credentials = dialog.credentials();

    QCOMPARE(credentials.size(), std::size_t{3});

    QCOMPARE(credentials[0].type, CredentialType::Email);
    QCOMPARE(std::get<QString>(credentials[0].value), QString{"user@example.com"});

    QCOMPARE(credentials[1].type, CredentialType::Password);
    QCOMPARE(std::get<QString>(credentials[1].value), QString{"examplePassword"});

    QCOMPARE(credentials[2].type, CredentialType::SecretQA);

    QVERIFY((std::get<core::SecretQA>(credentials[2].value) == core::SecretQA{"Favourite colour?", "Blue"}));
}

// ACCOUNT NAME VALIDATION
void AccountDialogTest::invalid_account_name_test_data() {
    QTest::addColumn<QString>("name");

    QTest::newRow("empty") << QString{};
    QTest::newRow("whitespace") << QString{"   "};
}

void AccountDialogTest::invalid_account_name_test() {
    QFETCH(QString, name);

    ui::AccountDialog dialog;

    auto* field = account_name_field(dialog);
    auto* error = account_name_error(dialog);
    auto* accept = dialog_button(dialog, QDialogButtonBox::Ok);

    QVERIFY(field);
    QVERIFY(error);
    QVERIFY(accept);

    QSignalSpy spy{&dialog, &QDialog::accepted};
    QVERIFY(spy.isValid());

    field->setText(name);

    QVERIFY(error->isHidden());

    accept->click();

    QVERIFY(spy.isEmpty());
    QVERIFY(!error->isHidden());
    QVERIFY(!error->text().isEmpty());
}

// CREDENTIAL VALIDATION
void AccountDialogTest::invalid_credentials_test_data() {
    using core::CredentialType;

    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("value");
    QTest::addColumn<QString>("answer");

    QTest::newRow("empty-email") << static_cast<int>(CredentialType::Email) << QString{} << QString{};

    QTest::newRow("empty-password") << static_cast<int>(CredentialType::Password) << QString{"   "} << QString{};

    QTest::newRow("empty-secret-qa") << static_cast<int>(CredentialType::SecretQA) << QString{} << QString{};

    QTest::newRow("missing-question") << static_cast<int>(CredentialType::SecretQA) << QString{} << QString{"Blue"};

    QTest::newRow("missing-answer") << static_cast<int>(CredentialType::SecretQA) << QString{"Favourite colour?"}
                                    << QString{};
}

void AccountDialogTest::invalid_credentials_test() {
    QFETCH(int, type);
    QFETCH(QString, value);
    QFETCH(QString, answer);

    ui::AccountDialog dialog;

    auto* name = account_name_field(dialog);
    auto* add = add_button(dialog);
    auto* accept = dialog_button(dialog, QDialogButtonBox::Ok);

    QVERIFY(name);
    QVERIFY(add);
    QVERIFY(accept);

    name->setText("Gmail");

    add->click();

    const auto row = credential_row(dialog, 0);

    QVERIFY(row);

    QVERIFY(row.set_type(static_cast<core::CredentialType>(type)));

    row.value->setText(value);
    row.answer->setText(answer);

    QVERIFY(row.error->isHidden());

    QSignalSpy spy{&dialog, &QDialog::accepted};
    QVERIFY(spy.isValid());

    accept->click();

    QVERIFY(spy.isEmpty());

    QVERIFY(!row.error->isHidden());
    QVERIFY(!row.error->text().isEmpty());
}

// VALIDATION ERROR LIFECYCLE
void AccountDialogTest::validation_error_lifecycle_test() {
    ui::AccountDialog dialog;

    auto* name = account_name_field(dialog);
    auto* name_error = account_name_error(dialog);
    auto* add = add_button(dialog);
    auto* accept = dialog_button(dialog, QDialogButtonBox::Ok);

    QVERIFY(name);
    QVERIFY(name_error);
    QVERIFY(add);
    QVERIFY(accept);

    add->click();

    const auto row = credential_row(dialog, 0);

    QVERIFY(row);

    QVERIFY(name_error->isHidden());
    QVERIFY(row.error->isHidden());

    QSignalSpy spy{&dialog, &QDialog::accepted};
    QVERIFY(spy.isValid());

    // Submission should display all invalid fields.
    accept->click();

    QVERIFY(spy.isEmpty());
    QVERIFY(!name_error->isHidden());
    QVERIFY(!row.error->isHidden());

    // Correcting one input must not dismiss unrelated errors.
    name->setText("Gmail");

    QVERIFY(name_error->isHidden());
    QVERIFY(!row.error->isHidden());

    row.value->setText("user@example.com");

    QVERIFY(row.error->isHidden());

    // Do not introduce new errors until another submission.
    row.value->clear();

    QVERIFY(row.error->isHidden());

    accept->click();

    QVERIFY(spy.isEmpty());
    QVERIFY(!row.error->isHidden());

    row.value->setText("user@example.com");

    accept->click();

    QCOMPARE(spy.size(), 1);
    QCOMPARE(dialog.result(), int{QDialog::Accepted});
}

// CREDENTIAL ROW MANAGEMENT
void AccountDialogTest::remove_credential_test() {
    using core::CredentialType;

    ui::AccountDialog dialog;

    auto* add = add_button(dialog);
    QVERIFY(add);

    add->click();
    add->click();
    add->click();

    const auto first = credential_row(dialog, 0);
    const auto middle = credential_row(dialog, 1);
    const auto last = credential_row(dialog, 2);

    QVERIFY(first);
    QVERIFY(middle);
    QVERIFY(last);

    QVERIFY(first.set_type(CredentialType::Email));
    QVERIFY(middle.set_type(CredentialType::Password));
    QVERIFY(last.set_type(CredentialType::Username));

    first.value->setText("user@example.com");
    middle.value->setText("examplePassword");
    last.value->setText("example_user");

    const QPointer<QWidget> removed{middle.container};

    middle.remove->click();

    // Removal must immediately update the credential collection.
    const auto credentials = dialog.credentials();

    QCOMPARE(credentials.size(), std::size_t{2});

    QCOMPARE(credentials[0].type, CredentialType::Email);
    QCOMPARE(std::get<QString>(credentials[0].value), QString{"user@example.com"});

    QCOMPARE(credentials[1].type, CredentialType::Username);
    QCOMPARE(std::get<QString>(credentials[1].value), QString{"example_user"});

    // The removed row should eventually be destroyed.
    QTRY_VERIFY(removed.isNull());
}

// CREDENTIAL CONFIGURATION
void AccountDialogTest::change_credential_type_test() {
    using core::CredentialType;

    ui::AccountDialog dialog;

    auto* add = add_button(dialog);
    QVERIFY(add);

    add->click();

    const auto row = credential_row(dialog, 0);

    QVERIFY(row);

    QVERIFY(row.set_type(CredentialType::Password));

    row.value->setText("examplePassword");

    QVERIFY(row.set_type(CredentialType::SecretQA));

    // Previous sensitive data must not carry into the new type.
    QVERIFY(row.value->text().isEmpty());
    QVERIFY(row.answer->text().isEmpty());

    QVERIFY(!row.answer->isHidden());

    QCOMPARE(row.value->echoMode(), QLineEdit::Normal);
    QCOMPARE(row.answer->echoMode(), QLineEdit::Password);

    row.value->setText("Favourite colour?");
    row.answer->setText("Blue");

    QVERIFY(row.set_type(CredentialType::Username));

    QVERIFY(row.value->text().isEmpty());
    QVERIFY(row.answer->text().isEmpty());
    QVERIFY(row.answer->isHidden());

    QCOMPARE(row.value->echoMode(), QLineEdit::Normal);

    const auto credentials = dialog.credentials();

    QCOMPARE(credentials.size(), std::size_t{1});
    QCOMPARE(credentials.front().type, CredentialType::Username);
    QVERIFY(std::holds_alternative<QString>(credentials.front().value));
}

// CREDENTIAL VISIBILITY
void AccountDialogTest::credential_visibility_test() {
    using core::CredentialType;

    ui::AccountDialog dialog;

    auto* add = add_button(dialog);
    QVERIFY(add);

    add->click();

    const auto row = credential_row(dialog, 0);

    QVERIFY(row);

    QVERIFY(row.set_type(CredentialType::Password));

    const QString password = "examplePassword";

    row.value->setText(password);

    auto* action = row.value->findChild<QAction*>("credentialVisibilityAction");

    QVERIFY(action);
    QVERIFY(action->isVisible());

    QCOMPARE(row.value->echoMode(), QLineEdit::Password);

    action->trigger();

    QCOMPARE(row.value->echoMode(), QLineEdit::Normal);
    QCOMPARE(row.value->text(), password);

    action->trigger();

    QCOMPARE(row.value->echoMode(), QLineEdit::Password);
    QCOMPARE(row.value->text(), password);

    // Changing types must reset the reveal state.
    action->trigger();

    QVERIFY(row.set_type(CredentialType::Username));

    QVERIFY(!action->isVisible());
    QVERIFY(!action->isChecked());

    QVERIFY(row.set_type(CredentialType::Password));

    QCOMPARE(row.value->echoMode(), QLineEdit::Password);
    QVERIFY(!action->isChecked());
}

// DIALOG CANCELLATION
void AccountDialogTest::cancel_dialog_test() {
    ui::AccountDialog dialog;

    auto* name = account_name_field(dialog);
    auto* cancel = dialog_button(dialog, QDialogButtonBox::Cancel);

    QVERIFY(name);
    QVERIFY(cancel);

    name->setText("Gmail");

    QSignalSpy accepted_spy{&dialog, &QDialog::accepted};
    QSignalSpy rejected_spy{&dialog, &QDialog::rejected};

    QVERIFY(accepted_spy.isValid());
    QVERIFY(rejected_spy.isValid());

    cancel->click();

    QVERIFY(accepted_spy.isEmpty());
    QCOMPARE(rejected_spy.size(), 1);

    QCOMPARE(dialog.result(), int{QDialog::Rejected});
}

QTEST_MAIN(AccountDialogTest)

#include "account_dialog_test.moc"
