#include "VaultSession.h"

#include <stdexcept>

namespace data {

VaultSession::VaultSession(const QString& path) :
    path_(path) {}

VaultSession::~VaultSession() {
    // TODO: Release database resources.
}

void VaultSession::create(const QString& master_password) {
    // TODO: Create and initialise an encrypted vault.
    (void)master_password;

    throw std::logic_error("Not implemented");
}

void VaultSession::unlock(const QString& master_password) {
    // TODO: Open an existing encrypted vault.
    (void)master_password;

    throw std::logic_error("Not implemented");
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
