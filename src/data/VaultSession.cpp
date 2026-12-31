#include "VaultSession.h"
#include "Database.h"
#include "MasterPasswordValidator.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#include <QSqlQuery>
#include <QVariant>

#include <stdexcept>

namespace data {

namespace {

QString normalise_vault_path(const QString& path) {
    if (path.isEmpty() || path == ":memory:") {
        return {};
    }

    const QFileInfo file_info(path);

    // Resolve existing files, including symbolic links.
    const QString canonical_path = file_info.canonicalFilePath();

    if (!canonical_path.isEmpty()) {
        return canonical_path;
    }

    // Reject unresolved existing files and dangling symbolic links.
    if (file_info.exists() || file_info.isSymLink()) {
        return {};
    }

    // A new vault does not yet have a canonical file path.
    // Resolve its parent directory instead.
    const QFileInfo parent_info(file_info.absolutePath());

    if (!parent_info.isDir()) {
        return {};
    }

    const QString canonical_parent = parent_info.canonicalFilePath();

    if (canonical_parent.isEmpty() || file_info.fileName().isEmpty()) {
        return {};
    }

    return QDir(canonical_parent).filePath(file_info.fileName());
}

} // namespace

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

    // Acquire exclusive access before creating the vault.
    const auto lock_error = acquire_vault_lock();

    if (lock_error == QLockFile::LockFailedError) {
        return std::unexpected(CreateVaultError::VaultInUse);
    }

    if (lock_error != QLockFile::NoError) {
        return std::unexpected(CreateVaultError::DatabaseError);
    }

    // Release exclusive access if creation fails.
    auto release_on_failure = qScopeGuard([this] { lock(); });

    // Recheck existence after acquiring exclusive access.
    if (exists()) {
        return std::unexpected(CreateVaultError::AlreadyExists);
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

    // Remove the incomplete vault while exclusive access is held.
    auto remove_on_failure = qScopeGuard([this] {
        if (db_.isValid()) {
            close_database(db_);
        }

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

    // Preserve the file, connection and exclusive vault lock.
    remove_on_failure.dismiss();
    release_on_failure.dismiss();

    return {};
}

std::expected<void, UnlockVaultError> VaultSession::unlock(const QString& master_password) {
    // Prevent replacing an active connection.
    if (is_unlocked()) {
        return std::unexpected(UnlockVaultError::AlreadyUnlocked);
    }

    // Unlocking must not create a new vault.
    if (!exists()) {
        return std::unexpected(UnlockVaultError::NotFound);
    }

    // Acquire exclusive access before opening the database.
    const auto lock_error = acquire_vault_lock();

    if (lock_error == QLockFile::LockFailedError) {
        return std::unexpected(UnlockVaultError::VaultInUse);
    }

    if (lock_error != QLockFile::NoError) {
        return std::unexpected(UnlockVaultError::DatabaseError);
    }

    // Release database resources and exclusive access on failure.
    auto cleanup = qScopeGuard([this] { lock(); });

    // Recheck existence after acquiring exclusive access.
    if (!exists()) {
        return std::unexpected(UnlockVaultError::NotFound);
    }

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

    // Preserve the connection and exclusive vault lock.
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
    // Close the encrypted database connection first.
    if (db_.isValid()) {
        close_database(db_);
    }

    // Release exclusive access after closing the database.
    vault_lock_.reset();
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
QLockFile::LockError VaultSession::acquire_vault_lock() {
    // Prevent recursively acquiring an existing session lock.
    if (vault_lock_) {
        return QLockFile::LockFailedError;
    }

    // Resolve the vault path before determining its lock filename.
    const QString normalised_path = normalise_vault_path(path_);

    if (normalised_path.isEmpty()) {
        return QLockFile::UnknownError;
    }

    // Construct a lock associated with this specific vault.
    auto lock_file = std::make_unique<QLockFile>(normalised_path + ".lock");

    // Vaults may remain unlocked for extended periods.
    lock_file->setStaleLockTime(0);

    // Reject concurrent access without blocking the application.
    if (!lock_file->tryLock(0)) {
        return lock_file->error();
    }

    // Use the same resolved path for subsequent database operations.
    path_ = normalised_path;

    // Transfer ownership of the acquired lock to the session.
    vault_lock_ = std::move(lock_file);

    return QLockFile::NoError;
}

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
