#include "CreateVaultDialog.h"

#include "SecretEdit.h"
#include "ui_CreateVaultDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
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
QString CreateVaultDialog::master_password() const {
    // TODO: Retrieve the entered password without modifying it.
    return {};
}

// ERROR FEEDBACK
void CreateVaultDialog::show_error(const QString& message) {
    // TODO: Display vault creation failures.
    (void)message;
}

// DIALOG ACCEPTANCE
void CreateVaultDialog::accept() {
    // TODO: Validate both password inputs before acceptance.
    QDialog::accept();
}

// INPUT VALIDATION
QWidget* CreateVaultDialog::validate_inputs(bool show_all_errors) {
    // TODO: Validate the password and its confirmation.
    (void)show_all_errors;

    return nullptr;
}

void CreateVaultDialog::refresh_validation_errors() {
    // TODO: Update previously displayed validation errors.
}

} // namespace ui
