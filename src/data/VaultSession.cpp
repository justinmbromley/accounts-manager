#include "VaultSession.h"

#include <stdexcept>

namespace data {

VaultSession::VaultSession(const QString& path) :
    path_(path) {}

VaultSession::~VaultSession() {
    // TODO: Release database resources.
}

std::expected<void, CreateVaultError> VaultSession::create(const QString& master_password) {
    (void)master_password;

    return std::unexpected(CreateVaultError::DatabaseError);
}

std::expected<void, UnlockVaultError> VaultSession::unlock(const QString& master_password) {
    (void)master_password;

    return std::unexpected(UnlockVaultError::DatabaseError);
}

void VaultSession::lock() {
    // TODO: Close the database connection.
}

bool VaultSession::exists() const {
    // TODO: Check whether the vault file exists.
    return false;
}

bool VaultSession::is_unlocked() const {
    // TODO: Check whether the database is open.
    return false;
}

} // namespace data
