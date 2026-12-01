#pragma once

#include <QSqlDatabase>
#include <QString>

namespace data {

inline constexpr auto DATABASE_FILENAME = "accounts.db";

/**
 * Opens a SQLite database connection.
 *
 * @param path Path to the database file, or ":memory:".
 * @return An open database connection.
 * @throws std::runtime_error If the connection cannot be opened.
 */
QSqlDatabase open_database(const QString& path);

/**
 * Initialises the database schema.
 *
 * @param db The database to initialise.
 * @pre database must be in an open state.
 * @return True if the schema was successfully initialised, false otherwise.
 */
bool initialise_schema(QSqlDatabase& db);

} // namespace data
