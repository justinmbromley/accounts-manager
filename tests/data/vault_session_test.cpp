#include "Database.h"
#include "VaultSession.h"

#include <QFile>
#include <QScopeGuard>
#include <QSqlDatabase>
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

    QVERIFY_THROWS_NO_EXCEPTION(session.create(TEST_MASTER_PASSWORD));

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
    QVERIFY(QFile::exists(path_));
}

void VaultSessionTest::create_vault_initialises_schema_test() {
    {
        data::VaultSession session(path_);

        QVERIFY_THROWS_NO_EXCEPTION(session.create(TEST_MASTER_PASSWORD));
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
    QVERIFY_THROWS_EXCEPTION(std::runtime_error, session.create(INCORRECT_PASSWORD));

    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    // Verify the existing vault remains accessible.
    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::create_vault_invalid_path_test() {
    const QString invalid_path = temporary_dir_->filePath("nonexistent/vault.db");

    const auto connection_count = QSqlDatabase::connectionNames().size();

    data::VaultSession session(invalid_path);

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, session.create(TEST_MASTER_PASSWORD));

    QVERIFY(!session.exists());
    QVERIFY(!session.is_unlocked());

    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);
}

// VAULT UNLOCKING

void VaultSessionTest::unlock_vault_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    QVERIFY(!session.is_unlocked());

    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

    QVERIFY(session.exists());
    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::unlock_incorrect_password_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, session.unlock(INCORRECT_PASSWORD));

    // A failed unlock must leave the vault locked.
    QVERIFY(session.exists());
    QVERIFY(!session.is_unlocked());

    // No database connection should have been leaked.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // A subsequent correct unlock must still succeed.
    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

    QVERIFY(session.is_unlocked());
}

void VaultSessionTest::unlock_nonexistent_vault_test() {
    data::VaultSession session(path_);

    const auto connection_count = QSqlDatabase::connectionNames().size();

    QVERIFY_THROWS_EXCEPTION(std::runtime_error, session.unlock(TEST_MASTER_PASSWORD));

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

    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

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

    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

    QVERIFY(session.is_unlocked());

    QVERIFY_THROWS_NO_EXCEPTION(session.lock());

    QVERIFY(!session.is_unlocked());

    QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

    QVERIFY(session.is_unlocked());
}

// RESOURCE MANAGEMENT

void VaultSessionTest::vault_session_destruction_test() {
    QVERIFY_THROWS_NO_EXCEPTION(create_existing_vault());

    const auto connection_count = QSqlDatabase::connectionNames().size();

    {
        data::VaultSession session(path_);

        QVERIFY_THROWS_NO_EXCEPTION(session.unlock(TEST_MASTER_PASSWORD));

        QVERIFY(session.is_unlocked());

        QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count + 1);
    }

    // Destruction must automatically release the connection.
    QCOMPARE(QSqlDatabase::connectionNames().size(), connection_count);

    // Destruction must not delete the vault.
    QVERIFY(QFile::exists(path_));
}

QTEST_GUILESS_MAIN(VaultSessionTest)

#include "vault_session_test.moc"
