#pragma once

#include "Account.h"

#include <QByteArray>

#include <expected>
#include <vector>

namespace core {

enum class JsonImportError {
    InvalidJson,
    InvalidFormat,
    UnsupportedVersion,
    InvalidAccount,
    InvalidCredential,
    InvalidTimestamp
};

enum class CsvImportError {
    InvalidHeader,
    InvalidRecord,
    InvalidAccount,
    InvalidCredential
};

/**
 * @brief Deserialises accounts from the native JSON export format.
 *
 * Validates the document format, version, account information
 * and associated credentials.
 *
 * Imported accounts and credentials receive new identities.
 *
 * @param data The UTF-8 encoded JSON document.
 * @return Imported accounts or an error describing why the
 *         document could not be imported.
 */
[[nodiscard]] std::expected<std::vector<Account>, JsonImportError> import_accounts_from_json(const QByteArray& data);

/**
 * @brief Deserialises accounts from a conventional CSV format.
 *
 * Supports one row per account with name, username, email and
 * password columns.
 *
 * Imported accounts and credentials receive new identities.
 *
 * @param data The UTF-8 encoded CSV document.
 * @return Imported accounts or an error describing why the
 *         document could not be imported.
 */
[[nodiscard]] std::expected<std::vector<Account>, CsvImportError> import_accounts_from_csv(const QByteArray& data);

} // namespace core
