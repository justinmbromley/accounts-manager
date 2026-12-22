#include "UnlockVaultDialog.h"

#include "MasterPasswordValidator.h"
#include "SecretEdit.h"
#include "ui_UnlockVaultDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPushButton>

#include <memory>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
UnlockVaultDialog::UnlockVaultDialog(QWidget* parent) :
    QDialog(parent),
    ui_(std::make_unique<Ui::UnlockVaultDialog>()) {

    // Initialise the widgets defined in UnlockVaultDialog.ui.
    ui_->setupUi(this);

    // Keep the dialog sized to its contents.
    setFixedWidth(500);
    layout()->setSizeConstraint(QLayout::SetFixedSize);

    // Hide validation and authentication feedback.
    ui_->passwordErrorLabel->hide();
    ui_->unlockErrorLabel->hide();

    // Configure the dialog confirmation and cancellation buttons.
    auto* accept_button = ui_->buttonBox->button(QDialogButtonBox::Ok);
    auto* cancel_button = ui_->buttonBox->button(QDialogButtonBox::Cancel);

    accept_button->setText("Unlock vault");
    accept_button->setDefault(true);

    // Establish the keyboard navigation order.
    QWidget::setTabOrder(ui_->passwordLineEdit, accept_button);
    QWidget::setTabOrder(accept_button, cancel_button);

    // Update previously displayed validation feedback.
    connect(ui_->passwordLineEdit, &QLineEdit::textChanged, this, &UnlockVaultDialog::refresh_validation_errors);

    // Begin with the master password input focused.
    ui_->passwordLineEdit->setFocus();
}

UnlockVaultDialog::~UnlockVaultDialog() = default;

// MASTER PASSWORD
QString UnlockVaultDialog::master_password() const { return ui_->passwordLineEdit->text(); }

// ERROR FEEDBACK
void UnlockVaultDialog::show_error(const QString& message) {
    ui_->unlockErrorLabel->setText(message);
    ui_->unlockErrorLabel->setVisible(!message.isEmpty());
}

// DIALOG ACCEPTANCE
void UnlockVaultDialog::accept() {
    // Clear any previous vault unlock failure.
    ui_->unlockErrorLabel->hide();

    // Validate the supplied password before acceptance.
    if (auto* invalid_input = validate_inputs(true)) {
        invalid_input->setFocus(Qt::OtherFocusReason);
        return;
    }

    QDialog::accept();
}

// INPUT VALIDATION
QWidget* UnlockVaultDialog::validate_inputs(bool show_all_errors) {
    const QString password = ui_->passwordLineEdit->text();

    QString password_error;

    // Validate the master password.
    if (password.isEmpty()) {
        password_error = "Enter a master password.";
    } else if (!core::is_valid_master_password(password)) {
        password_error = "The master password does not meet the requirements.";
    }

    // Update previously displayed errors or introduce new ones
    // when explicitly requested.
    if (show_all_errors || !ui_->passwordErrorLabel->isHidden()) {
        ui_->passwordErrorLabel->setText(password_error);
        ui_->passwordErrorLabel->setVisible(!password_error.isEmpty());
    }

    return password_error.isEmpty() ? nullptr : ui_->passwordLineEdit;
}

void UnlockVaultDialog::refresh_validation_errors() {
    // Clear outdated authentication feedback when the password changes.
    ui_->unlockErrorLabel->hide();

    // Refresh existing validation errors without introducing new ones.
    validate_inputs(false);
}

} // namespace ui
