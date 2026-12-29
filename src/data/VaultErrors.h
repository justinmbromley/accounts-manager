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

enum class ChangeMasterPasswordError {
    VaultLocked,
    InvalidCurrentPassword,
    IncorrectCurrentPassword,
    InvalidNewPassword,
    PasswordUnchanged,
    DatabaseError,
    RekeyFailed,
    VerificationFailed
};

} // namespace data
