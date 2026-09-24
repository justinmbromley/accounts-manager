#include "Account.h"
#include "Credential.h"
#include "CredentialType.h"
#include "SqliteAccountRepository.h"
#include "ids/EntityIds.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest/QtTest>
#include <qsqlquery.h>
#include <qtestcase.h>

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

    QString connection_name_;
    QSqlDatabase db_;
};

// Database boilerplate
void SqliteAccountRepositoryTest::init() {
    connection_name_ = QTest::currentTestFunction();

    db_ = QSqlDatabase::addDatabase("QSQLITE", connection_name_);
    db_.setDatabaseName(":memory:");

    QVERIFY(db_.open());

    QSqlQuery query(db_);

    QVERIFY(query.exec(R"(
        CREATE TABLE accounts (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        )
    )"));

    QVERIFY(query.exec(R"(
        CREATE TABLE credentials (
            id TEXT PRIMARY KEY,
            account_id TEXT NOT NULL,
            type INTEGER NOT NULL,
            value TEXT NOT NULL,

        FOREIGN KEY (account_id)
            REFERENCES accounts(id)
            ON DELETE CASCADE
    )"));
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

    QVERIFY(query.exec());
}

// Tests
void SqliteAccountRepositoryTest::add_account_success_test() {
    data::SqliteAccountRepository repository{db_};

    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "jfitzgerald1998@gmail.com"},
        core::Credential{core::CredentialType::Password, "theSWAGLord()!!"},
    };

    // Creating account
    const core::Account account{name, credentials};

    const auto result = repository.add(account);

    QVERIFY(result.has_value());

    // Account query
    QSqlQuery account_query(db_);

    account_query.prepare(R"(
        SELECT id, name, created_at, updated_at
        FROM accounts
        WHERE id = :id
    )");

    account_query.bindValue(":id", account.id().value.toString());

    QVERIFY(account_query.exec());
    QVERIFY(account_query.next());

    QCOMPARE(QUuid::fromString(account_query.value("id").toString()), account.id());
    QCOMPARE(account_query.value("name").toString(), account.name());
    QVERIFY(account_query.value("created_at").isValid());
    QVERIFY(account_query.value("updated_at").isValid());

    QVERIFY(!account_query.next());

    // Credentials
    QSqlQuery credential_query(db_);

    credential_query.prepare(R"(
        SELECT type, details
        FROM credentials
        WHERE account_id = :account_id
        ORDER BY id
    )");

    credential_query.bindValue(":account_id", account.id().value.toString());

    QVERIFY(credential_query.exec());
    QVERIFY(credential_query.next());

    QCOMPARE(credential_query.value("type").toString(), QString::number(static_cast<int>(core::CredentialType::Email)));
    QCOMPARE(credential_query.value("details").toString(), QString("example@gmail.com"));

    QVERIFY(credential_query.next());

    QCOMPARE(credential_query.value("type").toString(),
             QString::number(static_cast<int>(core::CredentialType::Password)));
    QCOMPARE(credential_query.value("details").toString(), QString("password123"));

    QVERIFY(!credential_query.next());
}

void SqliteAccountRepositoryTest::add_account_duplicate_id_fails_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account account{"Gmail"};

    const auto result = repository.add(account);

    QVERIFY(result.has_value());

    const auto result_2 = repository.add(account);

    QVERIFY(!result_2.has_value());
    QCOMPARE(result_2.error(), core::CreateAccountError::AlreadyExists);

    // Check if one instance of the account is in the database
    QSqlQuery query(db_);

    query.prepare(R"(
        SELECT COUNT(*)
        FROM accounts
        WHERE id = :id
    )");

    query.bindValue(":id", account.id().value.toString());

    QVERIFY(query.exec());
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toInt(), 1);

    QVERIFY(!query.next());
}

void SqliteAccountRepositoryTest::find_account_by_id_success_test() {
    data::SqliteAccountRepository repository{db_};

    const core::Account gmail{"Gmail", {}};
    const core::Account github{"Github", {}};

    const auto found_account = repository.find_by_id(github.id());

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

    const auto result = repository.find_by_id(core::AccountId::AccountId());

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

    const core::Credential email{core::CredentialType::Email, "fitzgerald1998@gmail.com"};
    const core::Credential password{core::CredentialType::Password, "theSWAGLord()!!"};

    gmail.update_name("Personal Gmail");
    gmail.add_credential(email);
    gmail.add_credential(password);

    const auto result = repository.update(gmail);

    QVERIFY(result.has_value());

    const auto found_account = repository.find_by_id(gmail.id());
}

QTEST_MAIN(SqliteAccountRepositoryTest)

#include "sqlite_account_repository_test.moc"
