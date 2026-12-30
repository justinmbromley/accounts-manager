#include "SecurityPage.h"
#include "MasterPasswordValidator.h"
#include "SecretEdit.h"

#include "ui_SecurityPage.h"

#include <QLocale>
#include <QPushButton>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
SecurityPage::SecurityPage(QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::SecurityPage>()) {

    ui_->setupUi(this);

    // PASSWORD CHANGE ACTIONS
    connect(ui_->changeMasterPasswordButton, &QPushButton::clicked, this, &SecurityPage::begin_password_change);

    connect(ui_->cancelButton, &QPushButton::clicked, this, &SecurityPage::cancel_password_change);

    connect(ui_->submitPasswordButton, &QPushButton::clicked, this, &SecurityPage::submit_password_change);

    // Establish the initial password change state.
    reset();
}

SecurityPage::~SecurityPage() = default;

// PASSWORD CHANGE STATE
bool SecurityPage::is_editing() const { return !ui_->changePasswordPage->isHidden(); }

QString SecurityPage::current_password() const { return ui_->currentPasswordEdit->text(); }

QString SecurityPage::new_password() const { return ui_->newPasswordEdit->text(); }

// VAULT INFORMATION
void SecurityPage::set_vault_information(const QString& path, const QString& cipher_version, qint64 file_size_bytes) {
    ui_->encryptionStatusLabel->setText("Encrypted");
    ui_->cipherVersionLabel->setText(cipher_version);
    ui_->vaultPathLabel->setText(path);
    ui_->fileSizeLabel->setText(QLocale().formattedDataSize(file_size_bytes));
}

// PAGE STATE
void SecurityPage::show_error(const QString& message) {
    ui_->passwordErrorLabel->setText(message);
    ui_->passwordErrorLabel->setVisible(!message.isEmpty());
}

void SecurityPage::reset() {
    // Discard sensitive inputs and validation errors.
    clear_password_fields();
    show_error({});

    // Return to the master password overview.
    ui_->changePasswordPage->hide();
    ui_->overviewPage->show();
}

// PASSWORD CHANGE ACTIONS
void SecurityPage::begin_password_change() {
    if (is_editing()) {
        return;
    }

    // Begin with a clean password change form.
    clear_password_fields();
    show_error({});

    // Replace the overview with the password change form.
    ui_->overviewPage->hide();
    ui_->changePasswordPage->show();

    ui_->currentPasswordEdit->setFocus();
}

void SecurityPage::cancel_password_change() {
    reset();

    ui_->changeMasterPasswordButton->setFocus();
}

void SecurityPage::submit_password_change() {
    // Only accept submissions from the password change form.
    if (!is_editing()) {
        return;
    }

    const QString current = current_password();
    const QString replacement = new_password();
    const QString confirmation = ui_->confirmationEdit->text();

    // Validate the current master password.
    if (!core::is_valid_master_password(current)) {
        show_error(current.isEmpty() ? "Enter your current master password."
                                     : "The current master password is invalid.");

        ui_->currentPasswordEdit->setFocus();
        return;
    }

    // Validate the replacement master password.
    if (!core::is_valid_master_password(replacement)) {
        show_error(replacement.isEmpty() ? "Enter a new master password." : "The new master password is invalid.");

        ui_->newPasswordEdit->setFocus();
        return;
    }

    // Reject unchanged passwords.
    if (current == replacement) {
        show_error("The new master password must be different from the current password.");

        ui_->newPasswordEdit->setFocus();
        return;
    }

    // Require confirmation of the replacement password.
    if (confirmation.isEmpty()) {
        show_error("Confirm your new master password.");

        ui_->confirmationEdit->setFocus();
        return;
    }

    // Verify that both replacement passwords match.
    if (replacement != confirmation) {
        show_error("The new master passwords do not match.");

        ui_->confirmationEdit->setFocus();
        return;
    }

    // Discard previous validation errors.
    show_error({});

    // Request a password change without passing passwords through signals.
    emit change_master_password_requested();
}

// PASSWORD FIELD MANAGEMENT
void SecurityPage::clear_password_fields() {
    for (auto* edit : {ui_->currentPasswordEdit, ui_->newPasswordEdit, ui_->confirmationEdit}) {

        // Discard the password and reset the editing history.
        edit->setText(QString{});

        // Restore masking and the visibility action.
        edit->set_secret_mode(false);
        edit->set_secret_mode(true);
    }
}

} // namespace ui
