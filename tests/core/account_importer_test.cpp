#include "Account.h"
#include "AccountExporter.h"
#include "AccountImporter.h"
#include "Credential.h"
#include "CredentialType.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QtTest>

#include <utility>
#include <variant>
#include <vector>

Q_DECLARE_METATYPE(core::JsonImportError)
Q_DECLARE_METATYPE(core::CsvImportError)

namespace {

// TEST DATA
core::Credential make_credential(core::CredentialType type, core::CredentialValue value) {
    core::Credential credential;

    credential.type = type;
    credential.value = std::move(value);

    return credential;
}

QJsonObject make_json_account() {
    return QJsonObject{{"name", "Example"},
                       {"created_at", "2025-01-01T10:00:00.000Z"},
                       {"updated_at", "2025-02-01T12:00:00.000Z"},
                       {"credentials", QJsonArray{}}};
}

QByteArray encode_json_document(const QJsonArray& accounts) {
    const QJsonObject document{{"format", "accounts-manager"}, {"version", 1}, {"accounts", accounts}};

    return QJsonDocument{document}.toJson(QJsonDocument::Compact);
}

// CREDENTIAL VERIFICATION
void verify_string_credential(const core::Credential& credential, core::CredentialType expected_type,
                              const QString& expected_value) {
    QCOMPARE(credential.type, expected_type);

    const auto* value = std::get_if<QString>(&credential.value);

    QVERIFY(value != nullptr);
    QCOMPARE(*value, expected_value);
    QVERIFY(!credential.id.value.isNull());
}

} // namespace

class AccountImporterTest : public QObject {
    Q_OBJECT

private slots:
    // JSON IMPORT
    void json_import_valid_accounts();
    void json_import_empty_document();
    void json_import_invalid_document_data();
    void json_import_invalid_document();

    // CSV IMPORT
    void csv_import_valid_accounts();
    void csv_import_quoted_fields();
    void csv_import_unicode_and_lf();
    void csv_import_empty_document();
    void csv_import_invalid_document_data();
    void csv_import_invalid_document();

    // ENTITY IDENTITIES
    void import_generates_new_identities_data();
    void import_generates_new_identities();

    // ROUND-TRIP TESTS
    void json_export_import_round_trip();
    void csv_export_import_round_trip();
};

// JSON IMPORT
void AccountImporterTest::json_import_valid_accounts() {
    const QByteArray data = R"({
        "format": "accounts-manager",
        "version": 1,
        "accounts": [
            {
                "name": "Example",
                "created_at": "2025-01-01T10:00:00.000Z",
                "updated_at": "2025-02-01T12:00:00.000Z",
                "credentials": [
                    {"type": "username", "value": "example_user"},
                    {"type": "email", "value": "user@example.com"},
                    {"type": "password", "value": " secret password "},
                    {
                        "type": "secret_qa",
                        "value": {
                            "question": "Favourite colour?",
                            "answer": "Blue"
                        }
                    },
                    {"type": "recovery_phrase", "value": "example recovery phrase"},
                    {"type": "pin", "value": "0123"},
                    {"type": "expiry_date", "value": "12/30"},
                    {"type": "phone_number", "value": "0400000000"}
                ]
            },
            {
                "name": "Empty account",
                "created_at": "2025-03-01T10:00:00.000Z",
                "updated_at": "2025-03-01T10:00:00.000Z",
                "credentials": []
            }
        ]
    })";

    const auto result = core::import_accounts_from_json(data);

    QVERIFY(result.has_value());
    QCOMPARE(result->size(), std::size_t{2});

    const auto& account = result->at(0);

    QCOMPARE(account.name(), QStringLiteral("Example"));
    QVERIFY(!account.id().value.isNull());

    QCOMPARE(account.created_at(), QDateTime::fromString("2025-01-01T10:00:00.000Z", Qt::ISODateWithMs));

    QCOMPARE(account.updated_at(), QDateTime::fromString("2025-02-01T12:00:00.000Z", Qt::ISODateWithMs));

    const auto& credentials = account.credentials();

    QCOMPARE(credentials.size(), std::size_t{8});

    verify_string_credential(credentials[0], core::CredentialType::Username, "example_user");
    verify_string_credential(credentials[1], core::CredentialType::Email, "user@example.com");
    verify_string_credential(credentials[2], core::CredentialType::Password, " secret password ");

    // Structured security questions must retain both fields.
    QCOMPARE(credentials[3].type, core::CredentialType::SecretQA);
    QVERIFY(!credentials[3].id.value.isNull());

    const auto* secret_qa = std::get_if<core::SecretQA>(&credentials[3].value);

    QVERIFY(secret_qa != nullptr);
    QCOMPARE(secret_qa->question, QStringLiteral("Favourite colour?"));
    QCOMPARE(secret_qa->answer, QStringLiteral("Blue"));

    verify_string_credential(credentials[4], core::CredentialType::RecoveryPhrase, "example recovery phrase");
    verify_string_credential(credentials[5], core::CredentialType::Pin, "0123");
    verify_string_credential(credentials[6], core::CredentialType::ExpiryDate, "12/30");
    verify_string_credential(credentials[7], core::CredentialType::PhoneNumber, "0400000000");

    const auto& empty_account = result->at(1);

    QCOMPARE(empty_account.name(), QStringLiteral("Empty account"));
    QVERIFY(empty_account.credentials().empty());
    QVERIFY(!empty_account.id().value.isNull());
    QVERIFY(account.id() != empty_account.id());
}

void AccountImporterTest::json_import_empty_document() {
    const auto result = core::import_accounts_from_json(encode_json_document(QJsonArray{}));

    QVERIFY(result.has_value());
    QVERIFY(result->empty());
}

void AccountImporterTest::json_import_invalid_document_data() {
    using Error = core::JsonImportError;

    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<Error>("expected_error");

    // INVALID JSON
    QTest::newRow("empty-document") << QByteArray{} << Error::InvalidJson;

    QTest::newRow("malformed-json") << QByteArray{R"({"accounts":)"} << Error::InvalidJson;

    // INVALID DOCUMENT STRUCTURE
    QTest::newRow("array-root") << QByteArray{"[]"} << Error::InvalidFormat;

    QTest::newRow("missing-format") << QByteArray{R"({"version":1,"accounts":[]})"} << Error::InvalidFormat;

    QTest::newRow("incorrect-format") << QByteArray{R"({"format":"unknown","version":1,"accounts":[]})"}
                                      << Error::InvalidFormat;

    QTest::newRow("unsupported-version") << QByteArray{R"({"format":"accounts-manager","version":2,"accounts":[]})"}
                                         << Error::UnsupportedVersion;

    QTest::newRow("missing-accounts") << QByteArray{R"({"format":"accounts-manager","version":1})"}
                                      << Error::InvalidFormat;

    QTest::newRow("invalid-accounts-type")
        << QByteArray{R"({"format":"accounts-manager","version":1,"accounts":{}})"} << Error::InvalidFormat;

    // INVALID ACCOUNT FIELDS
    const auto add_invalid_account = [](const char* name, const QJsonValue& account, Error error) {
        QTest::newRow(name) << encode_json_document(QJsonArray{account}) << error;
    };

    const auto add_invalid_field = [&add_invalid_account](const char* name, const QString& field,
                                                          const QJsonValue& value, Error error) {
        auto account = make_json_account();

        account[field] = value;

        add_invalid_account(name, account, error);
    };

    const auto add_missing_field = [&add_invalid_account](const char* name, const QString& field, Error error) {
        auto account = make_json_account();

        account.remove(field);

        add_invalid_account(name, account, error);
    };

    add_invalid_account("account-not-object", 42, Error::InvalidAccount);

    add_missing_field("missing-account-name", "name", Error::InvalidAccount);

    add_invalid_field("empty-account-name", "name", "", Error::InvalidAccount);
    add_invalid_field("whitespace-account-name", "name", "   ", Error::InvalidAccount);
    add_invalid_field("non-string-account-name", "name", 123, Error::InvalidAccount);

    add_missing_field("missing-credentials", "credentials", Error::InvalidAccount);

    add_invalid_field("invalid-credentials-type", "credentials", QJsonObject{}, Error::InvalidAccount);

    // INVALID TIMESTAMPS
    add_missing_field("missing-created-at", "created_at", Error::InvalidTimestamp);

    add_invalid_field("invalid-created-at", "created_at", "not-a-date", Error::InvalidTimestamp);

    add_invalid_field("invalid-updated-at", "updated_at", "not-a-date", Error::InvalidTimestamp);

    // INVALID CREDENTIALS
    const auto add_invalid_credential = [&add_invalid_field](const char* name, const QJsonValue& credential) {
        add_invalid_field(name, "credentials", QJsonArray{credential}, Error::InvalidCredential);
    };

    add_invalid_credential("credential-not-object", 42);

    add_invalid_credential("missing-credential-type", QJsonObject{{"value", "example"}});

    add_invalid_credential("missing-credential-value", QJsonObject{{"type", "password"}});

    add_invalid_credential("unknown-credential-type", QJsonObject{{"type", "unknown"}, {"value", "example"}});

    add_invalid_credential("none-credential-type", QJsonObject{{"type", "none"}, {"value", "example"}});

    add_invalid_credential("empty-credential-value", QJsonObject{{"type", "password"}, {"value", ""}});

    add_invalid_credential("whitespace-credential-value", QJsonObject{{"type", "password"}, {"value", "   "}});

    add_invalid_credential("non-string-password", QJsonObject{{"type", "password"}, {"value", 123}});

    add_invalid_credential("invalid-secret-qa-type", QJsonObject{{"type", "secret_qa"}, {"value", "not an object"}});

    add_invalid_credential(
        "secret-qa-missing-answer",
        QJsonObject{{"type", "secret_qa"}, {"value", QJsonObject{{"question", "Favourite colour?"}}}});

    add_invalid_credential(
        "secret-qa-empty-question",
        QJsonObject{{"type", "secret_qa"}, {"value", QJsonObject{{"question", ""}, {"answer", "Blue"}}}});

    add_invalid_credential(
        "secret-qa-empty-answer",
        QJsonObject{{"type", "secret_qa"}, {"value", QJsonObject{{"question", "Favourite colour?"}, {"answer", ""}}}});

    // A partially valid document must still be rejected.
    auto invalid_account = make_json_account();

    invalid_account["name"] = "";

    QTest::newRow("invalid-account-after-valid-account")
        << encode_json_document(QJsonArray{make_json_account(), invalid_account}) << Error::InvalidAccount;
}

void AccountImporterTest::json_import_invalid_document() {
    QFETCH(QByteArray, data);
    QFETCH(core::JsonImportError, expected_error);

    const auto result = core::import_accounts_from_json(data);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), expected_error);
}

// CSV IMPORT
void AccountImporterTest::csv_import_valid_accounts() {
    const QByteArray data = "name,username,email,password\r\n"
                            "Example,example_user,user@example.com,secret\r\n"
                            "Password only,,,password123\r\n"
                            "Empty account,,,\r\n";

    const auto before = QDateTime::currentDateTimeUtc();

    const auto result = core::import_accounts_from_csv(data);

    const auto after = QDateTime::currentDateTimeUtc();

    QVERIFY(result.has_value());
    QCOMPARE(result->size(), std::size_t{3});

    const auto& first = result->at(0);

    QCOMPARE(first.name(), QStringLiteral("Example"));
    QCOMPARE(first.credentials().size(), std::size_t{3});

    verify_string_credential(first.credentials()[0], core::CredentialType::Username, "example_user");
    verify_string_credential(first.credentials()[1], core::CredentialType::Email, "user@example.com");
    verify_string_credential(first.credentials()[2], core::CredentialType::Password, "secret");

    // Empty CSV fields must not produce credentials.
    const auto& second = result->at(1);

    QCOMPARE(second.name(), QStringLiteral("Password only"));
    QCOMPARE(second.credentials().size(), std::size_t{1});

    verify_string_credential(second.credentials()[0], core::CredentialType::Password, "password123");

    const auto& third = result->at(2);

    QCOMPARE(third.name(), QStringLiteral("Empty account"));
    QVERIFY(third.credentials().empty());

    QVERIFY(first.id() != second.id());
    QVERIFY(first.id() != third.id());
    QVERIFY(second.id() != third.id());

    // CSV does not contain timestamps, so import must generate them.
    for (const auto& account : *result) {
        QVERIFY(!account.id().value.isNull());

        QVERIFY(account.created_at().isValid());
        QVERIFY(account.updated_at().isValid());

        QVERIFY(account.created_at() >= before);
        QVERIFY(account.created_at() <= after);

        QCOMPARE(account.created_at(), account.updated_at());
        QCOMPARE(account.created_at().timeSpec(), Qt::UTC);
        QCOMPARE(account.updated_at().timeSpec(), Qt::UTC);
    }
}

void AccountImporterTest::csv_import_quoted_fields() {
    const QByteArray data = "name,username,email,password\r\n"
                            "\"Example, Inc.\","
                            "\"user\"\"name\","
                            "user@example.com,"
                            "\" first line\r\nsecond line, \"\"quoted\"\" \"\r\n";

    const auto result = core::import_accounts_from_csv(data);

    QVERIFY(result.has_value());
    QCOMPARE(result->size(), std::size_t{1});

    const auto& account = result->front();

    QCOMPARE(account.name(), QStringLiteral("Example, Inc."));
    QCOMPARE(account.credentials().size(), std::size_t{3});

    verify_string_credential(account.credentials()[0], core::CredentialType::Username, "user\"name");
    verify_string_credential(account.credentials()[1], core::CredentialType::Email, "user@example.com");

    // Quoting must preserve embedded line breaks, commas and whitespace.
    verify_string_credential(account.credentials()[2], core::CredentialType::Password,
                             " first line\r\nsecond line, \"quoted\" ");
}

void AccountImporterTest::csv_import_unicode_and_lf() {
    // Accept LF separators and a final record without a line break.
    const auto data = QStringLiteral("name,username,email,password\n"
                                     "日本語,ユーザー,,pässwörd")
                          .toUtf8();

    const auto result = core::import_accounts_from_csv(data);

    QVERIFY(result.has_value());
    QCOMPARE(result->size(), std::size_t{1});

    const auto& account = result->front();

    QCOMPARE(account.name(), QStringLiteral("日本語"));
    QCOMPARE(account.credentials().size(), std::size_t{2});

    verify_string_credential(account.credentials()[0], core::CredentialType::Username, QStringLiteral("ユーザー"));

    verify_string_credential(account.credentials()[1], core::CredentialType::Password, QStringLiteral("pässwörd"));
}

void AccountImporterTest::csv_import_empty_document() {
    const auto result = core::import_accounts_from_csv("name,username,email,password\r\n");

    QVERIFY(result.has_value());
    QVERIFY(result->empty());
}

void AccountImporterTest::csv_import_invalid_document_data() {
    using Error = core::CsvImportError;

    QTest::addColumn<QByteArray>("data");
    QTest::addColumn<Error>("expected_error");

    // INVALID HEADERS
    QTest::newRow("empty-document") << QByteArray{} << Error::InvalidHeader;

    QTest::newRow("missing-header") << QByteArray{"Example,user,user@example.com,secret\r\n"} << Error::InvalidHeader;

    QTest::newRow("incorrect-header") << QByteArray{"account,user,email,pass\r\n"} << Error::InvalidHeader;

    QTest::newRow("missing-header-column") << QByteArray{"name,username,password\r\n"} << Error::InvalidHeader;

    QTest::newRow("extra-header-column") << QByteArray{"name,username,email,password,notes\r\n"}
                                         << Error::InvalidHeader;

    // INVALID RECORDS
    const QByteArray header = "name,username,email,password\r\n";

    const auto add_invalid_record = [&header](const char* name, const QByteArray& record, Error error) {
        QTest::newRow(name) << (header + record) << error;
    };

    add_invalid_record("missing-record-column", "Example,user,secret\r\n", Error::InvalidRecord);

    add_invalid_record("extra-record-column", "Example,user,,secret,extra\r\n", Error::InvalidRecord);

    add_invalid_record("unterminated-quoted-field", "\"Example,user,,secret\r\n", Error::InvalidRecord);

    add_invalid_record("quote-in-unquoted-field", "Exam\"ple,user,,secret\r\n", Error::InvalidRecord);

    add_invalid_record("characters-after-closing-quote", "\"Example\"invalid,user,,secret\r\n", Error::InvalidRecord);

    // INVALID ACCOUNTS
    add_invalid_record("empty-account-name", ",user,,secret\r\n", Error::InvalidAccount);

    add_invalid_record("whitespace-account-name", "   ,user,,secret\r\n", Error::InvalidAccount);

    // INVALID CREDENTIALS
    add_invalid_record("whitespace-credential", "Example,,,   \r\n", Error::InvalidCredential);

    // A partially valid document must still be rejected.
    add_invalid_record("invalid-record-after-valid-record",
                       "Valid,user,,secret\r\n"
                       "Invalid,user\r\n",
                       Error::InvalidRecord);
}

void AccountImporterTest::csv_import_invalid_document() {
    QFETCH(QByteArray, data);
    QFETCH(core::CsvImportError, expected_error);

    const auto result = core::import_accounts_from_csv(data);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), expected_error);
}

// ENTITY IDENTITIES
void AccountImporterTest::import_generates_new_identities_data() {
    QTest::addColumn<bool>("is_json");

    QTest::newRow("json") << true;
    QTest::newRow("csv") << false;
}

void AccountImporterTest::import_generates_new_identities() {
    QFETCH(bool, is_json);

    const std::vector<core::Account> accounts{
        core::Account{"Example", {make_credential(core::CredentialType::Password, QStringLiteral("secret"))}}};

    const auto& original = accounts.front();

    const auto verify_imports = [&original](const auto& first_import, const auto& second_import) {
        QVERIFY(first_import.has_value());
        QVERIFY(second_import.has_value());

        QCOMPARE(first_import->size(), std::size_t{1});
        QCOMPARE(second_import->size(), std::size_t{1});

        const auto& first = first_import->front();
        const auto& second = second_import->front();

        QVERIFY(!first.id().value.isNull());
        QVERIFY(!second.id().value.isNull());

        QVERIFY(first.id() != original.id());
        QVERIFY(second.id() != original.id());
        QVERIFY(first.id() != second.id());

        QCOMPARE(first.credentials().size(), std::size_t{1});
        QCOMPARE(second.credentials().size(), std::size_t{1});

        const auto& original_id = original.credentials().front().id;
        const auto& first_id = first.credentials().front().id;
        const auto& second_id = second.credentials().front().id;

        QVERIFY(!first_id.value.isNull());
        QVERIFY(!second_id.value.isNull());

        QVERIFY(first_id != original_id);
        QVERIFY(second_id != original_id);
        QVERIFY(first_id != second_id);
    };

    if (is_json) {
        const auto data = core::export_accounts_to_json(accounts);

        verify_imports(core::import_accounts_from_json(data), core::import_accounts_from_json(data));

    } else {
        const auto data = core::export_accounts_to_csv(accounts);

        QVERIFY(data.has_value());

        verify_imports(core::import_accounts_from_csv(*data), core::import_accounts_from_csv(*data));
    }
}

// ROUND-TRIP TESTS
void AccountImporterTest::json_export_import_round_trip() {
    const auto created_at = QDateTime::fromString("2025-01-01T10:00:00.000Z", Qt::ISODateWithMs);

    const auto updated_at = QDateTime::fromString("2025-02-01T12:00:00.000Z", Qt::ISODateWithMs);

    const std::vector<core::Account> accounts{
        core::Account::restore(
            core::AccountId{}, QStringLiteral("日本語 account"),
            {make_credential(core::CredentialType::Username, QStringLiteral("example_user")),
             make_credential(core::CredentialType::Password, QStringLiteral(" secret,\"password\"\n ")),
             make_credential(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}),
             make_credential(core::CredentialType::Password, QStringLiteral("another password"))},
            created_at, updated_at),
        core::Account{"Empty account", {}}};

    const auto original_json = core::export_accounts_to_json(accounts);
    const auto imported_accounts = core::import_accounts_from_json(original_json);

    QVERIFY(imported_accounts.has_value());
    QCOMPARE(imported_accounts->size(), accounts.size());

    QCOMPARE(core::export_accounts_to_json(*imported_accounts), original_json);

    // Entity identities are deliberately excluded from JSON.
    QVERIFY(imported_accounts->front().id() != accounts.front().id());
}

void AccountImporterTest::csv_export_import_round_trip() {
    const std::vector<core::Account> accounts{
        core::Account{"Example, Inc.",
                      {make_credential(core::CredentialType::Username, QStringLiteral("user\"name")),
                       make_credential(core::CredentialType::Email, QStringLiteral("user@example.com")),
                       make_credential(core::CredentialType::Password, QStringLiteral(" first line\r\nsecond line "))}},
        core::Account{QStringLiteral("日本語"),
                      {make_credential(core::CredentialType::Password, QStringLiteral("pässwörd"))}},
        core::Account{"Empty account", {}}};

    const auto original_csv = core::export_accounts_to_csv(accounts);

    QVERIFY(original_csv.has_value());

    const auto imported_accounts = core::import_accounts_from_csv(*original_csv);

    QVERIFY(imported_accounts.has_value());
    QCOMPARE(imported_accounts->size(), accounts.size());

    const auto imported_csv = core::export_accounts_to_csv(*imported_accounts);

    QVERIFY(imported_csv.has_value());
    QCOMPARE(*imported_csv, *original_csv);
}

QTEST_APPLESS_MAIN(AccountImporterTest)

#include "account_importer_test.moc"
