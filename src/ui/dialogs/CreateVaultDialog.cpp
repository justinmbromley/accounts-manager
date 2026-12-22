#include "CreateVaultDialog.h"

#include "MasterPasswordValidator.h"
#include "SecretEdit.h"
#include "ui_CreateVaultDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPushButton>

#include <memory>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
CreateVaultDialog::CreateVaultDialog(QWidget* parent) :
    QDialog(parent),
    ui_(std::make_unique<Ui::CreateVaultDialog>()) {

    // Initialise the widgets defined in CreateVaultDialog.ui.
    ui_->setupUi(this);

    // Keep the dialog sized to its contents.
    setFixedWidth(500);
    layout()->setSizeConstraint(QLayout::SetFixedSize);

    // Hide validation feedback until submission is attempted.
    ui_->passwordErrorLabel->hide();
    ui_->confirmationErrorLabel->hide();
    ui_->creationErrorLabel->hide();

    // Configure the dialog confirmation and cancellation buttons.
    auto* accept_button = ui_->buttonBox->button(QDialogButtonBox::Ok);
    auto* cancel_button = ui_->buttonBox->button(QDialogButtonBox::Cancel);

    accept_button->setText("Create vault");
    accept_button->setDefault(true);

    // Establish the keyboard navigation order.
    QWidget::setTabOrder(ui_->passwordLineEdit, ui_->confirmationLineEdit);

    QWidget::setTabOrder(ui_->confirmationLineEdit, accept_button);

    QWidget::setTabOrder(accept_button, cancel_button);

    // Update previously displayed validation feedback.
    connect(ui_->passwordLineEdit, &QLineEdit::textChanged, this, &CreateVaultDialog::refresh_validation_errors);

    connect(ui_->confirmationLineEdit, &QLineEdit::textChanged, this, &CreateVaultDialog::refresh_validation_errors);

    // Begin with the master password input focused.
    ui_->passwordLineEdit->setFocus();
}

CreateVaultDialog::~CreateVaultDialog() = default;

// MASTER PASSWORD
QString CreateVaultDialog::master_password() const { return ui_->passwordLineEdit->text(); }

// ERROR FEEDBACK
void CreateVaultDialog::show_error(const QString& message) {
    ui_->creationErrorLabel->setText(message);
    ui_->creationErrorLabel->setVisible(!message.isEmpty());
}

// DIALOG ACCEPTANCE
void CreateVaultDialog::accept() {
    // Clear any previous vault creation failure.
    ui_->creationErrorLabel->hide();

    // Validate both inputs and display all validation errors.
    if (auto* invalid_input = validate_inputs(true)) {
        invalid_input->setFocus(Qt::OtherFocusReason);
        return;
    }

    // Accept only when both inputs are valid.
    QDialog::accept();
}

// INPUT VALIDATION
QWidget* CreateVaultDialog::validate_inputs(bool show_all_errors) {
    const QString password = ui_->passwordLineEdit->text();
    const QString confirmation = ui_->confirmationLineEdit->text();

    QWidget* first_invalid_input = nullptr;

    // Validate the master password.
    QString password_error;

    if (password.isEmpty()) {
        password_error = "Enter a master password.";
    } else if (!core::is_valid_master_password(password)) {
        password_error = "The master password does not meet the requirements.";
    }

    if (!password_error.isEmpty()) {
        first_invalid_input = ui_->passwordLineEdit;
    }

    // Update the password error if previously displayed or requested.
    if (show_all_errors || !ui_->passwordErrorLabel->isHidden()) {
        ui_->passwordErrorLabel->setText(password_error);
        ui_->passwordErrorLabel->setVisible(!password_error.isEmpty());
    }

    // Validate the password confirmation.
    QString confirmation_error;

    if (confirmation.isEmpty()) {
        confirmation_error = "Confirm your master password.";
    } else if (confirmation != password) {
        confirmation_error = "Passwords do not match.";
    }

    // Preserve the first invalid input in keyboard navigation order.
    if (!confirmation_error.isEmpty() && !first_invalid_input) {
        first_invalid_input = ui_->confirmationLineEdit;
    }

    // Update the confirmation error if previously displayed or requested.
    if (show_all_errors || !ui_->confirmationErrorLabel->isHidden()) {
        ui_->confirmationErrorLabel->setText(confirmation_error);
        ui_->confirmationErrorLabel->setVisible(!confirmation_error.isEmpty());
    }

    return first_invalid_input;
}

void CreateVaultDialog::refresh_validation_errors() {
    // Clear outdated vault creation feedback when inputs change.
    ui_->creationErrorLabel->hide();

    // Refresh existing validation errors without introducing new ones.
    validate_inputs(false);
}
} // namespace ui
