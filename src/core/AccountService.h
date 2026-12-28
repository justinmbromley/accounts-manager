#pragma once

#include "AccountErrors.h"
#include "AccountExporter.h"
#include "AccountImporter.h"
#include "AccountRepository.h"

#include <variant>

namespace core {

// ERRORS
using ImportFromJsonError = std::variant<JsonImportError, CreateAccountError>;
using ImportFromCsvError = std::variant<CsvImportError, CreateAccountError>;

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
    std::expected<void, ImportFromJsonError> import_accounts_from_json(const QByteArray& data);
    std::expected<void, ImportFromCsvError> import_accounts_from_csv(const QByteArray& data);

    // EXPORT
    QByteArray export_accounts_to_json() const;
    std::expected<QByteArray, CsvExportError> export_accounts_to_csv() const;

private:
    AccountRepository& repository_;
};

} // namespace core
