#pragma once

#include "Account.h"
#include "AccountErrors.h"
#include "AccountExporter.h"
#include "AccountRepository.h"
#include "Credential.h"
#include "ids/EntityIds.h"

#include <QByteArray>
#include <QString>

#include <expected>
#include <optional>
#include <span>
#include <vector>

namespace core {

class AccountService {
public:
    // CONSTRUCTOR
    explicit AccountService(AccountRepository& repository);

    // CREATE
    std::expected<AccountId, CreateAccountError> create_account(const QString& name,
                                                                const std::vector<Credential>& credentials = {});
    std::expected<void, CreateAccountError> create_accounts(std::span<const Account> accounts);

    // RETRIEVE
    std::optional<Account> find_account_by_id(const AccountId& id) const;
    std::vector<AccountSummary> find_accounts_by_name(const QString& query) const;
    std::vector<Account> list_accounts() const;

    // UPDATE
    std::expected<void, UpdateAccountError> update_account(const AccountId& id, const QString& name,
                                                           const std::vector<Credential>& credentials);
    // DELETE
    std::expected<void, DeleteAccountError> delete_account(const AccountId& id);

    // IMPORT
    std::expected<void, ImportAccountsError> import_accounts(std::span<const Account> accounts);

    // EXPORT
    QByteArray export_accounts_to_json() const;
    std::expected<QByteArray, CsvExportError> export_accounts_to_csv() const;

private:
    AccountRepository& repository_;
};

} // namespace core
