#pragma once

#include <QSqlDatabase>
#include <QString>

namespace data {

class VaultSession {
public:
    explicit VaultSession(const QString& path);
    ~VaultSession();

    // Prevent multiple sessions from owning the same connection.
    VaultSession(const VaultSession&) = delete;
    VaultSession& operator=(const VaultSession&) = delete;

    VaultSession(VaultSession&&) = delete;
    VaultSession& operator=(VaultSession&&) = delete;

    // Vault lifecycle.
    void create(const QString& master_password);
    void unlock(const QString& master_password);
    void lock();

    // Vault state.
    [[nodiscard]] bool exists() const;
    [[nodiscard]] bool is_unlocked() const;

private:
    QString path_;
    QSqlDatabase db_;
};

} // namespace data
