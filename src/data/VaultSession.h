#pragma once

#include "VaultErrors.h"
#include "VaultInfo.h"

#include <QLockFile>
#include <QSqlDatabase>
#include <QString>
#include <memory>

#include <expected>

namespace data {

/**
 * @brief Manages the lifecycle of an encrypted database vault.
 *
 * Responsible for creating, unlocking and locking a vault,
 * as well as managing the lifetime of its database connection.
 *
 * Each session is associated with a single vault file.
 * Sessions cannot be copied or moved to prevent accidental
 * sharing of database connection ownership.
 */
class VaultSession {
public:
    /**
     * @brief Constructs a locked vault session.
     *
     * Does not create or open the underlying database.
     *
     * @param path File path of the encrypted vault database.
     */
    explicit VaultSession(const QString& path);

    /**
     * @brief Destroys the session and releases database resources.
     *
     * Locks the vault if it is currently unlocked.
     * Does not delete the underlying vault file.
     */
    ~VaultSession();

    // Prevent duplication or transfer of connection ownership.
    VaultSession(const VaultSession&) = delete;
    VaultSession& operator=(const VaultSession&) = delete;

    VaultSession(VaultSession&&) = delete;
    VaultSession& operator=(VaultSession&&) = delete;

    /**
     * @brief Creates and unlocks a new encrypted vault.
     *
     * Initialises the database schema using the supplied master
     * password. An existing vault must not be overwritten.
     *
     * @param master_password Password used to encrypt the vault.
     * @return Success, or a CreateVaultError describing the failure.
     */
    [[nodiscard]]
    std::expected<void, CreateVaultError> create(const QString& master_password);

    /**
     * @brief Unlocks an existing encrypted vault.
     *
     * Opens the database and verifies that it can be decrypted
     * using the supplied master password.
     *
     * A failed unlock leaves a previously locked session locked.
     * Does not create a vault if one does not exist.
     *
     * @param master_password Password used to decrypt the vault.
     * @return Success, or an UnlockVaultError describing the failure.
     */
    [[nodiscard]]
    std::expected<void, UnlockVaultError> unlock(const QString& master_password);

    /**
     * @brief Changes the master password of an unlocked vault.
     *
     * Verifies the current password before re-encrypting the
     * database using the replacement password.
     *
     * The caller must prevent concurrent database access and
     * ensure that no transactions or queries are active.
     *
     * If rekeying or subsequent verification fails, the caller
     * must release external database handles and lock the vault
     * before performing further database operations.
     *
     * @param current_password The existing master password.
     * @param new_password The replacement master password.
     * @return Success, or a ChangeMasterPasswordError describing
     *         the failure.
     */
    [[nodiscard]]
    std::expected<void, ChangeMasterPasswordError> change_master_password(const QString& current_password,
                                                                          const QString& new_password);

    /**
     * @brief Locks the vault and releases its database connection.
     *
     * Does not delete or modify the stored vault contents.
     * Has no effect if the vault is already locked.
     */
    void lock();

    /**
     * @brief Checks whether the vault file exists.
     *
     * Does not verify whether the file is a valid encrypted database.
     *
     * @return True if the vault file exists, otherwise false.
     */
    [[nodiscard]] bool exists() const;

    /**
     * @brief Checks whether the vault is currently unlocked.
     *
     * @return True if the session has an open database connection,
     *         otherwise false.
     */
    [[nodiscard]] bool is_unlocked() const;

    /**
     * @brief Retrieves information about the unlocked vault.
     *
     * @return Vault location, SQLCipher version and database file size.
     * @throws std::logic_error If the vault is locked.
     * @throws std::runtime_error If information retrieval fails.
     */
    [[nodiscard]] VaultInfo information() const;

    /**
     * @brief Returns a handle to the unlocked vault's database connection.
     *
     * The returned handle shares the existing database connection rather
     * than opening a new connection. All external handles and queries
     * must be released before locking the vault.
     *
     * @return A handle to the unlocked database connection.
     * @throws std::logic_error If the vault is locked.
     */
    [[nodiscard]] QSqlDatabase database() const;

private:
    /**
     * @brief Acquires exclusive access to the vault file.
     *
     * Resolves alternative paths to the same vault and attempts
     * to acquire its filesystem lock without waiting.
     *
     * @return NoError on success, or a QLockFile error
     *         describing why exclusive access could not be acquired.
     */
    [[nodiscard]]
    QLockFile::LockError acquire_vault_lock();

    bool verify_password(const QString& password) const;

    QString path_; ///< File path of the vault database.

    /// Exclusive filesystem lock held throughout an unlocked session.
    std::unique_ptr<QLockFile> vault_lock_;

    QSqlDatabase db_; ///< Database connection owned by the session.
};

} // namespace data
