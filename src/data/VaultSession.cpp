#include "VaultSession.h"
#include "Database.h"
#include "MasterPasswordValidator.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QSqlQuery>
#include <QVariant>

#include <stdexcept>

namespace data {

VaultSession::VaultSession(const QString& path) :
    path_(path) {}

VaultSession::~VaultSession() { lock(); }

std::expected<void, CreateVaultError> VaultSession::create(const QString& master_password) {
    // Prevent overwriting an existing vault.
    if (exists() || is_unlocked()) {
        return std::unexpected(CreateVaultError::AlreadyExists);
    }

    // A vault must be backed by a persistent database file.
    if (path_.isEmpty() || path_ == ":memory:") {
        return std::unexpected(CreateVaultError::DatabaseError);
    }

    // Reserve a new file without overwriting an existing one.
    QFile file(path_);

    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        if (exists()) {
            return std::unexpected(CreateVaultError::AlreadyExists);
        }

        return std::unexpected(CreateVaultError::DatabaseError);
    }

    file.close();

    // Remove the incomplete vault if creation fails.
    auto cleanup = qScopeGuard([this] {
        lock();

        if (!QFile::remove(path_)) {
            qWarning() << "Failed to remove incomplete vault";
        }
    });

    try {
        // Open the encrypted database.
        db_ = open_database(path_, master_password);

        // Create the required database tables.
        if (!initialise_schema(db_)) {
            return std::unexpected(CreateVaultError::DatabaseError);
        }

    } catch (const std::invalid_argument&) {
        return std::unexpected(CreateVaultError::InvalidPassword);

    } catch (const std::runtime_error&) {
        return std::unexpected(CreateVaultError::DatabaseError);
    }

    // Creation succeeded. Preserve the file and connection.
    cleanup.dismiss();

    return {};
}

std::expected<void, UnlockVaultError> VaultSession::unlock(const QString& master_password) {
    // Prevent replacing an active connection.
    if (is_unlocked()) {
        return std::unexpected(UnlockVaultError::AlreadyUnlocked);
    }

    // Unlocking must not intentionally create a new vault.
    if (!exists()) {
        return std::unexpected(UnlockVaultError::NotFound);
    }

    auto cleanup = qScopeGuard([this] { lock(); });

    try {
        // Open and verify the encrypted database.
        db_ = open_database(path_, master_password, DatabaseOpenMode::ReadWriteExisting);

        // Verify that the database contains the vault schema.
        const auto tables = db_.tables();

        if (!tables.contains("accounts") || !tables.contains("credentials")) {
            return std::unexpected(UnlockVaultError::DatabaseError);
        }

    } catch (const std::invalid_argument&) {
        return std::unexpected(UnlockVaultError::InvalidPassword);

    } catch (const DatabaseDecryptionError&) {
        return std::unexpected(UnlockVaultError::DecryptionFailed);

    } catch (const std::runtime_error&) {
        return std::unexpected(UnlockVaultError::DatabaseError);
    }

    // Unlock succeeded. Preserve the open connection.
    cleanup.dismiss();

    return {};
}

std::expected<void, ChangeMasterPasswordError> VaultSession::change_master_password(const QString& current_password,
                                                                                    const QString& new_password) {
    // Password changes require an authenticated vault.
    if (!is_unlocked()) {
        return std::unexpected(ChangeMasterPasswordError::VaultLocked);
    }

    // Validate the supplied current password.
    if (!core::is_valid_master_password(current_password)) {
        return std::unexpected(ChangeMasterPasswordError::InvalidCurrentPassword);
    }

    // Validate the replacement password.
    if (!core::is_valid_master_password(new_password)) {
        return std::unexpected(ChangeMasterPasswordError::InvalidNewPassword);
    }

    // Reject unnecessary password changes.
    if (current_password == new_password) {
        return std::unexpected(ChangeMasterPasswordError::PasswordUnchanged);
    }

    // Authenticate the supplied current password.
    try {
        if (!verify_password(current_password)) {
            return std::unexpected(ChangeMasterPasswordError::IncorrectCurrentPassword);
        }

    } catch (const std::runtime_error&) {
        return std::unexpected(ChangeMasterPasswordError::DatabaseError);
    }

    // Re-encrypt the database using the replacement password.
    try {
        rekey_database(db_, new_password);

    } catch (const std::runtime_error&) {
        return std::unexpected(ChangeMasterPasswordError::RekeyFailed);
    }

    // Verify the resulting encryption state independently.
    try {
        // The replacement password must decrypt the vault.
        if (!verify_password(new_password)) {
            return std::unexpected(ChangeMasterPasswordError::VerificationFailed);
        }

        // The previous password must no longer decrypt the vault.
        if (verify_password(current_password)) {
            return std::unexpected(ChangeMasterPasswordError::VerificationFailed);
        }

    } catch (const std::runtime_error&) {
        return std::unexpected(ChangeMasterPasswordError::VerificationFailed);
    }

    return {};
}

void VaultSession::lock() {
    // Locking an already locked vault has no effect.
    if (!db_.isValid()) {
        return;
    }

    close_database(db_);
}

bool VaultSession::exists() const { return QFile::exists(path_); }

bool VaultSession::is_unlocked() const { return db_.isOpen(); }

VaultInfo VaultSession::information() const {
    // Information retrieval requires an unlocked vault.
    if (!is_unlocked()) {
        throw std::logic_error("Vault is locked");
    }

    // Retrieve the installed SQLCipher version.
    QSqlQuery query(db_);

    if (!query.exec("PRAGMA cipher_version") || !query.next()) {
        throw std::runtime_error("Failed to retrieve SQLCipher version");
    }

    const QString cipher_version = query.value(0).toString();

    if (cipher_version.isEmpty()) {
        throw std::runtime_error("Invalid SQLCipher version");
    }

    query.finish();

    // Retrieve information about the underlying vault file.
    const QFileInfo file_info(path_);

    if (!file_info.exists() || !file_info.isFile()) {
        throw std::runtime_error("Vault file is unavailable");
    }

    // Return non-secret vault metadata.
    return VaultInfo{
        .path = file_info.absoluteFilePath(), .cipher_version = cipher_version, .file_size_bytes = file_info.size()};
}

QSqlDatabase VaultSession::database() const {
    // Prevent access to the database while the vault is locked.
    if (!is_unlocked()) {
        throw std::logic_error("Vault is locked");
    }

    // Return a handle to the existing unlocked database connection.
    return db_;
}

// PRIVATE
bool VaultSession::verify_password(const QString& password) const {
    try {
        // Open an independent read-only connection.
        auto verification_db = open_database(path_, password, DatabaseOpenMode::ReadOnly);

        // Release the temporary connection on every exit path.
        const auto cleanup = qScopeGuard([&verification_db] { close_database(verification_db); });

        // Verify that the decrypted database contains the vault schema.
        const auto tables = verification_db.tables();

        if (!tables.contains("accounts") || !tables.contains("credentials")) {
            throw std::runtime_error("Invalid vault schema");
        }

        return true;

    } catch (const DatabaseDecryptionError&) {
        // The supplied password could not decrypt the vault.
        return false;
    }
}

} // namespace data
