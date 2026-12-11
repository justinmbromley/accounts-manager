#include "CredentialValidator.h"
#include "Credential.h"

#include <QString>

#include <algorithm>

namespace core {

bool is_valid_credential(const Credential& credential) {
    // Reject credentials without an assigned type.
    if (credential.type == CredentialType::None) {
        return false;
    }

    // Security questions require both a question and an answer.
    if (credential.type == CredentialType::SecretQA) {
        // Ensure the stored value matches the credential type.
        if (!std::holds_alternative<SecretQA>(credential.value)) {
            return false;
        }

        const auto& qa = std::get<SecretQA>(credential.value);

        // Both fields must contain at least one non-whitespace character.
        return !qa.question.trimmed().isEmpty() && !qa.answer.trimmed().isEmpty();
    }

    // All other credential types require a string value.
    if (!std::holds_alternative<QString>(credential.value)) {
        return false;
    }

    // Reject empty and whitespace-only credential values.
    return !std::get<QString>(credential.value).trimmed().isEmpty();
}

bool are_valid_credentials(const std::vector<Credential>& credentials) {
    // Validate every credential using the individual validation rules.
    // An empty collection is valid because credentials are optional.
    return std::ranges::all_of(credentials, is_valid_credential);
}

} // namespace core
