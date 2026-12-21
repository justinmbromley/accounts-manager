#pragma once

#include <QSqlDatabase>
#include <QString>
#include <stdexcept>

namespace data {

inline constexpr auto DATABASE_FILENAME = "accounts.db";

class DatabaseDecryptionError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

/**
 * @brief Opens an encrypted SQLite database connection using SQLCipher.
 *
 * @param path Path to the database file, or ":memory:".
 * @param master_password Master password used to derive the encryption key.
 * @return An open and unlocked database connection.
 * @throws std::invalid_argument If the master password is invalid.
 * @throws DatabaseDecryptionError If the database cannot be decrypted.
 * @throws std::runtime_error If the connection or database configuration fails.
 */
QSqlDatabase open_database(const QString& path, const QString& master_password);

/**
 * Initialises the database schema.
 *
 * @param db The database to initialise.
 * @pre database must be in an open state.
 * @return True if the schema was successfully initialised, false otherwise.
 */
bool initialise_schema(QSqlDatabase& db);

/**
 * Closes a database connection and removes it from Qt's connection registry.
 *
 * All queries and other references to the database connection must
 * be released before calling this function.
 *
 * @param db The database connection to close and invalidate.
 */
void close_database(QSqlDatabase& db);

} // namespace data
