#pragma once

#include "Credential.h"

#include <QString>
#include <QWidget>

#include <memory>
#include <vector>

namespace Ui {
class AccountEditor;
}

namespace core {
class Account;
}

namespace ui {

class AccountEditor : public QWidget {
    Q_OBJECT

public:
    explicit AccountEditor(QWidget* parent = nullptr);
    ~AccountEditor() override;

    // ACCOUNT INFORMATION
    void set_account(const core::Account& account);
    void clear();

    [[nodiscard]]
    QString account_name() const;

    [[nodiscard]]
    std::vector<core::Credential> credentials() const;

    // VALIDATION
    [[nodiscard]]
    bool validate();

    // KEYBOARD NAVIGATION
    void focus_account_name();

private:
    bool validate_account_name(bool show_errors);
    void refresh_validation_error();

    std::unique_ptr<Ui::AccountEditor> ui_;
};

} // namespace ui
