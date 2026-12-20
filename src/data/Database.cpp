#include "Database.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <stdexcept>

namespace data {

QSqlDatabase open_database(const QString& path, const QString& master_password) {
    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(path);

    if (!db.open()) {
        throw std::runtime_error(db.lastError().text().toStdString());
    }

    // Foreign key enforcement is configured per connection.
    QSqlQuery query(db);

    // Reject a foregin key if it doesn't exist
    if (!query.exec("PRAGMA foreign_keys = ON")) {
        throw std::runtime_error("Failed to enable foreign keys");
    }

    // Ask for the actual setting
    if (!query.exec("PRAGMA foreign_keys")) {
        throw std::runtime_error("Failed to query foreign keys");
    }

    // Read the result of whether they are enabled or not
    if (!query.next() || query.value(0).toInt() != 1) {
        throw std::runtime_error("Foreign keys are not enabled");
    }

    return db;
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

void close_database(QSqlDatabase& db) {
    // TODO: Close and remove the database connection.
    (void)db;
}

} // namespace data
