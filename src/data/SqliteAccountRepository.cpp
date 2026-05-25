#include "SqliteAccountRepository.h"

namespace data {

SqliteAccountRepository::SqliteAccountRepository(QSqlDatabase db) :
    db_(std::move(db)) {}

std::expected<void, core::CreateAccountError> SqliteAccountRepository::add(const core::Account& account) {
    Q_UNUSED(account);

    return {};
}

std::optional<core::Account> SqliteAccountRepository::find_by_id(const QUuid& id) const {
    Q_UNUSED(id);

    return std::nullopt;
}

std::vector<core::AccountSummary> SqliteAccountRepository::find_accounts_by_name(const QString& query) const {
    Q_UNUSED(query);

    return {};
}

std::vector<core::Account> SqliteAccountRepository::list() const { return {}; }

std::expected<void, core::UpdateAccountError> SqliteAccountRepository::update(const core::Account& account) {
    Q_UNUSED(account);

    return {};
}

std::expected<void, core::DeleteAccountError> SqliteAccountRepository::remove(const QUuid& id) {
    Q_UNUSED(id);

    return {};
}

} // namespace data
