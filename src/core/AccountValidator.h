#pragma once

#include <QString>

namespace core {

/**
 * Determines whether an account name contains at least
 * one non-whitespace character.
 *
 * @param name The account name to validate.
 * @return True if the account name is valid.
 */
bool is_valid_account_name(const QString& name);

} // namespace core
