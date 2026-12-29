#include "Database.h"
#include "MasterPasswordValidator.h"

#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QVariant>

#include <stdexcept>

namespace data {

namespace {

QString escape_password(const QString& password) {
    QString escaped_password = password;

    escaped_password.replace("'", "''");

    return escaped_password;
}

} // namespace

QSqlDatabase open_database(const QString& path, const QString& master_password, DatabaseOpenMode mode) {

    if (!core::is_valid_master_password(master_password)) {
        throw std::invalid_argument("Invalid master password");
    }

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());

    try {
        // Configure the database opening mode.
        switch (mode) {
        case DatabaseOpenMode::ReadWriteCreate:
            db.setDatabaseName(path);
            break;

        case DatabaseOpenMode::ReadWriteExisting: {
            // SQLite's URI mode=rw prevents database creation.
            QUrl url = QUrl::fromLocalFile(QFileInfo(path).absoluteFilePath());

            QUrlQuery parameters;
            parameters.addQueryItem("mode", "rw");

            url.setQuery(parameters);

            db.setConnectOptions("QSQLITE_OPEN_URI");
            db.setDatabaseName(url.toString(QUrl::FullyEncoded));

            break;
        }

        case DatabaseOpenMode::ReadOnly:
            db.setConnectOptions("QSQLITE_OPEN_READONLY");
            db.setDatabaseName(path);
            break;
        }

        // Open the configured database connection.
        if (!db.open()) {
            throw std::runtime_error(db.lastError().text().toStdString());
        }

        QSqlQuery query(db);

        // Verify that SQLCipher is available.
        if (!query.exec("PRAGMA cipher_version") || !query.next() || query.value(0).toString().isEmpty()) {

            throw std::runtime_error("SQLCipher is not available");
        }

        query.finish();

        // Configure the database encryption key.
        if (!query.exec("PRAGMA key = '" + escape_password(master_password) + "'")) {

            throw std::runtime_error("Failed to configure encryption key");
        }

        // Verify that the database can be decrypted.
        if (!query.exec("SELECT COUNT(*) FROM sqlite_master") || !query.next()) {

            throw DatabaseDecryptionError("Incorrect master password or invalid database");
        }

        query.finish();

        // Enable foreign key enforcement for this connection.
        if (!query.exec("PRAGMA foreign_keys = ON")) {
            throw std::runtime_error("Failed to enable foreign keys");
        }

        // Verify that foreign key enforcement is enabled.
        if (!query.exec("PRAGMA foreign_keys")) {
            throw std::runtime_error("Failed to query foreign keys");
        }

        if (!query.next() || query.value(0).toInt() != 1) {
            throw std::runtime_error("Foreign keys are not enabled");
        }

        return db;

    } catch (...) {
        close_database(db);
        throw;
    }
}

bool initialise_schema(QSqlDatabase& db) {
    if (!db.isOpen()) {
        qWarning() << "Database is not open";
        return false;
    }

    // Assure that schema is atomic
    if (!db.transaction()) {
        qWarning() << "Failed to begin transaction:" << db.lastError().text();
        return false;
    }

    QSqlQuery query(db);

    // Create accounts table if one does not already exist
    if (!query.exec(R"(
        CREATE TABLE IF NOT EXISTS accounts (
            id TEXT PRIMARY KEY NOT NULL,
            name TEXT NOT NULL,
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        )
    )")) {
        db.rollback();
        return false;
    }

    // Create credentials table if one does not already exist.
    if (!query.exec(R"(
        CREATE TABLE IF NOT EXISTS credentials (
            id TEXT PRIMARY KEY NOT NULL,
            account_id TEXT NOT NULL,
            type TEXT NOT NULL,
            value TEXT NOT NULL,
            position INTEGER NOT NULL CHECK (position >= 0),

            FOREIGN KEY (account_id)
                REFERENCES accounts(id)
                ON DELETE CASCADE,

            UNIQUE (account_id, position)
        )
    )")) {
        db.rollback();
        return false;
    }

    // Creates a quick lookup between accounts and credentials
    if (!query.exec(R"(
        CREATE INDEX IF NOT EXISTS idx_credentials_account_id
        ON credentials(account_id)
    )")) {
        db.rollback();
        return false;
    }

    // Rollback if the commit fails
    if (!db.commit()) {
        // Reason for failure
        qWarning() << "Commit failed: " << db.lastError().text();
        db.rollback();
        return false;
    }

    return true;
}

void rekey_database(QSqlDatabase& db, const QString& new_master_password) {
    // Validate the replacement master password.
    if (!core::is_valid_master_password(new_master_password)) {
        throw std::invalid_argument("Invalid new master password");
    }

    // Rekeying requires an open database connection.
    if (!db.isOpen()) {
        throw std::runtime_error("Database is not open");
    }

    // Rekeying requires a writable database connection.
    if (db.connectOptions().contains("QSQLITE_OPEN_READONLY")) {
        throw std::runtime_error("Database is read-only");
    }

    QSqlQuery query(db);

    // Verify that SQLCipher is available.
    if (!query.exec("PRAGMA cipher_version") || !query.next() || query.value(0).toString().isEmpty()) {
        throw std::runtime_error("SQLCipher is not available");
    }

    query.finish();

    // Determine the current database journal mode.
    if (!query.exec("PRAGMA journal_mode") || !query.next()) {
        throw std::runtime_error("Failed to determine database journal mode");
    }

    const QString journal_mode = query.value(0).toString().toLower();

    query.finish();

    // Restrict rekeying to persistent rollback journal modes.
    if (journal_mode != "delete" && journal_mode != "truncate" && journal_mode != "persist") {
        throw std::runtime_error("Unsupported journal mode for rekeying");
    }

    // Re-encrypt the database using the replacement master password.
    if (!query.exec("PRAGMA rekey = '" + escape_password(new_master_password) + "'")) {
        throw std::runtime_error("Failed to change database encryption key");
    }

    // Check the result reported by SQLCipher.
    if (!query.next() || query.value(0).toString() != "ok") {
        throw std::runtime_error("Database rekeying did not report success");
    }

    // Complete the statement and check for deferred errors.
    while (query.next()) {
    }

    if (query.lastError().isValid()) {
        throw std::runtime_error("Failed to complete database rekeying");
    }

    query.finish();
}

void close_database(QSqlDatabase& db) {
    const QString connection_name = db.connectionName();

    db.close();
    db = QSqlDatabase{};

    QSqlDatabase::removeDatabase(connection_name);
}

} // namespace data
