#include "Database.h"

#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <memory>
#include <stdexcept>

namespace {
const QString TEST_MASTER_PASSWORD = QStringLiteral("test-master-password");
const QString NEW_MASTER_PASSWORD = QStringLiteral("new-master-password");
const QString INCORRECT_PASSWORD = QStringLiteral("incorrect-password");

} // namespace

class DatabaseTest : public QObject {
    Q_OBJECT

private slots:
    // Test lifecycle.
    void init();
    void cleanup();

    // Database opening.
    void open_database_working_test();
    void open_database_file_test();
    void open_database_fail_test();
    void open_database_existing_test();
    void open_database_missing_file_test_data();
    void open_database_missing_file_test();
    void open_database_read_only_test();
    void open_database_read_only_incorrect_password_test();

    // Encryption.
    void open_database_sqlcipher_enabled_test();
    void open_database_empty_password_test();
    void open_database_null_character_password_test();
    void open_database_correct_password_test();
    void open_database_incorrect_password_test();
    void open_database_special_character_password_test();
    void open_database_without_key_test();
    void open_database_encrypted_file_test();

    // Database rekeying.
    void rekey_database_test_data();
    void rekey_database_test();
    void rekey_database_multiple_changes_test();
    void rekey_database_invalid_password_test_data();
    void rekey_database_invalid_password_test();
    void rekey_database_closed_database_test();
    void rekey_database_read_only_test();
    void rekey_database_wal_mode_test();

    // Database closing.
    void close_database_test();

    // Foreign key enforcement.
    void foreign_keys_enabled_test();
    void foreign_key_constraint_test();

    // Schema initialisation.
    void initialise_schema_test();
    void initialise_schema_closed_database_test();
    void initialise_schema_idempotent_test();

    // Schema constraints.
    void initialise_schema_primary_key_test();
    void initialise_schema_not_null_test();
    void initialise_schema_foreign_key_test();
    void initialise_schema_cascade_test();
    void initialise_schema_index_test();

    // Schema credential positioning.
    void initialise_schema_credential_position_negative_test();
    void initialise_schema_credential_position_unique_test();
    void initialise_schema_credential_position_per_account_test();

    // Schema initialisation failures and rollback.
    void initialise_schema_transaction_fail_test();
    void initialise_schema_accounts_creation_fail_test();
    void initialise_schema_credentials_creation_fail_test();
    void initialise_schema_rollback_test();

private:
    std::unique_ptr<QTemporaryDir> temporary_dir_;
};

// Creates a temporary directory before each test.
void DatabaseTest::init() {
    temporary_dir_ = std::make_unique<QTemporaryDir>();

    QVERIFY(temporary_dir_->isValid());
}

// Removes database connections and temporary files.
void DatabaseTest::cleanup() {
    for (const auto& connection_name : QSqlDatabase::connectionNames()) {
        QSqlDatabase::removeDatabase(connection_name);
    }

    temporary_dir_.reset();
}

// CLOSE DATABASE
void DatabaseTest::close_database_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    const QString connection_name = db.connectionName();

    // Verify that the connection exists before closing.
    QVERIFY(db.isOpen());
    QVERIFY(db.isValid());
    QVERIFY(QSqlDatabase::contains(connection_name));

    data::close_database(db);

    // The database handle must be invalidated.
    QVERIFY(!db.isOpen());
    QVERIFY(!db.isValid());

    // The connection must be removed from Qt's registry.
    QVERIFY(!QSqlDatabase::contains(connection_name));
}

void DatabaseTest::initialise_schema_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());
    QCOMPARE(db.databaseName(), QString(":memory:"));
}

// Test that a database file can be created and opened.
void DatabaseTest::open_database_file_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());
    QCOMPARE(db.databaseName(), path);
    QVERIFY(QFile::exists(path));
}

// Test that opening a database at an invalid path fails.
void DatabaseTest::open_database_fail_test() {
    const QString path = temporary_dir_->filePath("nonexistent/database.db");

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data::open_database(path, TEST_MASTER_PASSWORD));
}

void DatabaseTest::open_database_existing_test() {
    // Include characters that require escaping in a SQLite file URI.
    const QString path = temporary_dir_->filePath("existing vault #100%.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    // Reopen without permitting database creation.
    db = data::open_database(path, TEST_MASTER_PASSWORD, data::DatabaseOpenMode::ReadWriteExisting);

    QVERIFY(db.isOpen());
    QVERIFY(db.isValid());

    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));

    // Existing-only mode must still permit writes.
    QSqlQuery query(db);

    QVERIFY(query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
    )"));

    QVERIFY(query.exec("SELECT COUNT(*) FROM accounts"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toInt(), 1);
}

void DatabaseTest::open_database_missing_file_test_data() {
    QTest::addColumn<bool>("read_only");

    QTest::newRow("read-write-existing") << false;
    QTest::newRow("read-only") << true;
}

void DatabaseTest::open_database_missing_file_test() {
    QFETCH(bool, read_only);

    const QString path = temporary_dir_->filePath("missing.db");

    const auto mode = read_only ? data::DatabaseOpenMode::ReadOnly : data::DatabaseOpenMode::ReadWriteExisting;

    const auto connection_count = QSqlDatabase::connectionNames().size();

    QVERIFY(!QFile::exists(path));

    // Neither mode may create a missing database.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data::open_database(path, TEST_MASTER_PASSWORD, mode));

    // Opening must not have created a database file.
    QVERIFY(!QFile::exists(path));

    // Failed opening must not leak a registered connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void DatabaseTest::open_database_read_only_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    {
        QSqlQuery query(db);

        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
        )"));
    }

    data::close_database(db);

    // Reopen the encrypted database in read-only mode.
    db = data::open_database(path, TEST_MASTER_PASSWORD, data::DatabaseOpenMode::ReadOnly);

    QVERIFY(db.isOpen());

    QSqlQuery query(db);

    // Existing records must remain readable.
    QVERIFY(query.exec("SELECT name FROM accounts"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"Alice"});

    query.finish();

    // Modification must be rejected.
    QVERIFY(!query.exec(R"(
        INSERT INTO accounts
        VALUES ('acc_2', 'Bob', '2026-01-01', '2026-01-01')
    )"));

    QVERIFY(!query.exec(R"(
        UPDATE accounts
        SET name = 'Modified'
        WHERE id = 'acc_1'
    )"));

    QVERIFY(!query.exec(R"(
        DELETE FROM accounts
        WHERE id = 'acc_1'
    )"));

    // Verify that the original contents remain unchanged.
    QVERIFY(query.exec("SELECT name FROM accounts"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"Alice"});
    QVERIFY(!query.next());
}

void DatabaseTest::open_database_read_only_incorrect_password_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    // Read-only connections must still require the correct password.
    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError,
                             data::open_database(path, INCORRECT_PASSWORD, data::DatabaseOpenMode::ReadOnly));

    // Failed verification must release its connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // The existing encrypted database must remain accessible.
    db = data::open_database(path, TEST_MASTER_PASSWORD, data::DatabaseOpenMode::ReadOnly);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

// Test that foreign key enforcement is enabled.
void DatabaseTest::foreign_keys_enabled_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    QSqlQuery query(db);

    QVERIFY(query.exec("PRAGMA foreign_keys"));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 1);
}

// Test that foreign key constraints reject invalid references.
void DatabaseTest::foreign_key_constraint_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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

// ENCRYPTION
void DatabaseTest::open_database_sqlcipher_enabled_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    QSqlQuery query(db);

    // SQLCipher must provide its version.
    QVERIFY(query.exec("PRAGMA cipher_version"));
    QVERIFY(query.next());
    QVERIFY(!query.value(0).toString().isEmpty());
}

void DatabaseTest::open_database_empty_password_test() {
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, data::open_database(":memory:", QString{}));
}

void DatabaseTest::open_database_null_character_password_test() {
    QString password = QStringLiteral("password");

    password.append(QChar(u'\0'));
    password.append(QStringLiteral("suffix"));

    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, data::open_database(":memory:", password));
}

void DatabaseTest::open_database_correct_password_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    {
        QSqlQuery query(db);

        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
        )"));

        QVERIFY(query.exec(R"(
            INSERT INTO credentials
            VALUES ('cred_1', 'acc_1', 'password', 'example', 0)
        )"));
    }

    // Close the encrypted database.
    data::close_database(db);

    // Reopen it using the correct master password.
    db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isOpen());

    QSqlQuery query(db);

    // Verify the original credential can be decrypted.
    QVERIFY(query.exec(R"(
        SELECT value
        FROM credentials
        WHERE id = 'cred_1'
    )"));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QString("example"));
    QVERIFY(!query.next());
}

void DatabaseTest::open_database_incorrect_password_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    // An incorrect master password must be rejected.
    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError, data::open_database(path, INCORRECT_PASSWORD));

    // A failed unlock must not leave a registered connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // A failed unlock must not damage the existing database.
    db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void DatabaseTest::open_database_special_character_password_test() {
    const QString path = temporary_dir_->filePath("database.db");

    const QString password = QStringLiteral("password'\";!@#$%^&*\u65E5\u672C\u8A9E");

    auto db = data::open_database(path, password);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    // Special characters must not interfere with key configuration.
    db = data::open_database(path, password);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
}

void DatabaseTest::open_database_without_key_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    // Bypass the application's encryption configuration.
    auto unkeyed_db = QSqlDatabase::addDatabase("QSQLITE", "unkeyed_connection");

    unkeyed_db.setConnectOptions("QSQLITE_OPEN_READONLY");
    unkeyed_db.setDatabaseName(path);

    QVERIFY(unkeyed_db.open());

    QSqlQuery query(unkeyed_db);

    // The encrypted schema must not be readable without a key.
    QVERIFY(!query.exec("SELECT COUNT(*) FROM sqlite_master"));
}

void DatabaseTest::open_database_encrypted_file_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    const QString account_name = "UniqueTestAccountName";
    const QString credential_value = "UniqueTestCredentialValue";

    {
        QSqlQuery query(db);

        QVERIFY(query.prepare(R"(
            INSERT INTO accounts
            VALUES ('acc_1', :name, '2026-01-01', '2026-01-01')
        )"));

        query.bindValue(":name", account_name);

        QVERIFY(query.exec());

        QVERIFY(query.prepare(R"(
            INSERT INTO credentials
            VALUES ('cred_1', 'acc_1', 'password', :value, 0)
        )"));

        query.bindValue(":value", credential_value);

        QVERIFY(query.exec());
    }

    // Inspect the database file while the connection is still open.
    QVERIFY(db.isOpen());

    QFile file(path);

    QVERIFY(file.open(QIODevice::ReadOnly));

    const QByteArray contents = file.readAll();

    QVERIFY(!contents.isEmpty());

    // A default SQLCipher database must not expose the SQLite header.
    QVERIFY(!contents.startsWith("SQLite format 3"));

    // Account names and credentials must not appear as plaintext.
    QVERIFY(!contents.contains(account_name.toUtf8()));
    QVERIFY(!contents.contains(credential_value.toUtf8()));

    // The database schema must not appear as plaintext.
    QVERIFY(!contents.contains("CREATE TABLE"));

    file.close();

    // Verify that the database remains readable through SQLCipher.
    QSqlQuery query(db);

    QVERIFY(query.exec("SELECT value FROM credentials"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), credential_value);
}

// DATABASE REKEYING
void DatabaseTest::rekey_database_test_data() {
    QTest::addColumn<QString>("new_password");

    QTest::newRow("ordinary password") << NEW_MASTER_PASSWORD;

    QTest::newRow("apostrophe") << QStringLiteral("new'password");

    QTest::newRow("special characters") << QStringLiteral("password'\";!@#$%^&*");

    QTest::newRow("unicode password") << QStringLiteral("password\u65E5\u672C\u8A9E");
}

void DatabaseTest::rekey_database_test() {
    QFETCH(QString, new_password);

    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    {
        QSqlQuery query(db);

        // Populate the database before changing its encryption key.
        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-02')
        )"));

        QVERIFY(query.exec(R"(
            INSERT INTO credentials
            VALUES ('cred_1', 'acc_1', 'email', 'user@example.com', 0)
        )"));

        QVERIFY(query.exec(R"(
            INSERT INTO credentials
            VALUES ('cred_2', 'acc_1', 'password', 'example-password', 1)
        )"));
    }

    const QString original_connection = db.connectionName();

    // Change the database encryption password.
    QVERIFY_THROWS_NO_EXCEPTION(data::rekey_database(db, new_password));

    // Rekeying must preserve the active database connection.
    QVERIFY(db.isOpen());
    QCOMPARE(db.connectionName(), original_connection);

    {
        QSqlQuery query(db);

        // The current connection must remain usable after rekeying.
        QVERIFY(query.exec("SELECT COUNT(*) FROM credentials"));
        QVERIFY(query.next());

        QCOMPARE(query.value(0).toInt(), 2);

        query.finish();

        // New writes must also use the replacement encryption key.
        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES ('acc_2', 'Bob', '2026-01-03', '2026-01-03')
        )"));
    }

    // Release the decrypted connection.
    data::close_database(db);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    // The previous password must no longer decrypt the database.
    QVERIFY_THROWS_EXCEPTION(
        data::DatabaseDecryptionError,
        data::open_database(path, TEST_MASTER_PASSWORD, data::DatabaseOpenMode::ReadWriteExisting));

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // The replacement password must decrypt the database.
    db = data::open_database(path, new_password, data::DatabaseOpenMode::ReadWriteExisting);

    QVERIFY(db.isOpen());

    // The database schema must remain intact.
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));

    QSqlQuery query(db);

    // Verify the original account fields.
    QVERIFY(query.exec(R"(
        SELECT id, name, created_at, updated_at
        FROM accounts
        WHERE id = 'acc_1'
    )"));

    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"acc_1"});
    QCOMPARE(query.value(1).toString(), QString{"Alice"});
    QCOMPARE(query.value(2).toString(), QString{"2026-01-01"});
    QCOMPARE(query.value(3).toString(), QString{"2026-01-02"});

    QVERIFY(!query.next());

    // Verify that writes performed after rekeying were preserved.
    QVERIFY(query.exec(R"(
        SELECT name
        FROM accounts
        WHERE id = 'acc_2'
    )"));

    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QString{"Bob"});
    QVERIFY(!query.next());

    // Verify credential identity, type, value and position.
    QVERIFY(query.exec(R"(
        SELECT id, account_id, type, value, position
        FROM credentials
        ORDER BY position
    )"));

    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"cred_1"});
    QCOMPARE(query.value(1).toString(), QString{"acc_1"});
    QCOMPARE(query.value(2).toString(), QString{"email"});
    QCOMPARE(query.value(3).toString(), QString{"user@example.com"});
    QCOMPARE(query.value(4).toInt(), 0);

    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"cred_2"});
    QCOMPARE(query.value(1).toString(), QString{"acc_1"});
    QCOMPARE(query.value(2).toString(), QString{"password"});
    QCOMPARE(query.value(3).toString(), QString{"example-password"});
    QCOMPARE(query.value(4).toInt(), 1);

    QVERIFY(!query.next());

    query.finish();

    // Verify the structural integrity of the re-encrypted database.
    QVERIFY(query.exec("PRAGMA integrity_check"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"ok"});
    QVERIFY(!query.next());

    query.finish();

    // Verify that the database remains encrypted on disk.
    QFile file(path);

    QVERIFY(file.open(QIODevice::ReadOnly));

    const QByteArray contents = file.readAll();

    QVERIFY(!contents.isEmpty());
    QVERIFY(!contents.startsWith("SQLite format 3"));
    QVERIFY(!contents.contains("example-password"));
    QVERIFY(!contents.contains("user@example.com"));
}

void DatabaseTest::rekey_database_multiple_changes_test() {
    const QString path = temporary_dir_->filePath("database.db");

    const QString final_password = QStringLiteral("final-master-password");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    // Perform multiple password changes.
    QVERIFY_THROWS_NO_EXCEPTION(data::rekey_database(db, NEW_MASTER_PASSWORD));

    QVERIFY_THROWS_NO_EXCEPTION(data::rekey_database(db, final_password));

    data::close_database(db);

    // Neither previous password may decrypt the database.
    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError, data::open_database(path, TEST_MASTER_PASSWORD));

    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError, data::open_database(path, NEW_MASTER_PASSWORD));

    // Only the latest password should work.
    db = data::open_database(path, final_password);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void DatabaseTest::rekey_database_invalid_password_test_data() {
    QTest::addColumn<QString>("invalid_password");

    QTest::newRow("empty password") << QString{};

    QString null_character_password = QStringLiteral("password");

    null_character_password.append(QChar(u'\0'));
    null_character_password.append(QStringLiteral("suffix"));

    QTest::newRow("embedded null character") << null_character_password;

    QTest::newRow("raw key syntax") << QStringLiteral("x'0123456789abcdef'");

    QTest::newRow("uppercase raw key syntax") << QStringLiteral("X'0123456789abcdef'");
}

void DatabaseTest::rekey_database_invalid_password_test() {
    QFETCH(QString, invalid_password);

    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    {
        QSqlQuery query(db);

        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES ('acc_1', 'Alice', '2026-01-01', '2026-01-01')
        )"));
    }

    // Invalid passwords must be rejected before rekeying.
    QVERIFY_THROWS_EXCEPTION(std::invalid_argument, data::rekey_database(db, invalid_password));

    QVERIFY(db.isOpen());

    data::close_database(db);

    // The original password must remain valid.
    db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isOpen());

    // Existing data must remain intact.
    QSqlQuery query(db);

    QVERIFY(query.exec("SELECT name FROM accounts"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"Alice"});
    QVERIFY(!query.next());
}

void DatabaseTest::rekey_database_closed_database_test() {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());

    QVERIFY(!db.isOpen());

    // Rekeying requires an open database.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data::rekey_database(db, NEW_MASTER_PASSWORD));

    QVERIFY(!db.isOpen());
}

void DatabaseTest::rekey_database_read_only_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    data::close_database(db);

    db = data::open_database(path, TEST_MASTER_PASSWORD, data::DatabaseOpenMode::ReadOnly);

    QVERIFY(db.isOpen());

    // Rekeying must not be permitted on read-only connections.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data::rekey_database(db, NEW_MASTER_PASSWORD));

    data::close_database(db);

    // The replacement password must not have been applied.
    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError, data::open_database(path, NEW_MASTER_PASSWORD));

    // The original password must still work.
    db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
}

void DatabaseTest::rekey_database_wal_mode_test() {
    const QString path = temporary_dir_->filePath("database.db");

    auto db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    {
        QSqlQuery query(db);

        // Enable write-ahead logging.
        QVERIFY(query.exec("PRAGMA journal_mode = WAL"));
        QVERIFY(query.next());

        QCOMPARE(query.value(0).toString().toLower(), QString{"wal"});
    }

    // Our initial implementation does not support WAL rekeying.
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, data::rekey_database(db, NEW_MASTER_PASSWORD));

    data::close_database(db);

    // The replacement password must not decrypt the database.
    QVERIFY_THROWS_EXCEPTION(data::DatabaseDecryptionError, data::open_database(path, NEW_MASTER_PASSWORD));

    // The original password must remain valid.
    db = data::open_database(path, TEST_MASTER_PASSWORD);

    QVERIFY(db.isOpen());
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void DatabaseTest::initialise_schema_closed_database_test() {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());

    // Database connection has not been opened.
    QVERIFY(!db.isOpen());

    QVERIFY(!data::initialise_schema(db));
}

void DatabaseTest::initialise_schema_idempotent_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

    QVERIFY(data::initialise_schema(db));

    // Initialising an existing schema should succeed.
    QVERIFY(data::initialise_schema(db));

    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void DatabaseTest::initialise_schema_primary_key_test() {
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);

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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
    auto db = data::open_database(":memory:", TEST_MASTER_PASSWORD);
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
