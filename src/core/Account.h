#pragma once

#include "Credential.h"
#include "ids/EntityIds.h"

#include <QDateTime>
#include <QString>
#include <qdatetime.h>
#include <vector>

namespace core {

class Account {
public:
    // CONSTRUCTORS
    explicit Account(QString name, std::vector<Credential> credentials = {});

    // Restoring an account
    static Account restore(AccountId id, QString name, std::vector<Credential> credentials, QDateTime created_at,
                           QDateTime updated_at);

    // METHODS
    // Update account details
    void update_details(const QString& name, const std::vector<Credential>& creentials);

    // Getters
    const AccountId& id() const noexcept;
    const QString& name() const noexcept;
    const std::vector<Credential>& credentials() const noexcept;
    const QDateTime& created_at() const noexcept;
    const QDateTime& updated_at() const noexcept;

    // Operators
    bool operator==(const Account& other) const = default;

private:
    Account(AccountId id, QString name, std::vector<Credential> credentials, QDateTime created_at,
            QDateTime updated_at);

    void touch() noexcept;

    AccountId id_;
    QString name_;
    std::vector<Credential> credentials_;
    QDateTime created_at_;
    QDateTime updated_at_;
};

} // namespace core
