#include "Account.h"
#include "AccountExporter.h"
#include "Credential.h"
#include "CredentialType.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QtTest>

#include <vector>

class AccountExporterTest : public QObject {
    Q_OBJECT

private slots:
    // JSON EXPORT
    void empty_accounts_json_test();
    void single_account_json_test();
    void multiple_accounts_json_test();
    void account_without_credentials_json_test();
    void string_credentials_json_test();
    void secret_qa_json_test();
    void timestamps_json_test();
    void special_characters_json_test();
    void internal_ids_omitted_json_test();

    // CSV EXPORT
    void empty_accounts_csv_test();
    void single_account_csv_test();
    void multiple_accounts_csv_test();
    void account_without_credentials_csv_test();
    void missing_credentials_csv_test();
    void credential_order_csv_test();

    // CSV ESCAPING
    void comma_escaping_csv_test();
    void quote_escaping_csv_test();
    void newline_escaping_csv_test();
    void unicode_csv_test();

    // CSV ERRORS
    void unsupported_credential_type_csv_test();
    void duplicate_credential_type_csv_test();
    void invalid_credential_value_csv_test();
};

// JSON EXPORT
void AccountExporterTest::empty_accounts_json_test() {
    const std::vector<core::Account> accounts;

    const auto result = core::export_accounts_to_json(accounts);

    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(result, &error);

    QCOMPARE(error.error, QJsonParseError::NoError);
    QVERIFY(document.isObject());

    const auto root = document.object();

    QCOMPARE(root.value("format").toString(), QString("accounts-manager"));

    QCOMPARE(root.value("version").toInt(), 1);

    QVERIFY(root.value("accounts").isArray());
    QVERIFY(root.value("accounts").toArray().isEmpty());
}

void AccountExporterTest::single_account_json_test() {
    const std::vector<core::Account> accounts{core::Account{"GitHub"}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    QVERIFY(document.isObject());

    const auto exported_accounts = document.object().value("accounts").toArray();

    QCOMPARE(exported_accounts.size(), 1);

    const auto account = exported_accounts.at(0).toObject();

    QCOMPARE(account.value("name").toString(), QString("GitHub"));
}

void AccountExporterTest::multiple_accounts_json_test() {
    const std::vector<core::Account> accounts{core::Account{"GitHub"}, core::Account{"Google"}, core::Account{"Steam"}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    const auto exported_accounts = document.object().value("accounts").toArray();

    QCOMPARE(exported_accounts.size(), 3);

    QCOMPARE(exported_accounts.at(0).toObject().value("name").toString(), QString("GitHub"));

    QCOMPARE(exported_accounts.at(1).toObject().value("name").toString(), QString("Google"));

    QCOMPARE(exported_accounts.at(2).toObject().value("name").toString(), QString("Steam"));
}

void AccountExporterTest::account_without_credentials_json_test() {
    const std::vector<core::Account> accounts{core::Account{"GitHub"}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    const auto account = document.object().value("accounts").toArray().at(0).toObject();

    QVERIFY(account.value("credentials").isArray());
    QVERIFY(account.value("credentials").toArray().isEmpty());
}

void AccountExporterTest::string_credentials_json_test() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, QString{"example@example.com"}},
        core::Credential{core::CredentialType::Password, QString{"example-password"}}};

    const std::vector<core::Account> accounts{core::Account{"GitHub", credentials}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    const auto exported_credentials =
        document.object().value("accounts").toArray().at(0).toObject().value("credentials").toArray();

    QCOMPARE(exported_credentials.size(), 2);

    const auto email = exported_credentials.at(0).toObject();

    QCOMPARE(email.value("type").toString(), QString("email"));

    QVERIFY(email.value("value").isString());

    QCOMPARE(email.value("value").toString(), QString("example@example.com"));

    const auto password = exported_credentials.at(1).toObject();

    QCOMPARE(password.value("type").toString(), QString("password"));

    QVERIFY(password.value("value").isString());

    QCOMPARE(password.value("value").toString(), QString("example-password"));
}

void AccountExporterTest::secret_qa_json_test() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What was your first pet's name?", "Example"}}};

    const std::vector<core::Account> accounts{core::Account{"GitHub", credentials}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    const auto credential =
        document.object().value("accounts").toArray().at(0).toObject().value("credentials").toArray().at(0).toObject();

    QCOMPARE(credential.value("type").toString(), QString("secret_qa"));

    QVERIFY(credential.value("value").isObject());

    const auto value = credential.value("value").toObject();

    QCOMPARE(value.value("question").toString(), QString("What was your first pet's name?"));

    QCOMPARE(value.value("answer").toString(), QString("Example"));
}

void AccountExporterTest::timestamps_json_test() {
    const core::Account original{"GitHub"};

    const auto created_at = QDateTime::fromString("2026-01-01T10:30:00.123+11:00", Qt::ISODateWithMs);

    const auto updated_at = QDateTime::fromString("2026-06-01T15:45:00.456+10:00", Qt::ISODateWithMs);

    const std::vector<core::Account> accounts{
        core::Account::restore(original.id(), original.name(), {}, created_at, updated_at)};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    const auto account = document.object().value("accounts").toArray().at(0).toObject();

    QCOMPARE(account.value("created_at").toString(), created_at.toUTC().toString(Qt::ISODateWithMs));

    QCOMPARE(account.value("updated_at").toString(), updated_at.toUTC().toString(Qt::ISODateWithMs));
}

void AccountExporterTest::special_characters_json_test() {
    const QString account_name = QString::fromUtf8("日本語 \"Account\"");

    const QString password = QString::fromUtf8("password,\"quotes\"\nnewline\\日本語");

    const std::vector<core::Credential> credentials{core::Credential{core::CredentialType::Password, password}};

    const std::vector<core::Account> accounts{core::Account{account_name, credentials}};

    const auto result = core::export_accounts_to_json(accounts);

    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(result, &error);

    QCOMPARE(error.error, QJsonParseError::NoError);

    const auto account = document.object().value("accounts").toArray().at(0).toObject();

    QCOMPARE(account.value("name").toString(), account_name);

    const auto credential = account.value("credentials").toArray().at(0).toObject();

    QCOMPARE(credential.value("value").toString(), password);
}

void AccountExporterTest::internal_ids_omitted_json_test() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Password, QString{"example-password"}}};

    const std::vector<core::Account> accounts{core::Account{"GitHub", credentials}};

    const auto result = core::export_accounts_to_json(accounts);
    const auto document = QJsonDocument::fromJson(result);

    QVERIFY(document.isObject());

    const auto exported_accounts = document.object().value("accounts").toArray();

    QCOMPARE(exported_accounts.size(), 1);

    const auto account = exported_accounts.at(0).toObject();

    QVERIFY(!account.contains("id"));
    QVERIFY(!account.contains("account_id"));

    const auto exported_credentials = account.value("credentials").toArray();

    QCOMPARE(exported_credentials.size(), 1);

    const auto credential = exported_credentials.at(0).toObject();

    QVERIFY(!credential.contains("id"));
    QVERIFY(!credential.contains("credential_id"));
}

// CSV EXPORT
void AccountExporterTest::empty_accounts_csv_test() {
    const std::vector<core::Account> accounts;

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"});
}

void AccountExporterTest::single_account_csv_test() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Username, QString{"example"}},
        core::Credential{core::CredentialType::Email, QString{"example@example.com"}},
        core::Credential{core::CredentialType::Password, QString{"example-password"}}};

    const std::vector<core::Account> accounts{core::Account{"GitHub", credentials}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,example,example@example.com,example-password\r\n"});
}

void AccountExporterTest::multiple_accounts_csv_test() {
    const std::vector<core::Account> accounts{core::Account{"GitHub"}, core::Account{"Steam"},
                                              core::Account{"Netflix"}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,,,\r\n"
                                        "Steam,,,\r\n"
                                        "Netflix,,,\r\n"});
}

void AccountExporterTest::account_without_credentials_csv_test() {
    const std::vector<core::Account> accounts{core::Account{"GitHub"}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,,,\r\n"});
}

void AccountExporterTest::missing_credentials_csv_test() {
    const std::vector<core::Account> accounts{
        core::Account{"GitHub", {core::Credential{core::CredentialType::Email, QString{"example@example.com"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,,example@example.com,\r\n"});
}

void AccountExporterTest::credential_order_csv_test() {
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Password, QString{"example-password"}},
        core::Credential{core::CredentialType::Email, QString{"example@example.com"}},
        core::Credential{core::CredentialType::Username, QString{"example"}}};

    const std::vector<core::Account> accounts{core::Account{"GitHub", credentials}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,example,example@example.com,example-password\r\n"});
}

// CSV ESCAPING
void AccountExporterTest::comma_escaping_csv_test() {
    const std::vector<core::Account> accounts{
        core::Account{"Example, Account", {core::Credential{core::CredentialType::Password, QString{"hello,world"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "\"Example, Account\",,,\"hello,world\"\r\n"});
}

void AccountExporterTest::quote_escaping_csv_test() {
    const std::vector<core::Account> accounts{
        core::Account{"Example", {core::Credential{core::CredentialType::Password, QString{"hello\"world"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "Example,,,\"hello\"\"world\"\r\n"});
}

void AccountExporterTest::newline_escaping_csv_test() {
    const std::vector<core::Account> accounts{
        core::Account{"Example", {core::Credential{core::CredentialType::Password, QString{"hello\nworld"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(result.value(), QByteArray{"name,username,email,password\r\n"
                                        "Example,,,\"hello\nworld\"\r\n"});
}

void AccountExporterTest::unicode_csv_test() {
    const QString name = QString::fromUtf8("日本語");
    const QString password = QString::fromUtf8("秘密🔒");

    const std::vector<core::Account> accounts{
        core::Account{name, {core::Credential{core::CredentialType::Password, password}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(result.has_value());

    const QByteArray expected =
        QByteArray{"name,username,email,password\r\n"} + name.toUtf8() + ",,," + password.toUtf8() + "\r\n";

    QCOMPARE(result.value(), expected);
}

// CSV ERRORS
void AccountExporterTest::unsupported_credential_type_csv_test() {
    const std::vector<core::Account> accounts{core::Account{
        "GitHub", {core::Credential{core::CredentialType::SecretQA, core::SecretQA{"First pet?", "Example"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(!result.has_value());

    QCOMPARE(result.error(), core::CsvExportError::UnsupportedCredentialType);
}

void AccountExporterTest::duplicate_credential_type_csv_test() {
    const std::vector<core::Account> accounts{
        core::Account{"GitHub",
                      {core::Credential{core::CredentialType::Password, QString{"password-one"}},
                       core::Credential{core::CredentialType::Password, QString{"password-two"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(!result.has_value());

    QCOMPARE(result.error(), core::CsvExportError::DuplicateCredentialType);
}

void AccountExporterTest::invalid_credential_value_csv_test() {
    const std::vector<core::Account> accounts{core::Account{
        "GitHub", {core::Credential{core::CredentialType::Password, core::SecretQA{"Question", "Answer"}}}}};

    const auto result = core::export_accounts_to_csv(accounts);

    QVERIFY(!result.has_value());

    QCOMPARE(result.error(), core::CsvExportError::InvalidCredentialValue);
}

QTEST_APPLESS_MAIN(AccountExporterTest)

#include "account_exporter_test.moc"
