#include "AccountListModel.h"

#include <QVariant>

namespace ui {

AccountListModel::AccountListModel(QObject* parent) :
    QAbstractListModel(parent) {}

int AccountListModel::rowCount(const QModelIndex& parent) const {
    Q_UNUSED(parent);

    return 0;
}

QVariant AccountListModel::data(const QModelIndex& index, int role) const {
    Q_UNUSED(index);
    Q_UNUSED(role);

    return {};
}

void AccountListModel::set_accounts(std::vector<core::AccountSummary> accounts) { Q_UNUSED(accounts); }

std::optional<core::AccountId> AccountListModel::account_id_at(const QModelIndex& index) const {
    Q_UNUSED(index);

    return std::nullopt;
}

const core::AccountSummary* AccountListModel::account_at(const QModelIndex& index) const {
    Q_UNUSED(index);

    return nullptr;
}

} // namespace ui
