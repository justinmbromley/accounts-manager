#include "AccountService.h"
#include "Account.h"
#include "AccountImporter.h"
#include "AccountValidator.h"
#include "CredentialValidator.h"

#include <qsystemsemaphore.h>
#include <stdexcept>

namespace core {

// CONSTRUCTOR
AccountService::AccountService(AccountRepository& repository) :
    repository_(repository) {}

// CREATE
std::expected<AccountId, CreateAccountError>
AccountService::create_account(const QString& name, const std::vector<Credential>& credentials) {
    // Validate the supplied account name.
    if (!is_valid_account_name(name)) {
        return std::unexpected(CreateAccountError::EmptyName);
    }

    // Ensure all supplied credentials satisfy the validation rules.
    if (!are_valid_credentials(credentials)) {
        return std::unexpected(CreateAccountError::InvalidCredential);
    }

    // Construct the account using the normalised name.
    Account account{name.trimmed(), credentials};
    const auto id = account.id();

    // Persist the account through the repository.
    auto result = repository_.add(account);

    if (!result) {
        return std::unexpected(result.error());
    }

    return id;
}

std::expected<void, CreateAccountError> AccountService::create_accounts(std::span<const Account> accounts) {
    // Validate every account before modifying the repository.
    for (const auto& account : accounts) {
        // Validate the account name.
        if (!is_valid_account_name(account.name())) {
            return std::unexpected(CreateAccountError::EmptyName);
        }

        // Ensure all supplied credentials satisfy the validation rules.
        if (!are_valid_credentials(account.credentials())) {
            return std::unexpected(CreateAccountError::InvalidCredential);
        }
    }

    // Persist all accounts atomically through the repository.
    return repository_.add_many(accounts);
}

// RETRIEVE
std::optional<Account> AccountService::find_account_by_id(const AccountId& id) const {
    return repository_.find_by_id(id);
}

std::vector<AccountSummary> AccountService::find_accounts_by_name(const QString& query) const {
    return repository_.find_accounts_by_name(query.trimmed());
}

std::vector<Account> AccountService::list_accounts() const { return repository_.list(); }

// UPDATE
std::expected<void, UpdateAccountError> AccountService::update_account(const AccountId& id, const QString& name,
                                                                       const std::vector<Credential>& credentials) {
    // Validate the supplied account name.
    if (!is_valid_account_name(name)) {
        return std::unexpected(UpdateAccountError::EmptyName);
    }

    // Ensure all supplied credentials satisfy the validation rules.
    if (!are_valid_credentials(credentials)) {
        return std::unexpected(UpdateAccountError::InvalidCredential);
    }

    // Retrieve the account to be updated.
    auto account = repository_.find_by_id(id);

    if (!account) {
        return std::unexpected(UpdateAccountError::NotFound);
    }

    // Update the account using the normalised name and supplied credentials.
    account->update_details(name.trimmed(), credentials);

    // Persist the updated account through the repository.
    return repository_.update(*account);
}

// DELETE
std::expected<void, DeleteAccountError> AccountService::delete_account(const AccountId& id) {
    return repository_.remove(id);
}

// IMPORT
std::expected<void, ImportFromJsonError> AccountService::import_accounts_from_json(const QByteArray& data) {
    // Deserialise the supplied JSON data.
    const auto accounts = core::import_accounts_from_json(data);

    // Propagate JSON deserialisation errors.
    if (!accounts) {
        return std::unexpected(ImportFromJsonError{accounts.error()});
    }

    // Validate and persist the deserialised accounts.
    const auto result = create_accounts(*accounts);

    // Propagate account creation errors.
    if (!result) {
        return std::unexpected(ImportFromJsonError{result.error()});
    }

    return {};
}

std::expected<void, ImportFromCsvError> AccountService::import_accounts_from_csv(const QByteArray& data) {
    // Deserialise the supplied CSV data.
    const auto accounts = core::import_accounts_from_csv(data);

    // Propagate CSV deserialisation errors.
    if (!accounts) {
        return std::unexpected(ImportFromCsvError{accounts.error()});
    }

    // Validate and persist the deserialised accounts.
    const auto result = create_accounts(*accounts);

    // Propagate account creation errors.
    if (!result) {
        return std::unexpected(ImportFromCsvError{result.error()});
    }

    return {};
}

// EXPORT
QByteArray AccountService::export_accounts_to_json() const {
    // Retrieve all accounts and their credentials.
    const auto accounts = repository_.list();

    // Serialise accounts into the JSON export format.
    return core::export_accounts_to_json(accounts);
}

std::expected<QByteArray, CsvExportError> AccountService::export_accounts_to_csv() const {
    // Retrieve all accounts and their credentials.
    const auto accounts = repository_.list();

    // Serialise accounts into the CSV export format.
    return core::export_accounts_to_csv(accounts);
}

} // namespace core
