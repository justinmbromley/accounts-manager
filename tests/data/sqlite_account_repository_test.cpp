#include "Account.h"
#include "AccountErrors.h"
#include "Credential.h"
#include "CredentialType.h"
#include "Database.h"
#include "SqliteAccountRepository.h"
#include "ids/EntityIds.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtSql/qsqlquery.h>
#include <QtTest/QtTest>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

/**
 * Constructs a credential with a predictable identifier.
 *
 * Allows ordering tests to distinguish credential position
 * from UUID ordering.
 */

const QString TEST_MASTER_PASSWORD = QStringLiteral("test-master-password");

core::Credential credential_with_id(core::CredentialType type, core::CredentialValue value, const QString& id) {
    core::Credential credential{type, std::move(value)};

    credential.id = core::CredentialId{QUuid::fromString(id)};

    return credential;
}

/**
 * Returns credentials whose insertion order deliberately
 * differs from their UUID ordering.
 */
std::vector<core::Credential> ordered_test_credentials() {
    return {credential_with_id(core::CredentialType::Email, QString{"user@example.com"},
                               "00000000-0000-0000-0000-000000000003"),
            credential_with_id(core::CredentialType::Password, QString{"examplePassword"},
                               "00000000-0000-0000-0000-000000000001"),
            credential_with_id(core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"},
                               "00000000-0000-0000-0000-000000000002")};
}

} // namespace

class SqliteAccountRepositoryTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // CREATE
    void add_account_success_test();
    void add_account_duplicate_id_fails_test();
    void add_account_duplicate_name_success_test();
    void add_account_rollback_test();

    // BULK CREATION
    void add_many_success_test();
    void add_many_empty_success_test();
    void add_many_existing_id_fails_test();
    void add_many_duplicate_id_fails_test();
    void add_many_duplicate_name_success_test();
    void add_many_rollback_test();

    // RETRIEVE
    void find_account_by_id_success_test();
    void find_account_by_id_not_found_test();
    void find_account_by_id_with_credentials_test();

    void find_accounts_by_name_success_test();
    void find_accounts_by_name_no_matches_test();

    void find_accounts_by_name_prefers_first_email_test();
    void find_accounts_by_name_prefers_first_username_test();

    void find_accounts_by_name_duplicate_names_test();
    void find_accounts_by_name_prefers_email_test();
    void find_accounts_by_name_username_fallback_test();
    void find_accounts_by_name_no_identifier_test();
    void find_accounts_by_name_empty_query_test();
    void find_accounts_by_name_literal_query_test();

    void find_account_invalid_secret_qa_json_test();
    void find_account_invalid_secret_qa_fields_test();

    void list_accounts_success_test();
    void list_accounts_empty_test();
    void list_accounts_with_credentials_test();

    // UPDATE
    void update_account_success_test();
    void update_account_not_found_test();
    void update_account_rollback_test();
    void update_account_existing_credentials_test();
    void update_account_reorders_credentials_test();

    // REMOVE
    void remove_account_success_test();
    void remove_account_not_found_test();

    // Persistence
    void account_persistence_test();

private:
    void insert_account(const core::Account& account);
    core::Account retrieve_account(const core::AccountId& id);
    std::vector<core::Credential> retrieve_credentials(const core::AccountId& account_id);
    bool does_account_exist(const core::AccountId& id);

    QString connection_name_;
    QSqlDatabase db_;
};

// Database boilerplate
void SqliteAccountRepositoryTest::init() {
    db_ = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db_));
}

void SqliteAccountRepositoryTest::cleanup() {
    const auto name = db_.connectionName();

    db_.close();
    db_ = QSqlDatabase{};

    QSqlDatabase::removeDatabase(name);
}

// Helpers
void SqliteAccountRepositoryTest::insert_account(const core::Account& account) {
    QSqlQuery query(db_);

    QVERIFY2(query.prepare(R"(
        INSERT INTO accounts (
            id,
            name,
            created_at,
            updated_at
        )
        VALUES (
            :id,
            :name,
            :created_at,
            :updated_at
        )
    )"),
             qPrintable(query.lastError().text()));

    query.bindValue(":id", account.id().value.toString());
    query.bindValue(":name", account.name());
    query.bindValue(":created_at", account.created_at().toString(Qt::ISODateWithMs));
    query.bindValue(":updated_at", account.updated_at().toString(Qt::ISODateWithMs));

    QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
}

core::Account SqliteAccountRepositoryTest::retrieve_account(const core::AccountId& id) {
    QSqlQuery query(db_);

    query.prepare(R"(
        SELECT id, name, created_at, updated_at
        FROM accounts
        WHERE id = :id)");

    query.bindValue(":id", id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error("Failed to retrieve account: " + query.lastError().text().toStdString());
    }

    if (!query.next()) {
        throw std::runtime_error("Expected account to exist");
    }
    const auto account = core::Account::restore(
        core::AccountId{QUuid::fromString(query.value("id").toString())}, query.value("name").toString(), {},
        QDateTime::fromString(query.value("created_at").toString(), Qt::ISODate),
        QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODate));

    if (query.next()) {
        throw std::runtime_error("Multiple accounts found for same ID");
    }

    return account;
}

std::vector<core::Credential> SqliteAccountRepositoryTest::retrieve_credentials(const core::AccountId& account_id) {
    QSqlQuery query(db_);

    // Prepare the query for retrieving credentials in their stored order.
    if (!query.prepare(R"(
        SELECT id, type, value
        FROM credentials
        WHERE account_id = :account_id
        ORDER BY position
    )")) {
        throw std::runtime_error("Failed to prepare credential retrieval query: " +
                                 query.lastError().text().toStdString());
    }

    query.bindValue(":account_id", account_id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error("Failed to retrieve account: " + query.lastError().text().toStdString());
    }

    std::vector<core::Credential> credentials;

    while (query.next()) {
        core::Credential credential;

        credential.id = core::CredentialId{QUuid::fromString(query.value("id").toString())};

        credential.type = core::credential_type_from_string(query.value("type").toString());

        const auto value = query.value("value").toString();

        if (credential.type == core::CredentialType::SecretQA) {
            const auto document = QJsonDocument::fromJson(value.toUtf8());
            const auto object = document.object();

            credential.value = core::SecretQA{object.value("question").toString(), object.value("answer").toString()};
        } else {
            credential.value = value;
        }

        credentials.push_back(std::move(credential));
    }

    return credentials;
}

bool SqliteAccountRepositoryTest::does_account_exist(const core::AccountId& id) {
    QSqlQuery query(db_);

    query.prepare(R"(
        SELECT 1
        FROM accounts
        WHERE id = :id
    )");

    query.bindValue(":id", id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error("Failed to retrieve account: " + query.lastError().text().toStdString());
    }

    return query.next();
}

//----Tests----
// CREATE
void SqliteAccountRepositoryTest::add_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "examplePassword"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your favourite colour?", "Blue"}},
    };

    const core::Account gmail{"Gmail", credentials};

    // Method under test
    const auto result = repository.add(gmail);

    QVERIFY(result.has_value());

    // Check account was persisted
    const auto persisted_account = retrieve_account(gmail.id());

    QCOMPARE(persisted_account.id(), gmail.id());
    QCOMPARE(persisted_account.name(), gmail.name());
    QCOMPARE(persisted_account.created_at(), gmail.created_at());
    QCOMPARE(persisted_account.updated_at(), gmail.updated_at());

    // Check credentials were persisted
    const auto persisted_credentials = retrieve_credentials(gmail.id());

    QCOMPARE(persisted_credentials, gmail.credentials());
}

void SqliteAccountRepositoryTest::add_account_duplicate_id_fails_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail"};

    const auto result = repository.add(gmail);

    QVERIFY(result.has_value());

    // Attempt duplicate insert
    const auto result_duplicate = repository.add(gmail);

    QVERIFY(!result_duplicate.has_value());
    QCOMPARE(result_duplicate.error(), core::CreateAccountError::AlreadyExists);

    // Original account should still exist unchanged
    const auto persisted_account = retrieve_account(gmail.id());

    QCOMPARE(persisted_account, gmail);
    QVERIFY(retrieve_credentials(gmail.id()).empty());
}

void SqliteAccountRepositoryTest::add_account_duplicate_name_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account first{"Gmail"};
    const core::Account second{"Gmail"};

    // Verify that the accounts have different IDs.
    QVERIFY(first.id() != second.id());

    // Methods under test
    const auto first_result = repository.add(first);
    const auto second_result = repository.add(second);

    QVERIFY(first_result.has_value());
    QVERIFY(second_result.has_value());

    // Verify that both accounts were persisted independently.
    QCOMPARE(retrieve_account(first.id()), first);
    QCOMPARE(retrieve_account(second.id()), second);
}

void SqliteAccountRepositoryTest::add_account_rollback_test() {
    data::SqliteAccountRepository repository{db_};

    // Force insertion of a specific credential to fail.
    QSqlQuery query(db_);

    QVERIFY2(query.exec(R"(
        CREATE TRIGGER fail_credential_insert
        BEFORE INSERT ON credentials
        WHEN NEW.value = 'force-rollback'
        BEGIN
            SELECT RAISE(ABORT, 'Forced credential insertion failure');
        END
    )"),
             qPrintable(query.lastError().text()));

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "force-rollback"},
    };

    const core::Account gmail{"Gmail", credentials};

    // Method under test.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, static_cast<void>(repository.add(gmail)));

    // Verify that the account and its credentials were rolled back.
    QVERIFY(!does_account_exist(gmail.id()));
    QVERIFY(retrieve_credentials(gmail.id()).empty());

    // Verify that subsequent transactions can still succeed.
    const core::Account github{"Github"};

    QVERIFY(repository.add(github).has_value());
    QCOMPARE(retrieve_account(github.id()), github);
}

// BULK CREATE
void SqliteAccountRepositoryTest::add_many_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account existing{"Outlook"};

    insert_account(existing);

    const std::vector<core::Account> accounts{
        core::Account{"Gmail", ordered_test_credentials()},
        core::Account{"GitHub", {core::Credential{core::CredentialType::Username, "github_user"}}},
        core::Account{"Discord"}};

    // Method under test.
    const auto result = repository.add_many(accounts);

    QVERIFY(result.has_value());

    QCOMPARE(repository.list().size(), 4);

    QCOMPARE(retrieve_account(existing.id()), existing);

    // Verify every account and its associated credentials.
    for (const auto& account : accounts) {
        const auto persisted_account = retrieve_account(account.id());

        QCOMPARE(persisted_account.id(), account.id());
        QCOMPARE(persisted_account.name(), account.name());
        QCOMPARE(persisted_account.created_at(), account.created_at());
        QCOMPARE(persisted_account.updated_at(), account.updated_at());

        QCOMPARE(retrieve_credentials(account.id()), account.credentials());
    }
}

void SqliteAccountRepositoryTest::add_many_existing_id_fails_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account existing{"Gmail"};

    const core::Account github{"GitHub", {core::Credential{core::CredentialType::Password, "examplePassword"}}};

    insert_account(existing);

    const std::vector<core::Account> accounts{github, existing};

    // Method under test.
    const auto result = repository.add_many(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::AlreadyExists);

    // Verify that the entire batch was rolled back.
    QVERIFY(!does_account_exist(github.id()));
    QVERIFY(retrieve_credentials(github.id()).empty());

    QCOMPARE(retrieve_account(existing.id()), existing);
    QCOMPARE(repository.list().size(), 1);

    // Verify that subsequent transactions can succeed.
    QVERIFY(repository.add(github).has_value());
}

void SqliteAccountRepositoryTest::add_many_rollback_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account existing{"Outlook", {core::Credential{core::CredentialType::Email, "existing@example.com"}}};

    QVERIFY(repository.add(existing).has_value());

    // Force insertion of a specific credential to fail.
    QSqlQuery query(db_);

    QVERIFY2(query.exec(R"(
        CREATE TRIGGER fail_credential_insert
        BEFORE INSERT ON credentials
        WHEN NEW.value = 'force-rollback'
        BEGIN
            SELECT RAISE(
                ABORT,
                'Forced credential insertion failure'
            );
        END
    )"),
             qPrintable(query.lastError().text()));

    const core::Account gmail{"Gmail", {core::Credential{core::CredentialType::Email, "user@example.com"}}};

    const core::Account github{"GitHub",
                               {core::Credential{core::CredentialType::Username, "github_user"},
                                core::Credential{core::CredentialType::Password, "force-rollback"}}};

    const std::vector<core::Account> accounts{gmail, github};

    // Method under test.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, static_cast<void>(repository.add_many(accounts)));

    // Verify that neither account was persisted.
    QVERIFY(!does_account_exist(gmail.id()));
    QVERIFY(!does_account_exist(github.id()));

    // Verify that all associated credentials were rolled back.
    QVERIFY(retrieve_credentials(gmail.id()).empty());
    QVERIFY(retrieve_credentials(github.id()).empty());

    // Verify that the existing account remains unchanged.
    QCOMPARE(repository.list().size(), 1);

    QCOMPARE(retrieve_account(existing.id()).name(), existing.name());

    QCOMPARE(retrieve_credentials(existing.id()), existing.credentials());

    // Verify that the connection remains usable.
    QVERIFY(repository.add(gmail).has_value());
}

void SqliteAccountRepositoryTest::add_many_empty_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account existing{"Gmail"};

    insert_account(existing);

    const std::vector<core::Account> accounts;

    // Method under test.
    const auto result = repository.add_many(accounts);

    QVERIFY(result.has_value());

    // Verify that the existing account remains unchanged.
    QCOMPARE(repository.list().size(), 1);
    QCOMPARE(retrieve_account(existing.id()), existing);
}

void SqliteAccountRepositoryTest::add_many_duplicate_id_fails_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail", {core::Credential{core::CredentialType::Password, "examplePassword"}}};

    const std::vector<core::Account> accounts{gmail, gmail};

    // Method under test.
    const auto result = repository.add_many(accounts);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::CreateAccountError::AlreadyExists);

    // Verify that the entire batch was rolled back.
    QVERIFY(!does_account_exist(gmail.id()));
    QVERIFY(retrieve_credentials(gmail.id()).empty());
    QVERIFY(repository.list().empty());
}

void SqliteAccountRepositoryTest::add_many_duplicate_name_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account first{"Gmail"};
    const core::Account second{"Gmail"};

    QVERIFY(first.id() != second.id());

    const std::vector<core::Account> accounts{first, second};

    // Method under test.
    const auto result = repository.add_many(accounts);

    QVERIFY(result.has_value());

    // Verify that both accounts were persisted independently.
    QCOMPARE(repository.list().size(), 2);

    QCOMPARE(retrieve_account(first.id()), first);
    QCOMPARE(retrieve_account(second.id()), second);
}

// RETRIEVE
void SqliteAccountRepositoryTest::find_account_by_id_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail", {}};
    const core::Account github{"Github", {}};

    // Insert the accounts into the database
    insert_account(gmail);
    insert_account(github);

    // Method under test
    const auto result = repository.find_by_id(github.id());

    // Assertions
    QVERIFY(result.has_value());

    QCOMPARE(result->id(), github.id());
    QCOMPARE(result->name(), github.name());
}

void SqliteAccountRepositoryTest::find_account_by_id_not_found_test() {
    data::SqliteAccountRepository repository{db_};

    const auto result = repository.find_by_id(core::AccountId{});

    QVERIFY(!result.has_value());
}

void SqliteAccountRepositoryTest::find_account_by_id_with_credentials_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail", ordered_test_credentials()};

    QVERIFY(repository.add(gmail).has_value());

    // Method under test.
    const auto result = repository.find_by_id(gmail.id());

    QVERIFY(result.has_value());

    // Verify account fields.
    QCOMPARE(result->id(), gmail.id());
    QCOMPARE(result->name(), gmail.name());
    QCOMPARE(result->created_at(), gmail.created_at());
    QCOMPARE(result->updated_at(), gmail.updated_at());

    // Verify both credential contents and ordering.
    QCOMPARE(result->credentials(), gmail.credentials());
}

void SqliteAccountRepositoryTest::find_accounts_by_name_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gitlab{"Gitlab"};
    const core::Account github{"Github"};
    const core::Account outlook{"Outlook"};

    // Insert
    insert_account(gitlab);
    insert_account(github);
    insert_account(outlook);

    // Account
    const auto results = repository.find_accounts_by_name("it");

    QCOMPARE(results.size(), 2);

    QCOMPARE(results[0].id, github.id());
    QCOMPARE(results[0].name, github.name());

    QCOMPARE(results[1].id, gitlab.id());
    QCOMPARE(results[1].name, gitlab.name());
}

void SqliteAccountRepositoryTest::find_accounts_by_name_no_matches_test() {
    data::SqliteAccountRepository repository{db_};

    QVERIFY(repository.add(core::Account{"Gmail"}).has_value());
    QVERIFY(repository.add(core::Account{"Github"}).has_value());

    const auto results = repository.find_accounts_by_name("Outlook");

    QVERIFY(results.empty());
}

void SqliteAccountRepositoryTest::find_accounts_by_name_prefers_first_email_test() {
    data::SqliteAccountRepository repository{db_};

    const auto first_email = credential_with_id(core::CredentialType::Email, QString{"first@example.com"},
                                                "00000000-0000-0000-0000-000000000002");

    const auto second_email = credential_with_id(core::CredentialType::Email, QString{"second@example.com"},
                                                 "00000000-0000-0000-0000-000000000001");

    const core::Account gmail{"Gmail", {first_email, second_email}};

    QVERIFY(repository.add(gmail).has_value());

    // Method under test.
    const auto results = repository.find_accounts_by_name("Gmail");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, gmail.id());

    // The first email in credential order must be preferred.
    QCOMPARE(results[0].identifier, QString{"first@example.com"});
}

void SqliteAccountRepositoryTest::find_accounts_by_name_prefers_first_username_test() {
    data::SqliteAccountRepository repository{db_};

    const auto first_username = credential_with_id(core::CredentialType::Username, QString{"first_user"},
                                                   "00000000-0000-0000-0000-000000000002");

    const auto second_username = credential_with_id(core::CredentialType::Username, QString{"second_user"},
                                                    "00000000-0000-0000-0000-000000000001");

    const core::Account github{"GitHub", {first_username, second_username}};

    QVERIFY(repository.add(github).has_value());

    // Method under test.
    const auto results = repository.find_accounts_by_name("GitHub");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, github.id());

    // The first username in credential order must be preferred.
    QCOMPARE(results[0].identifier, QString{"first_user"});
}

void SqliteAccountRepositoryTest::find_accounts_by_name_duplicate_names_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account personal{"Gmail", {core::Credential{core::CredentialType::Email, "personal@example.com"}}};

    const core::Account work{"Gmail", {core::Credential{core::CredentialType::Email, "work@example.com"}}};

    QVERIFY(repository.add(personal).has_value());
    QVERIFY(repository.add(work).has_value());

    const auto results = repository.find_accounts_by_name("Gmail");

    QCOMPARE(results.size(), 2);

    // Locate each account by its ID rather than assuming an order.
    const auto personal_result =
        std::ranges::find_if(results, [&personal](const auto& summary) { return summary.id == personal.id(); });

    const auto work_result =
        std::ranges::find_if(results, [&work](const auto& summary) { return summary.id == work.id(); });

    QVERIFY(personal_result != results.end());
    QVERIFY(work_result != results.end());

    QCOMPARE(personal_result->name, personal.name());
    QCOMPARE(personal_result->identifier, QString{"personal@example.com"});
    QCOMPARE(personal_result->updated_at, personal.updated_at());

    QCOMPARE(work_result->name, work.name());
    QCOMPARE(work_result->identifier, QString{"work@example.com"});
    QCOMPARE(work_result->updated_at, work.updated_at());
}

void SqliteAccountRepositoryTest::find_accounts_by_name_prefers_email_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account github{"GitHub",
                               {
                                   core::Credential{core::CredentialType::Username, "github_user"},
                                   core::Credential{core::CredentialType::Email, "user@example.com"},
                               }};

    QVERIFY(repository.add(github).has_value());

    const auto results = repository.find_accounts_by_name("GitHub");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, github.id());
    QCOMPARE(results[0].identifier, QString{"user@example.com"});
}

void SqliteAccountRepositoryTest::find_accounts_by_name_username_fallback_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account github{"GitHub",
                               {
                                   core::Credential{core::CredentialType::Username, "github_user"},
                                   core::Credential{core::CredentialType::Password, "examplePassword"},
                               }};

    QVERIFY(repository.add(github).has_value());

    const auto results = repository.find_accounts_by_name("GitHub");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].identifier, QString{"github_user"});
}

void SqliteAccountRepositoryTest::find_accounts_by_name_no_identifier_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account account{
        "Gmail",
        {
            core::Credential{core::CredentialType::Password, "examplePassword"},
            core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}},
        }};

    QVERIFY(repository.add(account).has_value());

    const auto results = repository.find_accounts_by_name("Gmail");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, account.id());
    QVERIFY(results[0].identifier.isEmpty());
    QCOMPARE(results[0].updated_at, account.updated_at());
}

void SqliteAccountRepositoryTest::find_accounts_by_name_empty_query_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};
    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(gmail).has_value());
    QVERIFY(repository.add(github).has_value());
    QVERIFY(repository.add(outlook).has_value());

    const auto results = repository.find_accounts_by_name("");

    QCOMPARE(results.size(), 3);
}

void SqliteAccountRepositoryTest::find_accounts_by_name_literal_query_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account first{"100% Account"};
    const core::Account second{"Gmail"};

    QVERIFY(repository.add(first).has_value());
    QVERIFY(repository.add(second).has_value());

    const auto results = repository.find_accounts_by_name("%");

    QCOMPARE(results.size(), 1);
    QCOMPARE(results[0].id, first.id());
}

void SqliteAccountRepositoryTest::find_account_invalid_secret_qa_json_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{
        "Gmail", {core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}}};

    QVERIFY(repository.add(gmail).has_value());

    // Deliberately corrupt the stored credential.
    QSqlQuery query(db_);

    QVERIFY2(query.prepare(R"(
        UPDATE credentials
        SET value = :value
        WHERE account_id = :account_id
    )"),
             qPrintable(query.lastError().text()));

    query.bindValue(":account_id", gmail.id().value.toString());

    // Define the invalid values
    const std::vector<QString> invalid_values{"not valid JSON", "[]"};

    // Replace the stored credential
    for (const auto& value : invalid_values) {
        query.bindValue(":value", value);

        QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        QCOMPARE(query.numRowsAffected(), 1);

        // Method under test.
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, static_cast<void>(repository.find_by_id(gmail.id())));
    }
}

void SqliteAccountRepositoryTest::find_account_invalid_secret_qa_fields_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{
        "Gmail", {core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}}};

    QVERIFY(repository.add(gmail).has_value());

    // Replace the stored credential with invalid JSON objects.
    QSqlQuery query(db_);

    QVERIFY2(query.prepare(R"(
        UPDATE credentials
        SET value = :value
        WHERE account_id = :account_id
    )"),
             qPrintable(query.lastError().text()));

    query.bindValue(":account_id", gmail.id().value.toString());

    const std::vector<QString> invalid_values{R"({})", R"({"question": "Favourite colour?"})", R"({"answer": "Blue"})",
                                              R"({"question": 123, "answer": "Blue"})",
                                              R"({"question": "Favourite colour?", "answer": 123})"};

    for (const auto& value : invalid_values) {
        query.bindValue(":value", value);

        QVERIFY2(query.exec(), qPrintable(query.lastError().text()));
        QCOMPARE(query.numRowsAffected(), 1);

        // Method under test.
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, static_cast<void>(repository.find_by_id(gmail.id())));
    }
}

void SqliteAccountRepositoryTest::list_accounts_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gitlab{"Gitlab"};
    const core::Account github{"Github"};
    const core::Account outlook{"Outlook"};

    // Insert
    insert_account(gitlab);
    insert_account(github);
    insert_account(outlook);

    // Account
    const auto results = repository.list();

    // Compare size and order
    QCOMPARE(results.size(), 3);

    QCOMPARE(results[0].id(), github.id());
    QCOMPARE(results[0].name(), github.name());

    QCOMPARE(results[1].id(), gitlab.id());
    QCOMPARE(results[1].name(), gitlab.name());

    QCOMPARE(results[2].id(), outlook.id());
    QCOMPARE(results[2].name(), outlook.name());
}

void SqliteAccountRepositoryTest::list_accounts_empty_test() {
    data::SqliteAccountRepository repository{db_};

    const auto accounts = repository.list();

    QVERIFY(accounts.empty());
}

void SqliteAccountRepositoryTest::list_accounts_with_credentials_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account github{"Github",
                               {core::Credential{core::CredentialType::Email, "user@example.com"},
                                core::Credential{core::CredentialType::Password, "password123"}}};

    const core::Account gitlab{
        "Gitlab", {core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}}};

    const core::Account outlook{"Outlook"};

    QVERIFY(repository.add(github).has_value());
    QVERIFY(repository.add(gitlab).has_value());
    QVERIFY(repository.add(outlook).has_value());

    // Method under test.
    const auto results = repository.list();

    QCOMPARE(results.size(), 3);

    QCOMPARE(results[0].id(), github.id());
    QCOMPARE(results[1].id(), gitlab.id());
    QCOMPARE(results[2].id(), outlook.id());

    QCOMPARE(results[0].credentials(), github.credentials());
    QCOMPARE(results[1].credentials(), gitlab.credentials());

    QVERIFY(results[2].credentials().empty());
}

void SqliteAccountRepositoryTest::update_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    core::Account gmail{"Gmail"};

    insert_account(gmail);
    QVERIFY(does_account_exist(gmail.id()));

    const QString new_name = "Personal Gmail";

    const std::vector<core::Credential> new_credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "examplePassword"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your favourite colour?", "Blue"}},
    };

    // Modify the account.
    gmail.update_details(new_name, new_credentials);

    // Method under test.
    const auto result = repository.update(gmail);

    QVERIFY(result.has_value());

    // Verify that the account changes were persisted.
    const auto persisted_account = retrieve_account(gmail.id());

    QCOMPARE(persisted_account.id(), gmail.id());
    QCOMPARE(persisted_account.name(), new_name);
    QCOMPARE(persisted_account.created_at(), gmail.created_at());
    QCOMPARE(persisted_account.updated_at(), gmail.updated_at());

    // Verify that all credentials were persisted.
    const auto persisted_credentials = retrieve_credentials(gmail.id());

    QCOMPARE(persisted_credentials, new_credentials);
}

void SqliteAccountRepositoryTest::update_account_not_found_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account account{"Gmail"};

    QVERIFY(!does_account_exist(account.id()));

    const auto result = repository.update(account);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::UpdateAccountError::NotFound);

    QVERIFY(!does_account_exist(account.id()));
}

void SqliteAccountRepositoryTest::update_account_rollback_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account original{"Gmail", {core::Credential{core::CredentialType::Email, "user@example.com"}}};

    QVERIFY(repository.add(original).has_value());

    QSqlQuery query(db_);

    QVERIFY2(query.exec(R"(
        CREATE TRIGGER fail_credential_insert
        BEFORE INSERT ON credentials
        WHEN NEW.value = 'force-rollback'
        BEGIN
            SELECT RAISE(ABORT, 'Forced credential insertion failure');
        END
    )"),
             qPrintable(query.lastError().text()));

    auto modified = original;

    // Preserve the existing credentials and introduce a failing credential.
    auto new_credentials = original.credentials();

    new_credentials.emplace_back(core::CredentialType::Password, "force-rollback");

    modified.update_details("Personal Gmail", std::move(new_credentials));

    // Method under test.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, static_cast<void>(repository.update(modified)));

    // Verify that the original account remains unchanged.
    const auto persisted_account = retrieve_account(original.id());

    QCOMPARE(persisted_account.name(), original.name());
    QCOMPARE(persisted_account.created_at(), original.created_at());
    QCOMPARE(persisted_account.updated_at(), original.updated_at());

    QCOMPARE(retrieve_credentials(original.id()), original.credentials());
}

void SqliteAccountRepositoryTest::update_account_existing_credentials_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account original{"Gmail", {core::Credential{core::CredentialType::Password, "oldPassword"}}};

    QVERIFY(repository.add(original).has_value());

    const std::vector<core::Credential> new_credentials{
        core::Credential{core::CredentialType::Password, "newPassword"},
        core::Credential{core::CredentialType::Email, "user@example.com"}};

    const auto modified = core::Account::restore(original.id(), original.name(), new_credentials, original.created_at(),
                                                 original.updated_at().addMSecs(1));

    // Method under test.
    const auto result = repository.update(modified);

    QVERIFY(result.has_value());

    // Verify that the existing credentials were replaced.
    const auto persisted_credentials = retrieve_credentials(original.id());

    QCOMPARE(persisted_credentials, new_credentials);
}

void SqliteAccountRepositoryTest::update_account_reorders_credentials_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account original{"Gmail", ordered_test_credentials()};

    QVERIFY(repository.add(original).has_value());

    // Copy the original credentials.
    auto reordered_credentials = original.credentials();

    // Reverse their order without changing their identities or values.
    std::ranges::reverse(reordered_credentials);

    // Reconstruct the account with the new credential order.
    const auto modified = core::Account::restore(original.id(), original.name(), reordered_credentials,
                                                 original.created_at(), original.updated_at().addMSecs(1));

    // Method under test.
    const auto result = repository.update(modified);

    QVERIFY(result.has_value());

    // Verify that the new order was persisted.
    QCOMPARE(retrieve_credentials(original.id()), reordered_credentials);

    // Verify that normal account retrieval preserves the new order.
    const auto retrieved_account = repository.find_by_id(original.id());

    QVERIFY(retrieved_account.has_value());

    QCOMPARE(retrieved_account->credentials(), reordered_credentials);
}

void SqliteAccountRepositoryTest::remove_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail",
                              {core::Credential{core::CredentialType::Email, "user@example.com"},
                               core::Credential{core::CredentialType::Password, "examplePassword"}}};

    QVERIFY(repository.add(gmail).has_value());
    QVERIFY(does_account_exist(gmail.id()));
    QCOMPARE(retrieve_credentials(gmail.id()).size(), 2);

    // Method under test.
    const auto result = repository.remove(gmail.id());

    QVERIFY(result.has_value());
    QVERIFY(!does_account_exist(gmail.id()));

    // Verify cascading deletion.
    QVERIFY(retrieve_credentials(gmail.id()).empty());
}

void SqliteAccountRepositoryTest::remove_account_not_found_test() {
    data::SqliteAccountRepository repository{db_};

    const core::AccountId id{};

    QVERIFY(!does_account_exist(id));

    const auto result = repository.remove(id);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::DeleteAccountError::NotFound);
}

void SqliteAccountRepositoryTest::account_persistence_test() {
    QTemporaryDir temp_dir;

    QVERIFY(temp_dir.isValid());

    const auto path = temp_dir.filePath("accounts.sqlite");

    // Helper to close and remove the current database connection.
    const auto close_connection = [this]() {
        const auto name = db_.connectionName();

        db_.close();
        db_ = QSqlDatabase{};

        QSqlDatabase::removeDatabase(name);
    };

    // Close the in-memory database created by init().
    close_connection();

    // Ensure the file is closed before the temporary directory
    // is destroyed, even if an assertion fails.
    const auto guard = qScopeGuard([this]() { db_.close(); });

    const core::Account gmail{
        "Gmail",
        {core::Credential{core::CredentialType::Email, "user@example.com"},
         core::Credential{core::CredentialType::Password, "examplePassword"},
         core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}}};

    // Open the file-based database.
    db_ = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db_));

    {
        data::SqliteAccountRepository repository{db_};

        // Persist the account and its credentials.
        QVERIFY(repository.add(gmail).has_value());
    }

    // Completely close and remove the original connection.
    close_connection();

    // Reopen the same database file.
    db_ = data::open_database(path, TEST_MASTER_PASSWORD);

    {
        data::SqliteAccountRepository repository{db_};

        // Method under test.
        const auto result = repository.find_by_id(gmail.id());

        QVERIFY(result.has_value());

        // Verify that the account survived reopening.
        QCOMPARE(result->id(), gmail.id());
        QCOMPARE(result->name(), gmail.name());
        QCOMPARE(result->created_at(), gmail.created_at());
        QCOMPARE(result->updated_at(), gmail.updated_at());

        // Verify that all credentials survived reopening.
        QCOMPARE(result->credentials(), gmail.credentials());
    }
}

QTEST_MAIN(SqliteAccountRepositoryTest)

#include "sqlite_account_repository_test.moc"
