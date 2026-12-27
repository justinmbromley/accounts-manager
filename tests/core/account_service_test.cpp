#include "AccountService.h"
#include "Credential.h"
#include "CredentialType.h"
#include "InMemoryAccountRepository.h"
#include "ids/EntityIds.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

class AccountServiceTest : public QObject {
    Q_OBJECT

private slots:
    // CREATE
    void create_account_success_test();
    void create_account_credentials_success_test();
    void create_account_blank_name_fails_test();
    void create_account_invalid_credential_fails_test();

    void create_accounts_success_test();
    void create_accounts_empty_success_test();
    void create_accounts_blank_name_fails_test();
    void create_accounts_invalid_credential_fails_test();
    void create_accounts_duplicate_id_fails_test();
    void create_accounts_existing_id_fails_test();

    // RETRIEVE
    void find_account_by_id_success_test();
    void find_account_by_id_not_found_test();

    void find_accounts_by_name_success_test();
    void find_accounts_by_name_multiple_matches_test();
    void find_accounts_by_name_no_matches_test();

    void list_accounts_success_test();
    void list_accounts_empty_test();

    // UPDATE
    void update_account_success_test();
    void update_account_empty_credentials_success_test();
    void update_account_blank_name_fails_test();
    void update_account_invalid_credential_fails_test();
    void update_account_not_found_test();

    // DELETE
    void delete_account_success_test();
    void delete_account_not_found_test();

    // IMPORT
    void import_accounts_success_test();
    void import_accounts_empty_success_test();
    void import_accounts_blank_name_fails_test();
    void import_accounts_invalid_credential_fails_test();
    void import_accounts_duplicate_id_fails_test();
    void import_accounts_existing_id_fails_test();

    // EXPORT
    void export_accounts_to_json_success_test();
    void export_accounts_to_json_empty_test();

    void export_accounts_to_csv_success_test();
    void export_accounts_to_csv_empty_test();
    void export_accounts_to_csv_unsupported_credential_fails_test();
};

void AccountServiceTest::create_account_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";

    const auto result = service.create_account(account_name);

    QVERIFY(result.has_value());

    const auto account = service.find_account_by_id(result.value());

    QVERIFY(account.has_value());
    QCOMPARE(account->name(), account_name);
}

void AccountServiceTest::create_account_credentials_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
        core::Credential{core::CredentialType::Password, "password123"},
    };

    const auto result = service.create_account(account_name, credentials);

    QVERIFY(result.has_value());

    const auto account = service.find_account_by_id(result.value());

    QVERIFY(account.has_value());
    QCOMPARE(account->name(), account_name);
    QCOMPARE(account->credentials(), credentials);
}

void AccountServiceTest::create_account_blank_name_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto result = service.create_account("");

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::EmptyName);
}

void AccountServiceTest::create_account_invalid_credential_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";
    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
        core::Credential{core::CredentialType::None, "value"},
    };

    const auto result = service.create_account(account_name, credentials);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::InvalidCredential);

    QCOMPARE(service.list_accounts().size(), 0);
}

void AccountServiceTest::create_accounts_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const std::vector<core::Account> accounts{
        core::Account{"Gmail",
                      {core::Credential{core::CredentialType::Email, "user@example.com"},
                       core::Credential{core::CredentialType::Password, "password123"}}},
        core::Account{"GitHub"}};

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(service.list_accounts().size(), 3);

    // Verify that every supplied account was persisted unchanged.
    for (const auto& account : accounts) {
        const auto persisted_account = service.find_account_by_id(account.id());

        QVERIFY(persisted_account.has_value());
        QCOMPARE(*persisted_account, account);
    }

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::create_accounts_empty_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const std::vector<core::Account> accounts;

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::create_accounts_blank_name_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const std::vector<core::Account> accounts{core::Account{"Gmail"}, core::Account{"   "}};

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::EmptyName);

    // Verify that no new accounts were created.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::create_accounts_duplicate_id_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const core::Account gmail{"Gmail"};

    const std::vector<core::Account> accounts{gmail, gmail};

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::AlreadyExists);

    // Verify that no new accounts were created.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::create_accounts_invalid_credential_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const std::vector<core::Account> accounts{
        core::Account{"Gmail"}, core::Account{"GitHub", {core::Credential{core::CredentialType::None, "value"}}}};

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::InvalidCredential);

    // Verify that no new accounts were created.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::create_accounts_existing_id_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};

    QVERIFY(repository.add(gmail).has_value());

    const std::vector<core::Account> accounts{github, gmail};

    // Method under test.
    const auto result = service.create_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::AlreadyExists);

    // Verify that no new accounts were created.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the preceding valid account was not persisted.
    QVERIFY(!service.find_account_by_id(github.id()).has_value());

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(gmail.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, gmail);
}

// RETRIEVE
void AccountServiceTest::find_account_by_id_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto gmail_id = service.create_account("Gmail").value();
    const auto github_id = service.create_account("GitHub").value();
    const auto outlook_id = service.create_account("Outlook").value();

    const auto account = service.find_account_by_id(github_id);

    QVERIFY(account.has_value());

    QCOMPARE(account->id(), github_id);
    QCOMPARE(account->name(), "GitHub");

    QVERIFY(account->id() != gmail_id);
    QVERIFY(account->id() != outlook_id);
}

void AccountServiceTest::find_account_by_id_not_found_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto account = service.find_account_by_id(core::AccountId{});

    QVERIFY(!account.has_value());
}

void AccountServiceTest::find_accounts_by_name_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    QVERIFY(service.create_account("Gmail").has_value());

    const auto github_result = service.create_account("GitHub");
    QVERIFY(github_result.has_value());

    QVERIFY(service.create_account("Outlook").has_value());

    const auto github_id = github_result.value();

    const auto results = service.find_accounts_by_name("Git");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, github_id);
    QCOMPARE(results[0].name, "GitHub");
}

void AccountServiceTest::find_accounts_by_name_multiple_matches_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto gmail_id = service.create_account("Gmail").value();
    const auto gmail_personal_id = service.create_account("Gmail Personal").value();
    QVERIFY(service.create_account("GitHub").has_value());

    const auto results = service.find_accounts_by_name("Gmail");

    QCOMPARE(results.size(), 2);

    QCOMPARE(results[0].id, gmail_id);
    QCOMPARE(results[0].name, "Gmail");

    QCOMPARE(results[1].id, gmail_personal_id);
    QCOMPARE(results[1].name, "Gmail Personal");
}

void AccountServiceTest::find_accounts_by_name_no_matches_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    QVERIFY(service.create_account("Gmail").has_value());
    QVERIFY(service.create_account("GitHub").has_value());
    QVERIFY(service.create_account("Outlook").has_value());

    const auto results = service.find_accounts_by_name("Discord");

    QVERIFY(results.empty());
}

void AccountServiceTest::list_accounts_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto gmail_id = service.create_account("Gmail").value();
    const auto github_id = service.create_account("GitHub").value();

    const auto accounts = service.list_accounts();

    QCOMPARE(accounts.size(), 2);
    QCOMPARE(accounts[0].id(), gmail_id);
    QCOMPARE(accounts[1].id(), github_id);
}

void AccountServiceTest::list_accounts_empty_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto accounts = service.list_accounts();

    QVERIFY(accounts.empty());
}

void AccountServiceTest::update_account_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
        core::Credential{core::CredentialType::Password, "old_password"},
    };

    const auto id = service.create_account("Gmail", credentials).value();

    const QString new_name = "Outlook";

    const std::vector<core::Credential> new_credentials{
        core::Credential{core::CredentialType::Email, "user@outlook.com"},
        core::Credential{core::CredentialType::Password, "new_password"},
    };

    const auto result = service.update_account(id, new_name, new_credentials);

    QVERIFY(result.has_value());

    const auto account = service.find_account_by_id(id);

    QVERIFY(account.has_value());

    QCOMPARE(account->id(), id);
    QCOMPARE(account->name(), new_name);
    QCOMPARE(account->credentials(), new_credentials);

    QCOMPARE(service.list_accounts().size(), 1);
}

void AccountServiceTest::update_account_empty_credentials_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
        core::Credential{core::CredentialType::Password, "password123"},
    };

    const auto id = service.create_account(account_name, credentials).value();

    const auto result = service.update_account(id, account_name, {});

    QVERIFY(result.has_value());

    const auto account = service.find_account_by_id(id);

    QVERIFY(account.has_value());
    QCOMPARE(account->name(), account_name);
    QVERIFY(account->credentials().empty());
}

void AccountServiceTest::update_account_blank_name_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
    };

    const auto id = service.create_account(account_name, credentials).value();

    const auto result = service.update_account(id, "   ", {});

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::UpdateAccountError::EmptyName);

    // Verify that the original account remains unchanged.
    const auto account = service.find_account_by_id(id);

    QVERIFY(account.has_value());
    QCOMPARE(account->name(), account_name);
    QCOMPARE(account->credentials(), credentials);
}

void AccountServiceTest::update_account_invalid_credential_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const QString account_name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@gmail.com"},
        core::Credential{core::CredentialType::Password, "password123"},
    };

    const auto id = service.create_account(account_name, credentials).value();

    const std::vector<core::Credential> invalid_credentials{
        core::Credential{core::CredentialType::Email, "user@outlook.com"},
        core::Credential{core::CredentialType::None, "value"},
    };

    const auto result = service.update_account(id, "Outlook", invalid_credentials);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::UpdateAccountError::InvalidCredential);

    // Verify that the original account remains unchanged.
    const auto account = service.find_account_by_id(id);

    QVERIFY(account.has_value());
    QCOMPARE(account->name(), account_name);
    QCOMPARE(account->credentials(), credentials);
}

void AccountServiceTest::update_account_not_found_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto result = service.update_account(core::AccountId{}, "Gmail", {});

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::UpdateAccountError::NotFound);

    QVERIFY(service.list_accounts().empty());
}

void AccountServiceTest::delete_account_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto id = service.create_account("Gmail").value();

    const auto result = service.delete_account(id);

    QVERIFY(result.has_value());

    const auto account = service.find_account_by_id(id);

    QVERIFY(!account.has_value());
}

void AccountServiceTest::delete_account_not_found_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto result = service.delete_account(core::AccountId{});

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::DeleteAccountError::NotFound);
}

// IMPORT
void AccountServiceTest::import_accounts_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    QVERIFY(service.create_account("Outlook").has_value());

    const std::vector<core::Account> accounts{
        core::Account{"Gmail", {core::Credential{core::CredentialType::Email, "user@example.com"}}},
        core::Account{"GitHub"}};

    // Method under test.
    const auto result = service.import_accounts(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(service.list_accounts().size(), 3);

    for (const auto& account : accounts) {
        const auto persisted_account = service.find_account_by_id(account.id());

        QVERIFY(persisted_account.has_value());
        QCOMPARE(*persisted_account, account);
    }
}

void AccountServiceTest::import_accounts_blank_name_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const std::vector<core::Account> accounts{core::Account{"Gmail"}, core::Account{"   "}};

    const auto result = service.import_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::ImportAccountsError::EmptyName);

    QVERIFY(service.list_accounts().empty());
}

void AccountServiceTest::import_accounts_invalid_credential_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const std::vector<core::Account> accounts{
        core::Account{"Gmail"}, core::Account{"GitHub", {core::Credential{core::CredentialType::None, "value"}}}};

    const auto result = service.import_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::ImportAccountsError::InvalidCredential);

    // No accounts should be imported if validation fails.
    QVERIFY(service.list_accounts().empty());
}

void AccountServiceTest::import_accounts_duplicate_id_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account gmail{"Gmail"};

    const std::vector<core::Account> accounts{gmail, gmail};

    const auto result = service.import_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::ImportAccountsError::AlreadyExists);

    QVERIFY(service.list_accounts().empty());
}

// EXPORT
void AccountServiceTest::export_accounts_to_json_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    QVERIFY(service.create_account("Gmail").has_value());
    QVERIFY(service.create_account("GitHub").has_value());

    // Method under test.
    const auto data = service.export_accounts_to_json();

    const auto document = QJsonDocument::fromJson(data);

    QVERIFY(document.isObject());

    const auto root = document.object();

    QCOMPARE(root.value("format").toString(), QString{"accounts-manager"});

    QCOMPARE(root.value("version").toInt(), 1);

    QVERIFY(root.value("accounts").isArray());

    const auto accounts = root.value("accounts").toArray();

    QCOMPARE(accounts.size(), 2);

    QCOMPARE(accounts.at(0).toObject().value("name").toString(), QString{"Gmail"});

    QCOMPARE(accounts.at(1).toObject().value("name").toString(), QString{"GitHub"});
}

void AccountServiceTest::export_accounts_to_csv_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "examplePassword"}};

    QVERIFY(service.create_account("Gmail", credentials).has_value());

    // Method under test.
    const auto result = service.export_accounts_to_csv();

    QVERIFY(result.has_value());

    const QByteArray expected = "name,username,email,password\r\n"
                                "Gmail,,user@example.com,examplePassword\r\n";

    QCOMPARE(result.value(), expected);
}

void AccountServiceTest::export_accounts_to_csv_unsupported_credential_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}};

    QVERIFY(service.create_account("Gmail", credentials).has_value());

    const auto result = service.export_accounts_to_csv();

    QVERIFY(!result.has_value());

    QCOMPARE(result.error(), core::CsvExportError::UnsupportedCredentialType);
}

void AccountServiceTest::import_accounts_empty_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto existing_id = service.create_account("Gmail").value();

    const std::vector<core::Account> accounts;

    // Method under test.
    const auto result = service.import_accounts(accounts);

    QVERIFY(result.has_value());

    // Verify that the existing account remains unchanged.
    QCOMPARE(service.list_accounts().size(), 1);

    QVERIFY(service.find_account_by_id(existing_id).has_value());
}

void AccountServiceTest::export_accounts_to_json_empty_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto data = service.export_accounts_to_json();

    const auto document = QJsonDocument::fromJson(data);

    QVERIFY(document.isObject());

    const auto root = document.object();

    QCOMPARE(root.value("format").toString(), QString{"accounts-manager"});

    QCOMPARE(root.value("version").toInt(), 1);

    QVERIFY(root.value("accounts").isArray());
    QVERIFY(root.value("accounts").toArray().isEmpty());
}

void AccountServiceTest::export_accounts_to_csv_empty_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const auto result = service.export_accounts_to_csv();

    QVERIFY(result.has_value());

    const QByteArray expected = "name,username,email,password\r\n";

    QCOMPARE(result.value(), expected);
}

void AccountServiceTest::import_accounts_existing_id_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};

    QVERIFY(repository.add(gmail).has_value());

    const std::vector<core::Account> accounts{github, gmail};

    // Method under test.
    const auto result = service.import_accounts(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::ImportAccountsError::AlreadyExists);

    // Verify that no new accounts were imported.
    QCOMPARE(service.list_accounts().size(), 1);

    QVERIFY(!service.find_account_by_id(github.id()).has_value());

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(gmail.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, gmail);
}

QTEST_MAIN(AccountServiceTest)

#include "account_service_test.moc"
