#include "Account.h"

#include <QDateTime>

namespace core {

// CONSTRUCTORS
Account::Account(QString name, std::vector<Credential> credentials) :
    id_(),
    name_(std::move(name)),
    credentials_(std::move(credentials)),
    created_at_(QDateTime::currentDateTimeUtc()),
    updated_at_(created_at_) {
    Q_ASSERT(!name_.isEmpty());
}

// ACCOUNT RESTORATION
Account Account::restore(AccountId id, QString name, std::vector<Credential> credentials, QDateTime created_at,
                         QDateTime updated_at) {

    return Account{std::move(id), std::move(name), std::move(credentials), std::move(created_at),
                   std::move(updated_at)};
}

// METHODS
void Account::update_details(const QString& name, const std::vector<Credential>& credentials) {
    Q_ASSERT(!name.trimmed().isEmpty());

    // Avoid updating the modification timestamp if nothing has changed.
    if (name_ == name && credentials_ == credentials) {
        return;
    }

    // Replace the account's editable details.
    name_ = name;
    credentials_ = credentials;

    // Update the modification timestamp.
    touch();
}

// PRIVATE METHODS
void Account::touch() noexcept { updated_at_ = QDateTime::currentDateTimeUtc(); }

// Private constructor
Account::Account(AccountId id, QString name, std::vector<Credential> credentials, QDateTime created_at,
                 QDateTime updated_at) :
    id_(std::move(id)),
    name_(std::move(name)),
    credentials_(std::move(credentials)),
    created_at_(std::move(created_at)),
    updated_at_(std::move(updated_at)) {
    Q_ASSERT(!name_.isEmpty());
}

// GETTERS
const AccountId& Account::id() const noexcept { return id_; }
const QString& Account::name() const noexcept { return name_; }
const std::vector<Credential>& Account::credentials() const noexcept { return credentials_; }
const QDateTime& Account::created_at() const noexcept { return created_at_; }
const QDateTime& Account::updated_at() const noexcept { return updated_at_; }

} // namespace core
