
#pragma once

#include <QSqlDatabase>
#include <QString>

#include <stdexcept>

namespace data {

inline constexpr auto DATABASE_FILENAME = "accounts.db";

enum class DatabaseOpenMode {
    ReadWriteCreate,
    ReadWriteExisting,
    ReadOnly
};

class DatabaseDecryptionError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * @brief Opens an encrypted SQLite database connection using SQLCipher.
 *
 * @param path Path to the database file, or ":memory:".
 * @param master_password Master password used to derive the encryption key.
 * @param mode Controls whether the database may be created or modified.
 * @return An open and unlocked database connection.
 * @throws std::invalid_argument If the master password is invalid.
 * @throws DatabaseDecryptionError If the database cannot be decrypted.
 * @throws std::runtime_error If the connection or configuration fails.
 */
QSqlDatabase open_database(const QString& path, const QString& master_password,
                           DatabaseOpenMode mode = DatabaseOpenMode::ReadWriteCreate);

/**
 * @brief Initialises the database schema.
 *
 * @param db The database to initialise.
 * @pre Database must be in an open state.
 * @return True if the schema was successfully initialised.
 */
bool initialise_schema(QSqlDatabase& db);

/**
 * @brief Changes the encryption key of an existing encrypted database.
 *
 * The database must already be unlocked using its existing key.
 * The caller must independently verify the new password afterwards.
 *
 * @param db The open encrypted database connection.
 * @param new_master_password The new encryption password.
 * @pre Database must be writable and already encrypted.
 * @pre No active transactions or outstanding queries.
 * @pre No other connections may be using the database file.
 * @throws std::invalid_argument If the new password is invalid.
 * @throws std::runtime_error If the rekey operation fails.
 */
void rekey_database(QSqlDatabase& db, const QString& new_master_password);

/**
 * @brief Closes a database connection and removes it from Qt's registry.
 *
 * All queries and other references to the database connection must
 * be released before calling this function.
 *
 * @param db The database connection to close and invalidate.
 */
void close_database(QSqlDatabase& db);

} // namespace data
