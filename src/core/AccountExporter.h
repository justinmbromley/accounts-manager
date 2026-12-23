#pragma once

#include "Account.h"

#include <QByteArray>

#include <expected>
#include <span>

namespace core {

enum class CsvExportError {
    UnsupportedCredentialType,
    DuplicateCredentialType,
    InvalidCredentialValue
};

/**
 * @brief Serialises accounts into the native JSON export format.
 *
 * Preserves account information and associated credentials in a
 * versioned JSON document.
 *
 * @warning The exported data contains unencrypted credentials.
 *
 * @param accounts The accounts to serialise.
 * @return A UTF-8 encoded JSON document.
 */
[[nodiscard]] QByteArray export_accounts_to_json(std::span<const Account> accounts);

/**
 * @brief Serialises accounts into a conventional CSV format.
 *
 * Supports one row per account with name, username, email and
 * password columns.
 *
 * Accounts containing unsupported or duplicate credential types
 * cannot be represented in this format.
 *
 * @warning The exported data contains unencrypted credentials.
 *
 * @param accounts The accounts to serialise.
 * @return UTF-8 encoded CSV or an error describing why the accounts
 *         cannot be represented.
 */
[[nodiscard]] std::expected<QByteArray, CsvExportError> export_accounts_to_csv(std::span<const Account> accounts);

} // namespace core
