#include "Account.h"
#include "AccountErrors.h"
#include "Credential.h"
#include "CredentialType.h"
#include "SqliteAccountRepository.h"
#include "ids/EntityIds.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtSql/qsqlquery.h>
#include <QtTest/QtTest>
#include <qsqlquery.h>
#include <qtest.h>
#include <qtestcase.h>
#include <quuid.h>
#include <stdexcept>

class SqliteAccountRepositoryTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void add_account_success_test();
    void add_account_duplicate_id_fails_test();

    void find_account_by_id_success_test();
    void find_account_by_id_not_found_test();

    void find_accounts_by_name_success_test();
    void find_accounts_by_name_no_matches_test();

    void list_accounts_success_test();
    void list_accounts_empty_test();

    void update_account_success_test();
    void update_account_not_found_test();

    void remove_account_success_test();
    void remove_account_not_found_test();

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
    connection_name_ = QTest::currentTestFunction();

    db_ = QSqlDatabase::addDatabase("QSQLITE", connection_name_);
    db_.setDatabaseName(":memory:");

    QVERIFY2(db_.open(), qPrintable(db_.lastError().text()));

    QSqlQuery query(db_);

    // Enable foreign key constraints
    QVERIFY2(query.exec("PRAGMA foreign_keys = ON"), qPrintable(query.lastError().text()));

    // Create accounts table
    QVERIFY2(query.exec(R"(
        CREATE TABLE accounts (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        )
    )"),
             qPrintable(query.lastError().text()));

    // Create credentials table
    QVERIFY2(query.exec(R"(
        CREATE TABLE credentials (
            id TEXT PRIMARY KEY,
            account_id TEXT NOT NULL,
            type INTEGER NOT NULL,
            value TEXT NOT NULL,

        FOREIGN KEY (account_id)
            REFERENCES accounts(id)
            ON DELETE CASCADE
        )
    )"),
             qPrintable(query.lastError().text()));
}

void SqliteAccountRepositoryTest::cleanup() {
    const auto name = connection_name_;

    db_.close();
    db_ = QSqlDatabase{};

    QSqlDatabase::removeDatabase(name);
}

// Helpers
void SqliteAccountRepositoryTest::insert_account(const core::Account& account) {
    QSqlQuery query(db_);

    query.prepare(R"(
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
    )");

    query.bindValue(":id", account.id().value.toString());
    query.bindValue(":name", account.name());
    query.bindValue(":created_at", account.created_at().toString(Qt::ISODate));
    query.bindValue(":updated_at", account.updated_at().toString(Qt::ISODate));

    query.prepare(R"(
        INSERT INTO credentials (
            id,
            name,
            created_at,

                  )")

        QVERIFY(query.exec());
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

    query.prepare(R"(
        SELECT id, type, value
        FROM credentials
        WHERE account_id = :account_id
        ORDER BY id
    )");

    query.bindValue(":account_id", account_id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error("Failed to retrieve account: " + query.lastError().text().toStdString());
    }

    std::vector<core::Credential> credentials;

    while (query.next()) {
        core::Credential credential;

        credential.id = core::CredentialId{QUuid::fromString(query.value("id").toString())};

        credential.type = core::credential_type_from_string(query.value("type").toString());

        credential.value = query.value("value").toString();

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

// Tests
void SqliteAccountRepositoryTest::add_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "jfitzgerald1998@gmail.com"},
        core::Credential{core::CredentialType::Password, "theSWAGLord()!!"},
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

    QCOMPARE(persisted_credentials.size(), credentials.size());

    QCOMPARE(persisted_credentials[0].type, credentials[0].type);
    QCOMPARE(persisted_credentials[0].value, credentials[0].value);

    QCOMPARE(persisted_credentials[1].type, credentials[1].type);
    QCOMPARE(persisted_credentials[1].value, credentials[1].value);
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

    QCOMPARE(persisted_account.id(), gmail.id());
    QCOMPARE(persisted_account.name(), gmail.name());
    QCOMPARE(persisted_account.created_at(), gmail.created_at());
    QCOMPARE(persisted_account.updated_at(), gmail.updated_at());
}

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

void SqliteAccountRepositoryTest::update_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    core::Account gmail{"Gmail"};

    insert_account(gmail);
    QVERIFY(does_account_exist(gmail.id()));

    const core::Credential email{core::CredentialType::Email, "fitzgerald1998@gmail.com"};
    const core::Credential password{core::CredentialType::Password, "theSWAGLord()!!"};

    gmail.update_name("Personal Gmail");
    gmail.add_credential(email);
    gmail.add_credential(password);

    // Method under test
    const auto result = repository.update(gmail);

    QVERIFY(result.has_value());

    const auto persisted_account = retrieve_account(gmail.id());
    const auto persisted_credentials = retrieve_credentials(gmail.id());

    QCOMPARE(persisted_account.name(), gmail.name());
    QCOMPARE(persisted_credentials.size(), std::size_t{2});
    QCOMPARE(persisted_credentials[0], email);
    QCOMPARE(persisted_credentials[1], password);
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

void SqliteAccountRepositoryTest::remove_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail"};

    QVERIFY(repository.add(gmail).has_value());
    QVERIFY(does_account_exist(gmail.id()));

    // Method under test
    const auto result = repository.remove(gmail.id());

    QVERIFY(result.has_value());
    QVERIFY(!does_account_exist(gmail.id()));
}

void SqliteAccountRepositoryTest::remove_account_not_found_test() {
    data::SqliteAccountRepository repository{db_};

    const core::AccountId id{};

    QVERIFY(!does_account_exist(id));

    const auto result = repository.remove(id);

    QVERIFY(!result.has_value());
    QCOMPARE(result.error(), core::DeleteAccountError::NotFound);
}

QTEST_MAIN(SqliteAccountRepositoryTest)

#include "sqlite_account_repository_test.moc"
