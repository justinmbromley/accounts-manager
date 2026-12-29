#include "VaultSession.h"
#include "Database.h"

#include <QDebug>
#include <QFile>
#include <QScopeGuard>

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
        db_ = open_database(path_, master_password);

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

std::expected<void, ChangeMasterPasswordError>
VaultSession::change_master_password(const QString& /* current_password */, const QString& /* new_password */) {

    return std::unexpected(ChangeMasterPasswordError::DatabaseError);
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

QSqlDatabase VaultSession::database() const {
    // Prevent access to the database while the vault is locked.
    if (!is_unlocked()) {
        throw std::logic_error("Vault is locked");
    }

    // Return a handle to the existing unlocked database connection.
    return db_;
}

} // namespace data
