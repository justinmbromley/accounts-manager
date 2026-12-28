#include "AccountService.h"
#include "Credential.h"
#include "CredentialType.h"
#include "InMemoryAccountRepository.h"
#include "ids/EntityIds.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include <variant>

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
    void import_accounts_from_json_success_test();
    void import_accounts_from_json_empty_success_test();
    void import_accounts_from_json_invalid_data_fails_test();
    void import_accounts_from_json_storage_failure_test();

    void import_accounts_from_csv_success_test();
    void import_accounts_from_csv_empty_success_test();
    void import_accounts_from_csv_invalid_data_fails_test();
    void import_accounts_from_csv_storage_failure_test();

    // EXPORT
    void export_accounts_to_json_success_test();
    void export_accounts_to_json_empty_test();

    void export_accounts_to_csv_success_test();
    void export_accounts_to_csv_empty_test();
    void export_accounts_to_csv_unsupported_credential_fails_test();
};

namespace {

class FailingAccountRepository final : public core::AccountRepository {
public:
    // CREATE
    std::expected<void, core::CreateAccountError> add(const core::Account& account) override {
        return repository_.add(account);
    }

    std::expected<void, core::CreateAccountError> add_many(std::span<const core::Account>) override {
        ++add_many_calls_;

        return std::unexpected(core::CreateAccountError::StorageFailure);
    }

    // RETRIEVE
    std::optional<core::Account> find_by_id(const core::AccountId& id) const override {
        return repository_.find_by_id(id);
    }

    std::vector<core::AccountSummary> find_accounts_by_name(const QString& query) const override {
        return repository_.find_accounts_by_name(query);
    }

    std::vector<core::Account> list() const override { return repository_.list(); }

    // UPDATE
    std::expected<void, core::UpdateAccountError> update(const core::Account& account) override {
        return repository_.update(account);
    }

    // DELETE
    std::expected<void, core::DeleteAccountError> remove(const core::AccountId& id) override {
        return repository_.remove(id);
    }

    // GETTERS
    int add_many_calls() const noexcept { return add_many_calls_; }

private:
    data::InMemoryAccountRepository repository_;
    int add_many_calls_ = 0;
};

} // namespace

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
void AccountServiceTest::import_accounts_from_json_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = R"(
        {
            "format": "accounts-manager",
            "version": 1,
            "accounts": [
                {
                    "name": "Gmail",
                    "created_at": "2026-01-01T10:00:00.000Z",
                    "updated_at": "2026-01-02T10:00:00.000Z",
                    "credentials": [
                        {
                            "type": "email",
                            "value": "user@example.com"
                        },
                        {
                            "type": "password",
                            "value": "password123"
                        }
                    ]
                },
                {
                    "name": "GitHub",
                    "created_at": "2026-01-01T10:00:00.000Z",
                    "updated_at": "2026-01-01T10:00:00.000Z",
                    "credentials": []
                }
            ]
        }
    )";

    // Method under test.
    const auto result = service.import_accounts_from_json(data);

    QVERIFY(result.has_value());

    const auto accounts = service.list_accounts();

    QCOMPARE(accounts.size(), 3);

    // Verify the imported Gmail account.
    const auto& gmail = accounts.at(1);

    QCOMPARE(gmail.name(), QString{"Gmail"});
    QCOMPARE(gmail.credentials().size(), 2);

    QCOMPARE(gmail.credentials().at(0).type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(gmail.credentials().at(0).value));

    QCOMPARE(std::get<QString>(gmail.credentials().at(0).value), QString{"user@example.com"});

    QCOMPARE(gmail.credentials().at(1).type, core::CredentialType::Password);

    QVERIFY(std::holds_alternative<QString>(gmail.credentials().at(1).value));

    QCOMPARE(std::get<QString>(gmail.credentials().at(1).value), QString{"password123"});

    // Verify that the original timestamps were preserved.
    QCOMPARE(gmail.created_at(), QDateTime::fromString("2026-01-01T10:00:00.000Z", Qt::ISODateWithMs));

    QCOMPARE(gmail.updated_at(), QDateTime::fromString("2026-01-02T10:00:00.000Z", Qt::ISODateWithMs));

    // Verify the imported GitHub account.
    const auto& github = accounts.at(2);

    QCOMPARE(github.name(), QString{"GitHub"});
    QVERIFY(github.credentials().empty());

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_json_empty_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = R"(
        {
            "format": "accounts-manager",
            "version": 1,
            "accounts": []
        }
    )";

    // Method under test.
    const auto result = service.import_accounts_from_json(data);

    QVERIFY(result.has_value());

    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_json_invalid_data_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = R"(
        {
            "format": "accounts-manager",
            "version": 1,
            "accounts": [
                {
                    "name": "Gmail",
                    "created_at": "2026-01-01T10:00:00.000Z",
                    "updated_at": "2026-01-01T10:00:00.000Z",
                    "credentials": []
                },
                {
                    "name": "   ",
                    "created_at": "2026-01-01T10:00:00.000Z",
                    "updated_at": "2026-01-01T10:00:00.000Z",
                    "credentials": []
                }
            ]
        }
    )";

    // Method under test.
    const auto result = service.import_accounts_from_json(data);

    QVERIFY(!result.has_value());

    // Verify that the importer error was propagated.
    QVERIFY(std::holds_alternative<core::JsonImportError>(result.error()));

    QCOMPARE(std::get<core::JsonImportError>(result.error()), core::JsonImportError::InvalidAccount);

    // Verify that no new accounts were imported.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_csv_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = "name,username,email,password\r\n"
                            "Gmail,,user@example.com,password123\r\n"
                            "GitHub,,,\r\n";

    // Method under test.
    const auto result = service.import_accounts_from_csv(data);

    QVERIFY(result.has_value());

    const auto accounts = service.list_accounts();

    QCOMPARE(accounts.size(), 3);

    // Verify the imported Gmail account.
    const auto& gmail = accounts.at(1);

    QCOMPARE(gmail.name(), QString{"Gmail"});
    QCOMPARE(gmail.credentials().size(), 2);

    QCOMPARE(gmail.credentials().at(0).type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(gmail.credentials().at(0).value));

    QCOMPARE(std::get<QString>(gmail.credentials().at(0).value), QString{"user@example.com"});

    QCOMPARE(gmail.credentials().at(1).type, core::CredentialType::Password);

    QVERIFY(std::holds_alternative<QString>(gmail.credentials().at(1).value));

    QCOMPARE(std::get<QString>(gmail.credentials().at(1).value), QString{"password123"});

    // Verify the imported GitHub account.
    const auto& github = accounts.at(2);

    QCOMPARE(github.name(), QString{"GitHub"});
    QVERIFY(github.credentials().empty());

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_csv_empty_success_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = "name,username,email,password\r\n";

    // Method under test.
    const auto result = service.import_accounts_from_csv(data);

    QVERIFY(result.has_value());

    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_csv_invalid_data_fails_test() {
    data::InMemoryAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = "name,username,email,password\r\n"
                            "Gmail,,user@example.com,password123\r\n"
                            "GitHub,username\r\n";

    // Method under test.
    const auto result = service.import_accounts_from_csv(data);

    QVERIFY(!result.has_value());

    // Verify that the importer error was propagated.
    QVERIFY(std::holds_alternative<core::CsvImportError>(result.error()));

    QCOMPARE(std::get<core::CsvImportError>(result.error()), core::CsvImportError::InvalidRecord);

    // Verify that no new accounts were imported.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_json_storage_failure_test() {
    FailingAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = R"(
        {
            "format": "accounts-manager",
            "version": 1,
            "accounts": [
                {
                    "name": "Gmail",
                    "created_at": "2026-01-01T10:00:00.000Z",
                    "updated_at": "2026-01-01T10:00:00.000Z",
                    "credentials": []
                }
            ]
        }
    )";

    // Method under test.
    const auto result = service.import_accounts_from_json(data);

    QVERIFY(!result.has_value());

    // Verify that persistence was attempted.
    QCOMPARE(repository.add_many_calls(), 1);

    // Verify that the repository error was propagated.
    QVERIFY(std::holds_alternative<core::CreateAccountError>(result.error()));

    QCOMPARE(std::get<core::CreateAccountError>(result.error()), core::CreateAccountError::StorageFailure);

    // Verify that no new accounts were imported.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
}

void AccountServiceTest::import_accounts_from_csv_storage_failure_test() {
    FailingAccountRepository repository{};
    core::AccountService service{repository};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(outlook).has_value());

    const QByteArray data = "name,username,email,password\r\n"
                            "Gmail,,user@example.com,password123\r\n";

    // Method under test.
    const auto result = service.import_accounts_from_csv(data);

    QVERIFY(!result.has_value());

    // Verify that persistence was attempted.
    QCOMPARE(repository.add_many_calls(), 1);

    // Verify that the repository error was propagated.
    QVERIFY(std::holds_alternative<core::CreateAccountError>(result.error()));

    QCOMPARE(std::get<core::CreateAccountError>(result.error()), core::CreateAccountError::StorageFailure);

    // Verify that no new accounts were imported.
    QCOMPARE(service.list_accounts().size(), 1);

    // Verify that the existing account remains unchanged.
    const auto existing_account = service.find_account_by_id(outlook.id());

    QVERIFY(existing_account.has_value());
    QCOMPARE(*existing_account, outlook);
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

QTEST_MAIN(AccountServiceTest)

#include "account_service_test.moc"
