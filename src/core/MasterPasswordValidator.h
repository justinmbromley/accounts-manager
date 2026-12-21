#pragma once

#include <QString>

namespace core {

/**
 * @brief Checks whether a master password has a supported format.
 *
 * Rejects empty passwords, embedded null characters and
 * SQLCipher raw key prefixes.
 *
 * Does not enforce password strength or modify whitespace.
 *
 * @param password The master password to validate.
 * @return True if the password is valid, false otherwise.
 */
[[nodiscard]] bool is_valid_master_password(const QString& password);

} // namespace core
