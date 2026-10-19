#pragma once

#include <QSqlDatabase>
#include <QString>

namespace data {

inline constexpr auto DATABASE_FILENAME = "accounts.db";

QSqlDatabase open_database(const QString& path);
bool initialise_schema(QSqlDatabase& db);

} // namespace data
