#include "Database.h"
#include "VaultSession.h"

#include <QFile>
#include <QLockFile>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <stdexcept>

namespace {

const QString TEST_MASTER_PASSWORD = QStringLiteral("test-master-password");

const QString NEW_MASTER_PASSWORD = QStringLiteral("new-master-password");

const QString INCORRECT_PASSWORD = QStringLiteral("incorrect-password");

const QString FINAL_MASTER_PASSWORD = QStringLiteral("final-master-password");

// Returns registered database connections in a stable order.
QStringList database_connections() {
    auto connections = QSqlDatabase::connectionNames();

    connections.sort();

    return connections;
}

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

    // Master password changes.
    void change_master_password_test();
    void change_master_password_locked_test();

    void change_master_password_invalid_input_test_data();
    void change_master_password_invalid_input_test();

    void change_master_password_preserves_data_test();
    void change_master_password_multiple_changes_test();
    void change_master_password_connection_cleanup_test();
    void change_master_password_rekey_failure_test();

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

    // Vault information.
    void information_unlocked_test();
    void information_locked_test();
    void information_after_unlock_test();
    void information_connection_test();

    // Database access.
    void database_unlocked_test();
    void database_locked_test();
    void database_after_lock_test();

    // Exclusive vault access.
    void vault_exclusive_access_test();
    void vault_lock_released_after_lock_test();
    void vault_lock_released_after_destruction_test();
    void vault_lock_released_after_failed_unlock_test();
    void vault_lock_released_after_failed_creation_test();
    void create_vault_in_use_test();
    void unlock_vault_in_use_test();
    void password_change_preserves_vault_lock_test();
    void vault_exclusive_access_alias_path_test();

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

// MASTER PASSWORD CHANGES

void VaultSessionTest::change_master_password_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    // Change the password of an existing unlocked vault.
    const auto result = session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD);

    QVERIFY(result.has_value());

    // Password changes must preserve the authenticated session.
    QVERIFY(session.is_unlocked());
    QVERIFY(session.exists());

    {
        auto db = session.database();

        QVERIFY(db.isOpen());
        QVERIFY(db.tables().contains("accounts"));
        QVERIFY(db.tables().contains("credentials"));
    }

    session.lock();

    QVERIFY(!session.is_unlocked());

    // The previous password must no longer unlock the vault.
    const auto old_password_result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!old_password_result);

    QCOMPARE(old_password_result.error(), data::UnlockVaultError::DecryptionFailed);

    QVERIFY(!session.is_unlocked());

    // The replacement password must unlock the vault.
    QVERIFY(session.unlock(NEW_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::change_master_password_locked_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    const auto connections = database_connections();

    QVERIFY(!session.is_unlocked());

    const auto result = session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD);

    QVERIFY(!result);

    QCOMPARE(result.error(), data::ChangeMasterPasswordError::VaultLocked);

    // The operation must not unlock the vault.
    QVERIFY(!session.is_unlocked());

    // No temporary database connections should remain.
    QCOMPARE(database_connections(), connections);

    // The original password must remain valid.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());
}

void VaultSessionTest::change_master_password_invalid_input_test_data() {
    using Error = data::ChangeMasterPasswordError;

    QTest::addColumn<QString>("current_password");
    QTest::addColumn<QString>("new_password");
    QTest::addColumn<Error>("expected_error");

    QTest::newRow("incorrect current password")
        << INCORRECT_PASSWORD << NEW_MASTER_PASSWORD << Error::IncorrectCurrentPassword;

    QTest::newRow("empty current password") << QString{} << NEW_MASTER_PASSWORD << Error::InvalidCurrentPassword;

    QTest::newRow("empty new password") << TEST_MASTER_PASSWORD << QString{} << Error::InvalidNewPassword;

    QTest::newRow("unchanged password") << TEST_MASTER_PASSWORD << TEST_MASTER_PASSWORD << Error::PasswordUnchanged;

    QString null_character_password = QStringLiteral("password");

    null_character_password.append(QChar(u'\0'));
    null_character_password.append(QStringLiteral("suffix"));

    QTest::newRow("null character in current password")
        << null_character_password << NEW_MASTER_PASSWORD << Error::InvalidCurrentPassword;

    QTest::newRow("null character in new password")
        << TEST_MASTER_PASSWORD << null_character_password << Error::InvalidNewPassword;

    QTest::newRow("raw key syntax") << TEST_MASTER_PASSWORD << QStringLiteral("x'0123456789abcdef'")
                                    << Error::InvalidNewPassword;
}

void VaultSessionTest::change_master_password_invalid_input_test() {
    QFETCH(QString, current_password);
    QFETCH(QString, new_password);

    QFETCH(data::ChangeMasterPasswordError, expected_error);

    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    const auto connections = database_connections();

    const auto result = session.change_master_password(current_password, new_password);

    QVERIFY(!result);
    QCOMPARE(result.error(), expected_error);

    // Rejected inputs must not terminate the authenticated session.
    QVERIFY(session.is_unlocked());

    // Password verification must not leak a connection.
    QCOMPARE(database_connections(), connections);

    session.lock();

    // The original encryption password must remain valid.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::change_master_password_preserves_data_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    {
        auto db = session.database();

        QSqlQuery query(db);

        // Populate the vault before changing its password.
        QVERIFY(query.exec(R"(
            INSERT INTO accounts
            VALUES (
                'acc_1',
                'Alice',
                '2026-01-01',
                '2026-01-02'
            )
        )"));

        QVERIFY(query.exec(R"(
            INSERT INTO credentials
            VALUES (
                'cred_1',
                'acc_1',
                'email',
                'user@example.com',
                0
            )
        )"));

        QVERIFY(query.exec(R"(
            INSERT INTO credentials
            VALUES (
                'cred_2',
                'acc_1',
                'password',
                'example-password',
                1
            )
        )"));
    }

    // All external queries have now been released.
    QVERIFY(session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD).has_value());

    // Reopen the vault using its replacement password.
    session.lock();

    QVERIFY(session.unlock(NEW_MASTER_PASSWORD).has_value());

    auto db = session.database();

    QSqlQuery query(db);

    // Verify the account fields.
    QVERIFY(query.exec(R"(
        SELECT id, name, created_at, updated_at
        FROM accounts
    )"));

    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"acc_1"});
    QCOMPARE(query.value(1).toString(), QString{"Alice"});
    QCOMPARE(query.value(2).toString(), QString{"2026-01-01"});
    QCOMPARE(query.value(3).toString(), QString{"2026-01-02"});

    QVERIFY(!query.next());

    // Verify the stored credentials and their positions.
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
}

void VaultSessionTest::change_master_password_multiple_changes_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    // Perform the first password change.
    QVERIFY(session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD).has_value());

    // The original password must no longer authorise changes.
    const auto rejected_result = session.change_master_password(TEST_MASTER_PASSWORD, FINAL_MASTER_PASSWORD);

    QVERIFY(!rejected_result);

    QCOMPARE(rejected_result.error(), data::ChangeMasterPasswordError::IncorrectCurrentPassword);

    // The replacement password must authorise further changes.
    QVERIFY(session.change_master_password(NEW_MASTER_PASSWORD, FINAL_MASTER_PASSWORD).has_value());

    session.lock();

    // Neither previous password should unlock the vault.
    const auto first_result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!first_result);

    QCOMPARE(first_result.error(), data::UnlockVaultError::DecryptionFailed);

    const auto second_result = session.unlock(NEW_MASTER_PASSWORD);

    QVERIFY(!second_result);

    QCOMPARE(second_result.error(), data::UnlockVaultError::DecryptionFailed);

    // Only the latest password must remain valid.
    QVERIFY(session.unlock(FINAL_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::change_master_password_connection_cleanup_test() {
    const auto initial_connections = database_connections();

    {
        data::VaultSession session(path_);

        QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

        const auto active_connections = database_connections();

        QCOMPARE(active_connections.size(), initial_connections.size() + 1);

        // Simulate the shared handle held by SqliteAccountRepository.
        auto db = session.database();

        const QString connection_name = db.connectionName();

        // A failed verification must not leak its temporary connection.
        const auto rejected_result = session.change_master_password(INCORRECT_PASSWORD, NEW_MASTER_PASSWORD);

        QVERIFY(!rejected_result);

        QCOMPARE(rejected_result.error(), data::ChangeMasterPasswordError::IncorrectCurrentPassword);

        QCOMPARE(database_connections(), active_connections);

        // A successful password change must also release its
        // temporary verification connections.
        QVERIFY(session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD).has_value());

        QCOMPARE(database_connections(), active_connections);

        // Existing external handles must remain usable.
        QVERIFY(db.isOpen());

        QCOMPARE(db.connectionName(), connection_name);

        {
            QSqlQuery query(db);

            QVERIFY(query.exec(R"(
                INSERT INTO accounts
                VALUES (
                    'acc_1',
                    'Alice',
                    '2026-01-01',
                    '2026-01-01'
                )
            )"));
        }
    }

    // Session destruction must release the original connection.
    QCOMPARE(database_connections(), initial_connections);

    // Verify that writes through the shared handle were preserved.
    data::VaultSession session(path_);

    QVERIFY(session.unlock(NEW_MASTER_PASSWORD).has_value());

    auto db = session.database();

    QSqlQuery query(db);

    QVERIFY(query.exec("SELECT name FROM accounts"));
    QVERIFY(query.next());

    QCOMPARE(query.value(0).toString(), QString{"Alice"});
    QVERIFY(!query.next());
}

void VaultSessionTest::change_master_password_rekey_failure_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    {
        auto db = session.database();

        QSqlQuery query(db);

        // Enable an unsupported journal mode.
        QVERIFY(query.exec("PRAGMA journal_mode = WAL"));
        QVERIFY(query.next());

        QCOMPARE(query.value(0).toString().toLower(), QString{"wal"});
    }

    const auto connections = database_connections();

    const auto result = session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD);

    QVERIFY(!result);

    QCOMPARE(result.error(), data::ChangeMasterPasswordError::RekeyFailed);

    // Temporary verification connections must be released.
    QCOMPARE(database_connections(), connections);

    // Follow the required cleanup behaviour after a rekey failure.
    session.lock();

    // This particular failure occurs before re-encryption begins.
    const auto new_password_result = session.unlock(NEW_MASTER_PASSWORD);

    QVERIFY(!new_password_result);

    QCOMPARE(new_password_result.error(), data::UnlockVaultError::DecryptionFailed);

    // The original password must remain valid.
    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());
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

// VAULT INFORMATION
void VaultSessionTest::information_unlocked_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    const auto information = session.information();

    const QFileInfo file_info(path_);

    QCOMPARE(information.path, file_info.absoluteFilePath());

    QVERIFY(!information.cipher_version.isEmpty());

    QVERIFY(information.file_size_bytes > 0);

    QCOMPARE(information.file_size_bytes, file_info.size());

    // Verify the reported SQLCipher version independently.
    auto db = session.database();

    QSqlQuery query(db);

    QVERIFY(query.exec("PRAGMA cipher_version"));
    QVERIFY(query.next());

    QCOMPARE(information.cipher_version, query.value(0).toString());
}

void VaultSessionTest::information_locked_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(!session.is_unlocked());

    QVERIFY_THROWS_EXCEPTION(std::logic_error, static_cast<void>(session.information()));

    QVERIFY(!session.is_unlocked());
}

void VaultSessionTest::information_after_unlock_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    const auto initial_information = session.information();

    session.lock();

    // Information must be unavailable while locked.
    QVERIFY_THROWS_EXCEPTION(std::logic_error, static_cast<void>(session.information()));

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    const auto reopened_information = session.information();

    QCOMPARE(reopened_information.path, initial_information.path);

    QCOMPARE(reopened_information.cipher_version, initial_information.cipher_version);

    QCOMPARE(reopened_information.file_size_bytes, QFileInfo(path_).size());

    QVERIFY(reopened_information.file_size_bytes > 0);
}

void VaultSessionTest::information_connection_test() {
    data::VaultSession session(path_);

    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    const auto connections = database_connections();

    // Retrieve information repeatedly.
    const auto first_information = session.information();
    const auto second_information = session.information();

    // Information retrieval must not create additional connections.
    QCOMPARE(database_connections(), connections);

    // The authenticated session must remain available.
    QVERIFY(session.is_unlocked());

    QCOMPARE(first_information.path, second_information.path);

    QCOMPARE(first_information.cipher_version, second_information.cipher_version);

    QCOMPARE(first_information.file_size_bytes, second_information.file_size_bytes);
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

// EXCLUSIVE VAULT ACCESS

void VaultSessionTest::vault_exclusive_access_test() {
    data::VaultSession first_session(path_);
    data::VaultSession second_session(path_);

    QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());

    const auto connections = QSqlDatabase::connectionNames().size();

    // A second session must not unlock the same vault.
    const auto result = second_session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);

    // The original session must remain authenticated.
    QVERIFY(first_session.is_unlocked());
    QVERIFY(!second_session.is_unlocked());

    // Rejecting access must not leak a database connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // Locking the rejected session must not release the owner's lock.
    second_session.lock();

    const auto retry = second_session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!retry);
    QCOMPARE(retry.error(), data::UnlockVaultError::VaultInUse);

    // The original database connection must remain usable.
    auto db = first_session.database();

    QSqlQuery query(db);

    QVERIFY(query.exec("SELECT COUNT(*) FROM accounts"));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toInt(), 0);
}

void VaultSessionTest::vault_lock_released_after_lock_test() {
    data::VaultSession first_session(path_);
    data::VaultSession second_session(path_);

    QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());

    // Confirm that exclusive access has been acquired.
    const auto result = second_session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);

    // End the original authenticated session.
    first_session.lock();

    QVERIFY(!first_session.is_unlocked());

    // Another session must now be able to unlock the vault.
    QVERIFY(second_session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(second_session.is_unlocked());

    // The original session must now be denied access.
    const auto retry = first_session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!retry);
    QCOMPARE(retry.error(), data::UnlockVaultError::VaultInUse);
}

void VaultSessionTest::vault_lock_released_after_destruction_test() {
    const auto connections = QSqlDatabase::connectionNames().size();

    data::VaultSession second_session(path_);

    {
        data::VaultSession first_session(path_);

        QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());

        const auto result = second_session.unlock(TEST_MASTER_PASSWORD);

        QVERIFY(!result);
        QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);
    }

    // Destruction must release both the connection and vault lock.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    QVERIFY(second_session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(second_session.is_unlocked());
}

void VaultSessionTest::vault_lock_released_after_failed_unlock_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession first_session(path_);
    data::VaultSession second_session(path_);

    const auto connections = QSqlDatabase::connectionNames().size();

    // Attempt authentication using an incorrect password.
    const auto result = first_session.unlock(INCORRECT_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::DecryptionFailed);

    QVERIFY(!first_session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // A failed unlock must not retain exclusive access.
    QVERIFY(second_session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(second_session.is_unlocked());

    // Cleaning up the failed session must not affect the new owner.
    first_session.lock();

    QLockFile probe(path_ + ".lock");
    probe.setStaleLockTime(0);

    QVERIFY(!probe.tryLock(0));
    QCOMPARE(probe.error(), QLockFile::LockFailedError);
}

void VaultSessionTest::vault_lock_released_after_failed_creation_test() {
    data::VaultSession first_session(path_);
    data::VaultSession second_session(path_);

    const auto connections = QSqlDatabase::connectionNames().size();

    // Attempt to create a vault with an invalid password.
    const auto result = first_session.create(QString{});

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::InvalidPassword);

    QVERIFY(!first_session.exists());
    QVERIFY(!first_session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // Failed creation must not leave a lock file behind.
    QVERIFY(!QFile::exists(path_ + ".lock"));

    // Another session must be able to create the vault.
    QVERIFY(second_session.create(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(second_session.is_unlocked());
    QVERIFY(QFile::exists(path_ + ".lock"));

    second_session.lock();

    QVERIFY(!QFile::exists(path_ + ".lock"));
}

void VaultSessionTest::create_vault_in_use_test() {
    QLockFile external_lock(path_ + ".lock");

    external_lock.setStaleLockTime(0);

    QVERIFY(external_lock.tryLock(0));

    data::VaultSession session(path_);

    const auto connections = QSqlDatabase::connectionNames().size();

    // The vault does not exist, but another instance owns its lock.
    QVERIFY(!session.exists());

    const auto result = session.create(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::CreateVaultError::VaultInUse);

    // No database should have been created.
    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());
    QVERIFY(!QFile::exists(path_));

    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // Release the independently acquired lock.
    external_lock.unlock();

    // Creation must now succeed.
    QVERIFY(session.create(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::unlock_vault_in_use_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    QLockFile external_lock(path_ + ".lock");

    external_lock.setStaleLockTime(0);

    QVERIFY(external_lock.tryLock(0));

    data::VaultSession session(path_);

    const auto connections = QSqlDatabase::connectionNames().size();

    // Another instance owns the vault lock.
    const auto result = session.unlock(TEST_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);

    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    // Access must be rejected without opening another connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // Releasing the external lock must permit authentication.
    external_lock.unlock();

    QVERIFY(session.unlock(TEST_MASTER_PASSWORD).has_value());

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::password_change_preserves_vault_lock_test() {
    data::VaultSession first_session(path_);
    data::VaultSession second_session(path_);

    QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());

    const auto connections = QSqlDatabase::connectionNames().size();

    // Change the password while retaining the authenticated session.
    QVERIFY(first_session.change_master_password(TEST_MASTER_PASSWORD, NEW_MASTER_PASSWORD).has_value());

    QVERIFY(first_session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connections);

    // A password change must not release exclusive vault access.
    const auto result = second_session.unlock(NEW_MASTER_PASSWORD);

    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);

    QVERIFY(!second_session.is_unlocked());

    // Confirm that the filesystem lock remains held.
    QLockFile probe(path_ + ".lock");

    probe.setStaleLockTime(0);

    QVERIFY(!probe.tryLock(0));
    QCOMPARE(probe.error(), QLockFile::LockFailedError);

    // End the authenticated session.
    first_session.lock();

    // Exclusive access can now transfer to the second session.
    QVERIFY(second_session.unlock(NEW_MASTER_PASSWORD).has_value());

    QVERIFY(second_session.is_unlocked());
}

void VaultSessionTest::vault_exclusive_access_alias_path_test() {
    data::VaultSession first_session(path_);

    QVERIFY(first_session.create(TEST_MASTER_PASSWORD).has_value());

    const QString alias_path = temporary_dir_->filePath("alias.db");

    // Create a symbolic link to the existing vault on Unix.
#ifndef Q_OS_UNIX
    QSKIP("This test requires Unix symbolic link semantics.");
#endif

    QVERIFY(QFile::link(path_, alias_path));

    data::VaultSession second_session(alias_path);

    const auto result = second_session.unlock(TEST_MASTER_PASSWORD);

    // Alternative paths must not bypass exclusive access.
    QVERIFY(!result);
    QCOMPARE(result.error(), data::UnlockVaultError::VaultInUse);

    QVERIFY(first_session.is_unlocked());
    QVERIFY(!second_session.is_unlocked());

    first_session.lock();

    // The alias must become accessible when ownership is released.
    QVERIFY(second_session.unlock(TEST_MASTER_PASSWORD).has_value());
}

QTEST_GUILESS_MAIN(VaultSessionTest)

#include "vault_session_test.moc"
