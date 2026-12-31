#pragma once

namespace data {

enum class CreateVaultError {
    AlreadyExists,
    InvalidPassword,
    DatabaseError,
    VaultInUse
};

enum class UnlockVaultError {
    NotFound,
    AlreadyUnlocked,
    InvalidPassword,
    DecryptionFailed,
    DatabaseError,
    VaultInUse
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
