
#include "SecurityPage.h"

#include "ui_SecurityPage.h"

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
}

SecurityPage::~SecurityPage() = default;

// PASSWORD CHANGE STATE
bool SecurityPage::is_editing() const { return ui_->masterPasswordStack->currentWidget() == ui_->changePasswordPage; }

QString SecurityPage::current_password() const { return ui_->currentPasswordEdit->text(); }

QString SecurityPage::new_password() const { return ui_->newPasswordEdit->text(); }

// VAULT INFORMATION
void SecurityPage::set_vault_information(const QString& /* path */, const QString& /* cipher_version */,
                                         qint64 /* file_size_bytes */) {}

// PAGE STATE
void SecurityPage::show_error(const QString& /* message */) {}

void SecurityPage::reset() {}

// PASSWORD CHANGE ACTIONS
void SecurityPage::begin_password_change() {}

void SecurityPage::cancel_password_change() {}

void SecurityPage::submit_password_change() {}

// PASSWORD FIELD MANAGEMENT
void SecurityPage::clear_password_fields() {}

} // namespace ui
