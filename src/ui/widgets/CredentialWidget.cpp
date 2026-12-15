#include "CredentialWidget.h"

namespace ui {

CredentialWidget::CredentialWidget(const core::Credential& credential, QWidget* parent) :
    QWidget(parent) {

    Q_UNUSED(credential);
}

} // namespace ui
