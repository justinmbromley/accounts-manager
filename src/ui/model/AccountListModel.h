#pragma once

#include "AccountSummary.h"

#include <QAbstractListModel>

#include <optional>
#include <vector>

namespace ui {

class AccountListModel : public QAbstractListModel {
    Q_OBJECT

public:
    enum Role {
        NameRole = Qt::UserRole + 1,
        IdentifierRole,
        UpdatedAtRole
    };

    explicit AccountListModel(QObject* parent = nullptr);

    // Interfaces provided by QAbstractListModel
    // Returns the number of rows the model contains
    int rowCount(const QModelIndex& parent = QModelIndex{}) const override;

    // Returns information about an account in a given row
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    // Replaces the current model of accounts with a new one
    void set_accounts(std::vector<core::AccountSummary> accounts);

    // The account id at a certain model index
    std::optional<core::AccountId> account_id_at(const QModelIndex& index) const;

private:
    // Account lookup and index validation
    const core::AccountSummary* account_at(const QModelIndex& index) const;

    std::vector<core::AccountSummary> accounts_;
};

} // namespace ui
