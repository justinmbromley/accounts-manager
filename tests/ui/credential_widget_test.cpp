#include "Credential.h"
#include "CredentialType.h"
#include "CredentialWidget.h"

#include <QLabel>
#include <QLineEdit>
#include <QtTest>

class CredentialWidgetTest : public QObject {
    Q_OBJECT

private slots:
    // Ordinary credential display
    void displays_string_credential_test();
    void credential_field_is_read_only_test();

    // Sensitive credential masking
    void password_is_masked_test();
    void pin_is_masked_test();
    void recovery_phrase_is_masked_test();

    // Security question and answer
    void displays_secret_qa_test();
    void secret_qa_answer_is_masked_test();

    // Invalid credentials
    void invalid_credential_test();
};

// ORDINARY CREDENTIAL DISPLAY
void CredentialWidgetTest::displays_string_credential_test() {
    // Create an ordinary credential.
    const core::Credential credential{core::CredentialType::Email, QString{"user@example.com"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the field displaying the credential value.
    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify that the correct value is displayed without masking.
    QCOMPARE(field->text(), QString{"user@example.com"});
    QCOMPARE(field->echoMode(), QLineEdit::Normal);
}

void CredentialWidgetTest::credential_field_is_read_only_test() {
    const core::Credential credential{core::CredentialType::Username, QString{"github_user"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Credential values cannot be edited through the details panel.
    QVERIFY(field->isReadOnly());
}

// SENSITIVE CREDENTIAL MASKING
void CredentialWidgetTest::password_is_masked_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify that the field contains the correct password.
    QCOMPARE(field->text(), QString{"examplePassword"});

    // Passwords should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    // Verify that the displayed text does not expose the password.
    QVERIFY(field->displayText() != field->text());
}

void CredentialWidgetTest::pin_is_masked_test() {
    const core::Credential credential{core::CredentialType::Pin, QString{"1234"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify the underlying PIN value.
    QCOMPARE(field->text(), QString{"1234"});

    // PINs should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
}

void CredentialWidgetTest::recovery_phrase_is_masked_test() {
    const core::Credential credential{core::CredentialType::RecoveryPhrase, QString{"example recovery phrase"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify the underlying recovery phrase.
    QCOMPARE(field->text(), QString{"example recovery phrase"});

    // Recovery phrases should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
}

// SECURITY QUESTION AND ANSWER
void CredentialWidgetTest::displays_secret_qa_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the separate question and answer fields.
    const auto* question_field = widget.findChild<QLineEdit*>("credentialQuestionLineEdit");

    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_field);
    QVERIFY(answer_field);

    // Verify that both components of the credential are displayed.
    QCOMPARE(question_field->text(), QString{"Favourite colour?"});
    QCOMPARE(answer_field->text(), QString{"Blue"});

    // Neither field should allow editing.
    QVERIFY(question_field->isReadOnly());
    QVERIFY(answer_field->isReadOnly());

    // The question itself should remain visible.
    QCOMPARE(question_field->echoMode(), QLineEdit::Normal);
}

void CredentialWidgetTest::secret_qa_answer_is_masked_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the security answer field.
    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_field);

    // Verify the underlying answer.
    QCOMPARE(answer_field->text(), QString{"Blue"});

    // Security answers should be masked by default.
    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);

    QVERIFY(answer_field->displayText() != answer_field->text());
}

// INVALID CREDENTIALS
void CredentialWidgetTest::invalid_credential_test() {
    // Supply a value that does not match the credential type.
    const core::Credential credential{core::CredentialType::SecretQA, "invalid credential value"};

    ui::CredentialWidget widget{credential};

    // Invalid credentials should not produce credential fields.
    QVERIFY(widget.findChildren<QLineEdit*>().isEmpty());

    // Retrieve the invalid credential message.
    const auto* label = widget.findChild<QLabel*>("invalidCredentialLabel");

    QVERIFY(label);

    // Verify that an appropriate fallback message is displayed.
    QCOMPARE(label->text(), QString{"Invalid credential"});
}

QTEST_MAIN(CredentialWidgetTest)

#include "credential_widget_test.moc"
