#include "AccountEditor.h"

#include "Account.h"
#include "AccountValidator.h"
#include "CredentialListEditor.h"
#include "ui_AccountEditor.h"

#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
AccountEditor::AccountEditor(QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::AccountEditor>()) {
    ui_->setupUi(this);

    ui_->accountNameErrorLabel->hide();

    // Forward focus to the first editable field.
    setFocusProxy(ui_->accountNameLineEdit);

    // Continue keyboard navigation into the credential list.
    ui_->credentialListEditor->set_tab_order_predecessor(ui_->accountNameLineEdit);

    connect(ui_->accountNameLineEdit, &QLineEdit::textChanged, this, &AccountEditor::refresh_validation_error);
}

AccountEditor::~AccountEditor() = default;

// ACCOUNT INFORMATION
void AccountEditor::set_account(const core::Account& account) {
    clear();

    try {
        ui_->accountNameLineEdit->setText(account.name());

        ui_->credentialListEditor->set_credentials(account.credentials());

    } catch (...) {
        // Do not leave a partially loaded account.
        clear();
        throw;
    }
}

void AccountEditor::clear() {
    ui_->credentialListEditor->clear();

    const QSignalBlocker blocker{ui_->accountNameLineEdit};

    ui_->accountNameLineEdit->clear();

    ui_->accountNameErrorLabel->clear();
    ui_->accountNameErrorLabel->hide();
}

QString AccountEditor::account_name() const { return ui_->accountNameLineEdit->text().trimmed(); }

std::vector<core::Credential> AccountEditor::credentials() const { return ui_->credentialListEditor->credentials(); }

// VALIDATION
bool AccountEditor::validate() {
    const bool valid_name = validate_account_name(true);

    // Validate every credential regardless of account name validity.
    auto* invalid_credential = ui_->credentialListEditor->validate();

    if (!valid_name) {
        focus_account_name();
        return false;
    }

    if (invalid_credential) {
        invalid_credential->setFocus(Qt::OtherFocusReason);

        ui_->credentialListEditor->ensure_visible(invalid_credential);

        return false;
    }

    return true;
}

bool AccountEditor::validate_account_name(bool show_errors) {
    const bool valid = core::is_valid_account_name(account_name());

    // Only introduce new errors during explicit validation.
    if (show_errors || !ui_->accountNameErrorLabel->isHidden()) {
        ui_->accountNameErrorLabel->setText(valid ? QString{} : QString{"Enter an account name."});

        ui_->accountNameErrorLabel->setVisible(!valid);
    }

    return valid;
}

void AccountEditor::refresh_validation_error() { validate_account_name(false); }

// KEYBOARD NAVIGATION
void AccountEditor::focus_account_name() { ui_->accountNameLineEdit->setFocus(Qt::OtherFocusReason); }

} // namespace ui
