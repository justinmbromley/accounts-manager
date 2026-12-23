#pragma once

#include "Account.h"

#include <QByteArray>

#include <span>

namespace core {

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

} // namespace core
