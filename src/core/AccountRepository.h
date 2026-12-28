#pragma once

#include "Account.h"
#include "AccountErrors.h"
#include "AccountSummary.h"
#include "ids/EntityIds.h"

#include <QByteArray>
#include <QString>

#include <expected>
#include <optional>
#include <span>
#include <vector>

namespace core {

class AccountRepository {
public:
    virtual ~AccountRepository() = default;

    // CREATE
    virtual std::expected<void, CreateAccountError> add(const Account& account) = 0;

    // Inserts all accounts atomically.
    // If any insertion fails, the repository remains unchanged.
    // An empty collection succeeds without modifying the repository.
    virtual std::expected<void, CreateAccountError> add_many(std::span<const Account> accounts) = 0;

    // RETRIEVE
    virtual std::optional<Account> find_by_id(const AccountId& id) const = 0;
    virtual std::vector<AccountSummary> find_accounts_by_name(const QString& query) const = 0;
    virtual std::vector<Account> list() const = 0;

    // UPDATE
    virtual std::expected<void, UpdateAccountError> update(const Account& account) = 0;

    // DELETE
    virtual std::expected<void, DeleteAccountError> remove(const AccountId& id) = 0;
};

} // namespace core
