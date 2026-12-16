#include "Database.h"

#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include <stdexcept>

class DatabaseTest : public QObject {
    Q_OBJECT

private slots:
    void cleanup();

    void open_database_working_test();
    void open_database_file_test();
    void open_database_fail_test();
    void foreign_keys_enabled_test();
    void foreign_key_constraint_test();

    void initialise_schema_test();
    void initialise_schema_closed_database_test();
    void initialise_schema_idempotent_test();
    void initialise_schema_primary_key_test();
    void initialise_schema_not_null_test();
    void initialise_schema_foreign_key_test();
    void initialise_schema_cascade_test();
    void initialise_schema_index_test();
    void initialise_schema_rollback_test();

    void initialise_schema_transaction_fail_test();
    void initialise_schema_accounts_creation_fail_test();
    void initialise_schema_credentials_creation_fail_test();

    void initialise_schema_credential_position_negative_test();
    void initialise_schema_credential_position_unique_test();
    void initialise_schema_credential_position_per_account_test();
};

// Runs after each test, once the test's local
// QSqlDatabase/QSqlQuery objects are gone.
void DatabaseTest::cleanup() {
    if (QSqlDatabase::contains(QSqlDatabase::defaultConnection)) {
        QSqlDatabase::removeDatabase(QSqlDatabase::defaultConnection);
    }
}

void DatabaseTest::initialise_schema_test() {
    auto db = data::open_database(":memory:");

    QVERIFY(data::initialise_schema(db));

    // Verify both tables exist.
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));

    // Verify expected columns.
    QSqlQuery query(db);

    QVERIFY(query.exec("PRAGMA table_info(accounts)"));

    QStringList accountColumns;
    while (query.next()) {
        accountColumns.append(query.value(1).toString());
    }

    QCOMPARE(accountColumns, QStringList({"id", "name", "created_at", "updated_at"}));

    QVERIFY(query.exec("PRAGMA table_info(credentials)"));

    QStringList credentialColumns;
    while (query.next()) {
        credentialColumns.append(query.value(1).toString());
    }

    QCOMPARE(credentialColumns, QStringList({"id", "account_id", "type", "value", "position"}));
}

// Test that an in-memory database opens successfully.
void DatabaseTest::open_database_working_test() {
    auto db = data::open_database(":memory:");

    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());
    QCOMPARE(db.databaseName(), QString(":memory:"));
}

// Test that a database file can be created and opened.
void DatabaseTest::open_database_file_test() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString path = dir.filePath("database.db");

    auto db = data::open_database(path);

    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());
    QCOMPARE(db.databaseName(), path);
    QVERIFY(QFile::exists(path));
}

// Test that opening a database at an invalid path fails.
void DatabaseTest::open_database_fail_test() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QString path = dir.filePath("nonexistent/database.db");

    try {
        data::open_database(path);
        QFAIL("Expected database opening to fail");
    } catch (const std::runtime_error& e) {
        QVERIFY(QString::fromStdString(e.what()).contains("unable to open database file", Qt::CaseInsensitive));
    }
}

// Test that foreign key enforcement is enabled.
void DatabaseTest::foreign_keys_enabled_test() {
    auto db = data::open_database(":memory:");

    QSqlQuery query(db);

    QVERIFY(query.exec("PRAGMA foreign_keys"));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// Test that foreign key constraints reject invalid references.
void DatabaseTest::foreign_key_constraint_test() {
    auto db = data::open_database(":memory:");

    QSqlQuery query(db);

    // Create a parent table.
    QVERIFY2(query.exec("CREATE TABLE parent ("
                        "id INTEGER PRIMARY KEY"
                        ")"),
             qPrintable(query.lastError().text()));

    // Create a child table referencing the parent.
    QVERIFY2(query.exec("CREATE TABLE child ("
                        "id INTEGER PRIMARY KEY,"
                        "parent_id INTEGER,"
                        "FOREIGN KEY (parent_id) REFERENCES parent(id)"
                        ")"),
             qPrintable(query.lastError().text()));

    // Inserting a child with a nonexistent parent must fail.
    QVERIFY(!query.exec("INSERT INTO child (id, parent_id) VALUES (1, 999)"));

    // Insert a valid parent.
    QVERIFY(query.exec("INSERT INTO parent (id) VALUES (1)"));

    // Inserting a child referencing that parent must succeed.
    QVERIFY(query.exec("INSERT INTO child (id, parent_id) VALUES (1, 1)"));
}

void DatabaseTest::initialise_schema_closed_database_test() {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");

    // Database connection has not been opened.
    QVERIFY(!db.isOpen());

    QVERIFY(!data::initialise_schema(db));
}

void DatabaseTest::initialise_schema_idempotent_test() {
    auto db = data::open_database(":memory:");

    QVERIFY(data::initialise_schema(db));

    // Initialising an existing schema should succeed.
    QVERIFY(data::initialise_schema(db));

    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void DatabaseTest::initialise_schema_primary_key_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    // Duplicate primary key must be rejected.
    QVERIFY(!query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Bob', '2026-01-01', '2026-01-01')
    )"));

    // Credential primary key must also be unique.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
    )"));

    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'oauth', 'example', 1)
    )"));
}

void DatabaseTest::initialise_schema_not_null_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    // Account name cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', NULL, '2026-01-01', '2026-01-01')
    )"));

    // Creation timestamp cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', NULL, '2026-01-01')
    )"));

    // Update timestamp cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', NULL)
    )"));

    // Valid account for testing credentials.
    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    // Credential account_id cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', NULL, 'password', 'example', 0)
    )"));

    // Credential type cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', NULL, 'example', 0)
    )"));

    // Credential value cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', NULL, 0)
    )"));

    // Credential position cannot be NULL.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', NULL)
    )"));

    // Verify that a credential with valid fields can be inserted.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
    )"));
}

void DatabaseTest::initialise_schema_foreign_key_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    // Cannot reference an account that does not exist.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'missing_account', 'password', 'example', 0)
    )"));

    // Create the referenced account.
    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    // Credential insertion should succeed now that the account exists.
    QVERIFY(query.exec(R"(
    INSERT INTO credentials
    VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
)"));
}

void DatabaseTest::initialise_schema_cascade_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
    )"));

    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_2', 'acc_1', 'oauth', 'example', 1)
    )"));

    // Deleting the account should delete both credentials.
    QVERIFY(query.exec("DELETE FROM accounts WHERE id = 'acc_1'"));

    QVERIFY(query.exec(R"(
        SELECT COUNT(*)
        FROM credentials
        WHERE account_id = 'acc_1'
    )"));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

void DatabaseTest::initialise_schema_index_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    QVERIFY(query.exec("PRAGMA index_list(credentials)"));

    bool found = false;

    while (query.next()) {
        if (query.value(1).toString() == "idx_credentials_account_id") {
            found = true;
            break;
        }
    }

    QVERIFY(found);

    // Verify the index covers account_id.
    QVERIFY(query.exec("PRAGMA index_info(idx_credentials_account_id)"));

    QVERIFY(query.next());
    QCOMPARE(query.value(2).toString(), QString("account_id"));
    QVERIFY(!query.next());
}

void DatabaseTest::initialise_schema_rollback_test() {
    auto db = data::open_database(":memory:");

    QSqlQuery query(db);

    // Create a conflicting table with the same name for index lookup
    QVERIFY(query.exec(R"(
        CREATE TABLE idx_credentials_account_id (id TEXT)
    )"));

    // Try to initialise schema and table with the same name as we have already created
    QVERIFY(!data::initialise_schema(db));

    // Verify that changes made during initialisation were rolled back.
    QVERIFY(!db.tables().contains("accounts"));
    QVERIFY(!db.tables().contains("credentials"));

    // Existing tables should remain unaffected.
    QVERIFY(db.tables().contains("idx_credentials_account_id"));
}

void DatabaseTest::initialise_schema_transaction_fail_test() {
    auto db = data::open_database(":memory:");

    // Start an existing transaction.
    QVERIFY(db.transaction());

    // Cannot begin a nested transaction.
    QVERIFY(!data::initialise_schema(db));

    // No schema should have been created.
    QVERIFY(!db.tables().contains("accounts"));
    QVERIFY(!db.tables().contains("credentials"));

    // Existing transaction should remain active.
    QVERIFY(db.rollback());
}

void DatabaseTest::initialise_schema_accounts_creation_fail_test() {
    auto db = data::open_database(":memory:");

    QSqlQuery query(db);

    // Create a conflicting index.
    QVERIFY(query.exec("CREATE TABLE existing (id TEXT)"));
    QVERIFY(query.exec("CREATE INDEX accounts ON existing(id)"));

    QVERIFY(!data::initialise_schema(db));

    // Neither schema table should exist.
    QVERIFY(!db.tables().contains("accounts"));
    QVERIFY(!db.tables().contains("credentials"));

    // Existing table should remain unaffected.
    QVERIFY(db.tables().contains("existing"));
}

void DatabaseTest::initialise_schema_credentials_creation_fail_test() {
    auto db = data::open_database(":memory:");

    QSqlQuery query(db);

    // Create a conflicting index.
    QVERIFY(query.exec("CREATE TABLE existing (id TEXT)"));
    QVERIFY(query.exec("CREATE INDEX credentials ON existing(id)"));

    QVERIFY(!data::initialise_schema(db));

    // Accounts table creation should have been rolled back.
    QVERIFY(!db.tables().contains("accounts"));
    QVERIFY(!db.tables().contains("credentials"));

    // Existing table should remain unaffected.
    QVERIFY(db.tables().contains("existing"));
}

void DatabaseTest::initialise_schema_credential_position_negative_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    // Negative credential positions must be rejected.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', -1)
    )"));

    // Position zero must be accepted.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
    )"));
}

void DatabaseTest::initialise_schema_credential_position_unique_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    // Insert the first credential.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'email', 'user@example.com', 0)
    )"));

    // Another credential cannot occupy the same position.
    QVERIFY(!query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_2', 'acc_1', 'password', 'example', 0)
    )"));

    // A different position must be accepted.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_2', 'acc_1', 'password', 'example', 1)
    )"));
}

void DatabaseTest::initialise_schema_credential_position_per_account_test() {
    auto db = data::open_database(":memory:");
    QVERIFY(data::initialise_schema(db));

    QSqlQuery query(db);

    // Create two independent accounts.
    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_2', 'Bob', '2026-01-01', '2026-01-01')
    )"));

    // Both accounts should be able to have a credential
    // occupying position zero.
    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_1', 'acc_1', 'password', 'example1', 0)
    )"));

    QVERIFY(query.exec(R"(
        INSERT INTO credentials
        VALUES ('cred_2', 'acc_2', 'password', 'example2', 0)
    )"));
}

QTEST_GUILESS_MAIN(DatabaseTest)

#include "database_test.moc"
