#include "AccountValidator.h"

namespace core {

bool is_valid_account_name(const QString& name) {
    // An account name must contain at least one non-whitespace character.
    return !name.trimmed().isEmpty();
}

} // namespace core
