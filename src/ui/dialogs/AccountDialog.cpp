#include "AccountDialog.h"
#include "ui_AccountDialog.h"

#include <memory>

namespace ui {

AccountDialog::AccountDialog(QWidget* parent) :
    QDialog(parent),
    ui_(std::make_unique<Ui::AccountDialog>()) {

    // Initialise the widgets defined in AccountDialog.ui.
    ui_->setupUi(this);
}

AccountDialog::~AccountDialog() = default;

QString AccountDialog::account_name() const { return {}; }

std::vector<core::Credential> AccountDialog::credentials() const { return {}; }

void AccountDialog::accept() {}

void AccountDialog::add_credential_row() {}

void AccountDialog::remove_credential_row(QWidget* container) { Q_UNUSED(container); }

void AccountDialog::configure_credential_row(const CredentialRow& row) { Q_UNUSED(row); }

bool AccountDialog::can_accept() const { return false; }

void AccountDialog::update_accept_button() {}

} // namespace ui
