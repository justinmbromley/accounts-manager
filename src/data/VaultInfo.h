#pragma once

#include <QString>
#include <QtTypes>

namespace data {

/**
 * @brief Describes an encrypted vault and its storage information.
 *
 * Contains non-secret metadata about the vault.
 * Does not contain passwords or encryption keys.
 */
struct VaultInfo {
    QString path;
    QString cipher_version;
    qint64 file_size_bytes = 0;
};

} // namespace data
