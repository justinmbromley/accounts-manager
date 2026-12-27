#include "InMemoryAccountRepository.h"
#include "AccountErrors.h"

#include <algorithm>

namespace data {

// CREATE
std::expected<void, core::CreateAccountError> InMemoryAccountRepository::add(const core::Account& account) {
    if (find_by_id(account.id())) {
        return std::unexpected(core::CreateAccountError::AlreadyExists);
    }

    accounts_.push_back(account);
    return {};
}

std::expected<void, core::CreateAccountError>
InMemoryAccountRepository::add_many(std::span<const core::Account> accounts) {
    // An empty collection requires no changes.
    if (accounts.empty()) {
        return {};
    }

    // Stage all changes to ensure atomic insertion.
    auto staged_accounts = accounts_;

    // Reserve sufficient space for the new accounts.
    staged_accounts.reserve(staged_accounts.size() + accounts.size());

    for (const auto& account : accounts) {
        // Reject duplicate identities among existing and staged accounts.
        const auto it = std::ranges::find_if(staged_accounts, [&account](const core::Account& stored_account) {
            return stored_account.id() == account.id();
        });

        if (it != staged_accounts.cend()) {
            return std::unexpected(core::CreateAccountError::AlreadyExists);
        }

        // Stage the account without modifying the repository.
        staged_accounts.push_back(account);
    }

    // Commit the changes only after every account has been inserted.
    accounts_.swap(staged_accounts);

    return {};
}

// RETRIEVE
std::optional<core::Account> InMemoryAccountRepository::find_by_id(const core::AccountId& id) const {
    const auto it = std::ranges::find_if(accounts_, [&id](const core::Account& account) { return account.id() == id; });

    if (it == accounts_.cend()) {
        return std::nullopt;
    }

    return *it;
}

std::vector<core::AccountSummary> InMemoryAccountRepository::find_accounts_by_name(const QString& query) const {
    std::vector<core::AccountSummary> summaries;

    for (const auto& account : accounts_) {
        if (account.name().contains(query, Qt::CaseInsensitive)) {
            summaries.push_back(core::to_account_summary(account));
        }
    }

    return summaries;
}

std::vector<core::Account> InMemoryAccountRepository::list() const { return accounts_; }

// UPDATE
std::expected<void, core::UpdateAccountError> InMemoryAccountRepository::update(const core::Account& account) {
    for (auto& stored_account : accounts_) {
        if (stored_account.id() == account.id()) {
            stored_account = account;
            return {};
        }
    }

    return std::unexpected(core::UpdateAccountError::NotFound);
}

// DELETE
std::expected<void, core::DeleteAccountError> InMemoryAccountRepository::remove(const core::AccountId& id) {
    for (auto it = accounts_.begin(); it != accounts_.end(); ++it) {
        if (it->id() == id) {
            accounts_.erase(it);
            return {};
        }
    }

    return std::unexpected(core::DeleteAccountError::NotFound);
}

} // namespace data
