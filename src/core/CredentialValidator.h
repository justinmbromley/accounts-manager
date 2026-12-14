#pragma once

#include "Credential.h"

#include <vector>

namespace core {

/**
 * Determines whether an individual credential satisfies
 * the domain validation rules.
 *
 * @param credential The credential to validate.
 * @return True if the credential is valid.
 */
[[nodiscard]]
bool is_valid_credential(const Credential& credential);

/**
 * Determines whether every credential in a collection
 * satisfies the domain validation rules.
 *
 * An empty collection is considered valid.
 *
 * @param credentials The credentials to validate.
 * @return True if every credential is valid.
 */
[[nodiscard]]
bool are_valid_credentials(const std::vector<Credential>& credentials);

} // namespace core
