#include "Credential.h"
#include "CredentialType.h"
#include "CredentialValidator.h"

#include <QTest>

#include <vector>

class CredentialValidatorTest : public QObject {
    Q_OBJECT

private slots:
    // Valid individual credentials
    void valid_username_credential();
    void valid_password_credential();
    void valid_secretqa_credential();

    // Invalid individual credentials
    void invalid_none_type();
    void invalid_empty_string();
    void invalid_whitespace_string();

    // Invalid security questions and answers
    void invalid_secretqa_empty_question();
    void invalid_secretqa_empty_answer();
    void invalid_secretqa_whitespace_question();
    void invalid_secretqa_whitespace_answer();

    // Credential type and value mismatches
    void invalid_secretqa_type_mismatch();
    void invalid_string_type_mismatch();

    // Credential collection validation
    void valid_empty_credentials();
    void valid_single_credential();
    void valid_multiple_credentials();

    void invalid_single_credential();
    void invalid_mixed_credentials();
    void invalid_multiple_credentials();
};

// VALID INDIVIDUAL CREDENTIALS

void CredentialValidatorTest::valid_username_credential() {
    const core::Credential credential{core::CredentialType::Username, "user123"};

    QVERIFY(core::is_valid_credential(credential));
}

void CredentialValidatorTest::valid_password_credential() {
    const core::Credential credential{core::CredentialType::Password, "password123"};

    QVERIFY(core::is_valid_credential(credential));
}

void CredentialValidatorTest::valid_secretqa_credential() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "blue"}};

    QVERIFY(core::is_valid_credential(credential));
}

// INVALID INDIVIDUAL CREDENTIALS

void CredentialValidatorTest::invalid_none_type() {
    const core::Credential credential{core::CredentialType::None, "value"};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_empty_string() {
    const core::Credential credential{core::CredentialType::Username, ""};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_whitespace_string() {
    const core::Credential credential{core::CredentialType::Username, "   "};

    QVERIFY(!core::is_valid_credential(credential));
}

// INVALID SECURITY QUESTIONS AND ANSWERS

void CredentialValidatorTest::invalid_secretqa_empty_question() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"", "blue"}};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_secretqa_empty_answer() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", ""}};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_secretqa_whitespace_question() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"   ", "blue"}};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_secretqa_whitespace_answer() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "   "}};

    QVERIFY(!core::is_valid_credential(credential));
}

// CREDENTIAL TYPE AND VALUE MISMATCHES

void CredentialValidatorTest::invalid_secretqa_type_mismatch() {
    const core::Credential credential{core::CredentialType::SecretQA, "not a secret qa"};

    QVERIFY(!core::is_valid_credential(credential));
}

void CredentialValidatorTest::invalid_string_type_mismatch() {
    const core::Credential credential{core::CredentialType::Username, core::SecretQA{"Question", "Answer"}};

    QVERIFY(!core::is_valid_credential(credential));
}

// VALID CREDENTIAL COLLECTIONS

void CredentialValidatorTest::valid_empty_credentials() {
    const std::vector<core::Credential> credentials{};

    // Accounts are allowed to contain no credentials.
    QVERIFY(core::are_valid_credentials(credentials));
}

void CredentialValidatorTest::valid_single_credential() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
    };

    QVERIFY(core::are_valid_credentials(credentials));
}

void CredentialValidatorTest::valid_multiple_credentials() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Username, "user123"},
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "password123"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "blue"}},
    };

    // Every credential in the collection is valid.
    QVERIFY(core::are_valid_credentials(credentials));
}

// INVALID CREDENTIAL COLLECTIONS

void CredentialValidatorTest::invalid_single_credential() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::None, "value"},
    };

    QVERIFY(!core::are_valid_credentials(credentials));
}

void CredentialValidatorTest::invalid_mixed_credentials() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, ""},
        core::Credential{core::CredentialType::Username, "user123"},
    };

    // A single invalid credential invalidates the entire collection.
    QVERIFY(!core::are_valid_credentials(credentials));
}

void CredentialValidatorTest::invalid_multiple_credentials() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Username, ""},
        core::Credential{core::CredentialType::Password, "   "},
        core::Credential{core::CredentialType::None, "value"},
    };

    QVERIFY(!core::are_valid_credentials(credentials));
}

QTEST_GUILESS_MAIN(CredentialValidatorTest)

#include "credential_validator_test.moc"
