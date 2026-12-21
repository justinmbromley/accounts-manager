#pragma once

namespace data {

enum class CreateVaultError {
    AlreadyExists,
    InvalidPassword,
    DatabaseError
};

enum class UnlockVaultError {
    NotFound,
    AlreadyUnlocked,
    InvalidPassword,
    DecryptionFailed,
    DatabaseError
};

} // namespace data
