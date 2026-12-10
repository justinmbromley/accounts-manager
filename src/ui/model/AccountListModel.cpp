#include "AccountListModel.h"

#include <QVariant>

#include <utility>

namespace ui {

AccountListModel::AccountListModel(QObject* parent) :
    QAbstractListModel(parent) {}

int AccountListModel::rowCount(const QModelIndex& parent) const {
    // Account lists are flat and do not contain child rows.
    if (parent.isValid()) {
        return 0;
    }

    // Return the number of accounts currently held by the model.
    return static_cast<int>(accounts_.size());
}

QVariant AccountListModel::data(const QModelIndex& index, int role) const {
    // Retrieve the account summary associated with the index.
    const auto* account = account_at(index);

    // Check whether account exists
    if (!account) {
        return {};
    }

    // Return the account information requested by the view or delegate.
    switch (role) {
    case Qt::DisplayRole:
        // Display only the account name if no identifier is available.
        if (account->identifier.isEmpty()) {
            return account->name;
        }

        // Display the identifier beneath the account name.
        return account->name + "\n" + account->identifier;

    case NameRole:
        return account->name;

    case IdentifierRole:
        return account->identifier;

    case UpdatedAtRole:
        return account->updated_at;

    default:
        // The requested role is not supported by the model.
        return {};
    }
}

void AccountListModel::set_accounts(std::vector<core::AccountSummary> accounts) {
    // Notify the view before replacing the underlying account summaries.
    beginResetModel();

    accounts_ = std::move(accounts);

    // Notify the view that the model has been reset.
    endResetModel();
}

std::optional<core::AccountId> AccountListModel::account_id_at(const QModelIndex& index) const {
    // Retrieve the account summary associated with the index.
    const auto* account = account_at(index);

    // No account exists at the supplied index.
    if (!account) {
        return std::nullopt;
    }

    return account->id;
}

const core::AccountSummary* AccountListModel::account_at(const QModelIndex& index) const {
    // Reject invalid indices and indices belonging to another model.
    if (!index.isValid() || index.model() != this) {
        return nullptr;
    }

    // A list model contains only one column.
    if (index.column() != 0) {
        return nullptr;
    }

    // Ensure the requested row is within the bounds of the model.
    if (index.row() < 0 || index.row() >= rowCount()) {
        return nullptr;
    }

    // Return the account summary without copying it.
    return &accounts_[index.row()];
}

} // namespace ui
