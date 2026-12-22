#include "Database.h"
#include "VaultSession.h"

#include <QFile>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <stdexcept>

namespace {

const QString TEST_MASTER_PASSWORD = QStringLiteral("test-master-password");
const QString INCORRECT_PASSWORD = QStringLiteral("incorrect-password");

} // namespace

class VaultSessionTest : public QObject {
    Q_OBJECT

private slots:
    // Test lifecycle.
    void init();
    void cleanup();

    // Initial state.
    void vault_does_not_exist_test();
    void vault_exists_test();
    void vault_initially_locked_test();

    // Vault creation.
    void create_vault_test();
    void create_vault_initialises_schema_test();
    void create_existing_vault_test();
    void create_vault_invalid_path_test();

    // Vault unlocking.
    void unlock_vault_test();
    void unlock_incorrect_password_test();
    void unlock_nonexistent_vault_test();

    // Vault locking.
    void lock_vault_test();
    void lock_already_locked_vault_test();
    void unlock_after_lock_test();

    // Resource management.
    void vault_session_destruction_test();

    // Additional vault creation tests.
    void create_vault_invalid_password_test();
    void create_vault_empty_path_test();
    void create_vault_memory_path_test();

    // Additional vault unlocking tests.
    void unlock_invalid_password_test();
    void unlock_already_unlocked_test();
    void unlock_missing_schema_test();
    void unlock_database_failure_test();

    // Additional resource management tests.
    void multiple_vault_sessions_test();

    // Database access.
    void database_unlocked_test();
    void database_locked_test();
    void database_after_lock_test();

private:
    void create_existing_vault();

    std::unique_ptr<QTemporaryDir> temporary_dir_;
    QString path_;
};

// TEST LIFECYCLE

void VaultSessionTest::init() {
    temporary_dir_ = std::make_unique<QTemporaryDir>();

    QVERIFY(temporary_dir_->isValid());

    path_ = temporary_dir_->filePath("vault.db");
}

void VaultSessionTest::cleanup() { temporary_dir_.reset(); }

// Creates an existing encrypted vault independently of VaultSession.
void VaultSessionTest::create_existing_vault() {
    auto db = data::open_database(path_, TEST_MASTER_PASSWORD);

    const auto cleanup = qScopeGuard([&db] { data::close_database(db); });

    if (!data::initialise_schema(db)) {
        throw std::runtime_error("Failed to initialise test vault");
    }
}

// INITIAL STATE

void VaultSessionTest::vault_does_not_exist_test() {
    data::VaultSession session(path_);

    QVERIFY(!session.exists());
    QVERIFY(!QFile::exists(path_));
}

void VaultSessionTest::vault_exists_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(session.exists());
}

void VaultSessionTest::vault_initially_locked_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(path_);

    // Constructing a session must not unlock the vault.
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

// VAULT CREATION

void VaultSessionTest::create_vault_test() {
    data::VaultSession session(path_);

    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
    QVERIFY(QFile::exists(path_));
}

void VaultSessionTest::create_vault_initialises_schema_test() {
    {
        data::VaultSession session(path_);

        QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());
    }

    // Inspect the newly created database.
    QSqlDatabase db;

    QVERIFY_THROWS_NO_EXCEPTION(db = data::open_database(path_, TEST_MASTER_PASSWORD));

    const auto cleanup = qScopeGuard([&db] { data::close_database(db); });

    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));
}

void VaultSessionTest::create_existing_vault_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    // Creating an existing vault must be rejected.
    const auto result = session.create(INCORRECT_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::AlreadyExists);

    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    // Verify the existing vault remains accessible.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::create_vault_invalid_path_test() {
    const QString invalid_path = temporary_dir_->filePath("nonexistent/vault.db");

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(invalid_path);

    const auto result = session.create(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::DatabaseError);

    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

// VAULT UNLOCKING

void VaultSessionTest::unlock_vault_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(!session.is_unlocked());

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::unlock_incorrect_password_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    const auto result = session.unlock(INCORRECT_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::DecryptionFailed);

    // A failed unlock must leave the vault locked.
    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    // No database connection should have been leaked.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // A subsequent correct unlock must still succeed.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::unlock_nonexistent_vault_test() {
    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    const auto result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::NotFound);

    // Unlocking must not accidentally create a vault.
    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());
    QVERIFY(!QFile::exists(path_));

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

// VAULT LOCKING

void VaultSessionTest::lock_vault_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(path_);

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count + 1);

    QVERIFY_THROWS_NO_EXCEPTION(session.lock());

    QVERIFY(!session.is_unlocked());

    // Locking must not delete the vault.
    QVERIFY(session.exists());
    QVERIFY(QFile::exists(path_));

    // Locking must release the database connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::lock_already_locked_vault_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    QVERIFY(!session.is_unlocked());

    // Repeated locking should be safe.
    QVERIFY_THROWS_NO_EXCEPTION(session.lock());
    QVERIFY_THROWS_NO_EXCEPTION(session.lock());

    QVERIFY(!session.is_unlocked());
    QVERIFY(session.exists());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::unlock_after_lock_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());

    QVERIFY_THROWS_NO_EXCEPTION(session.lock());

    QVERIFY(!session.is_unlocked());

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

// RESOURCE MANAGEMENT

void VaultSessionTest::vault_session_destruction_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    {
        data::VaultSession session(path_);

        QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

        QVERIFY(session.is_unlocked());

        QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count + 1);
    }

    // Destruction must automatically release the connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // Destruction must not delete the vault.
    QVERIFY(QFile::exists(path_));
}

void VaultSessionTest::create_vault_invalid_password_test() {
    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(path_);

    const auto result = session.create(QString{});

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::InvalidPassword);

    // Failed creation must not leave an incomplete vault.
    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());
    QVERIFY(!QFile::exists(path_));

    // No connection should have been leaked.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // A subsequent valid creation must succeed.
    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::create_vault_empty_path_test() {
    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(QString{});

    const auto result = session.create(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::DatabaseError);

    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::create_vault_memory_path_test() {
    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(":memory:");

    const auto result = session.create(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::DatabaseError);

    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::unlock_invalid_password_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(path_);

    const auto result = session.unlock(QString{});

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::InvalidPassword);

    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // The vault must remain accessible.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());
}

void VaultSessionTest::unlock_already_unlocked_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    const auto result = session.unlock(INCORRECT_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::AlreadyUnlocked);

    // The original session must remain unlocked.
    QVERIFY(session.is_unlocked());

    // No additional connection should have been created.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::unlock_missing_schema_test() {
    {
        auto db = data::open_database(path_, TEST_MASTER_PASSWORD);

        const auto cleanup = qScopeGuard([&db] { data::close_database(db); });

        QSqlQuery query(db);

        // Create an incomplete vault schema.
        QVERIFY(query.exec("CREATE TABLE accounts (id TEXT)"));
    }

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(path_);

    const auto result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::DatabaseError);

    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // Rejecting an invalid vault must not delete it.
    QVERIFY(QFile::exists(path_));
}

void VaultSessionTest::unlock_database_failure_test() {
    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(temporary_dir_->path());

    const auto result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::DatabaseError);

    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    QVERIFY(temporary_dir_->isValid());
}

void VaultSessionTest::multiple_vault_sessions_test() {
    const QString second_path = temporary_dir_->filePath("second_vault.db");

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession first_session(path_);
    data::VaultSession second_session(second_path);

    QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());
    QVERIFY(second_session.create(INCORRECT_PASSWORD).has_value());

    QVERIFY(first_session.is_unlocked());
    QVERIFY(second_session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count + 2);

    // Locking one vault must not affect the other.
    second_session.lock();

    QVERIFY(first_session.is_unlocked());
    QVERIFY(!second_session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count + 1);

    first_session.lock();

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

// DATABASE ACCESS
void VaultSessionTest::database_unlocked_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    // Retrieve the unlocked database connection.
    auto db = session.database();

    // Verify that the returned connection is valid and open.
    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());
    QCOMPARE(db.databaseName(), path_);

    // Retrieving the database must not create another connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // Verify that the connection can execute queries.
    QSqlQuery query(db);

    QVERIFY(query.exec("SELECT COUNT(*) FROM accounts"));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

void VaultSessionTest::database_locked_test() {
    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    QVERIFY(!session.is_unlocked());

    // Accessing a locked vault must be rejected.
    QVERIFY_THROWS_EXCEPTION(std::logic_error, static_cast<void>(session.database()));

    // Attempting database access must not unlock the vault.
    QVERIFY(!session.is_unlocked());

    // No database connection should have been created.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

void VaultSessionTest::database_after_lock_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    {
        // Verify that the database is accessible while unlocked.
        auto db = session.database();

        QVERIFY(db.isOpen());
    }

    // Lock the vault after releasing the external database handle.
    session.lock();

    QVERIFY(!session.is_unlocked());

    // Database access must be rejected after locking.
    QVERIFY_THROWS_EXCEPTION(std::logic_error, static_cast<void>(session.database()));
}

QTEST_GUILESS_MAIN(VaultSessionTest)

#include "vault_session_test.moc"
