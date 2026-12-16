#include "CredentialWidget.h"
#include "Credential.h"
#include "CredentialType.h"

#include <QApplication>
#include <QClipboard>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QShortcut>
#include <QToolButton>

#include <variant>

namespace ui {

CredentialWidget::CredentialWidget(const core::Credential& credential, QWidget* parent) :
    QWidget(parent) {

    // Configure the credential layout.
    auto* layout = new QFormLayout(this);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(8);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    // Construct consistently sized credential labels.
    const auto create_label = [this](const QString& text) {
        auto* label = new QLabel(text, this);

        label->setFixedWidth(140);
        label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        label->setWordWrap(true);

        return label;
    };

    // Construct a read-only credential field with the appropriate visibility.
    const auto create_field = [this](const QString& value, const QString& object_name, bool sensitive) {
        auto* field = new QLineEdit(value, this);

        field->setObjectName(object_name);
        field->setReadOnly(true);

        field->setEchoMode(sensitive ? QLineEdit::Password : QLineEdit::Normal);

        return field;
    };

    // SECURITY QUESTION AND ANSWER
    // Security question credentials require two separate fields.
    if (credential.type == core::CredentialType::SecretQA) {
        const auto* secret_qa = std::get_if<core::SecretQA>(&credential.value);

        // Reject credentials containing an unexpected value type.
        if (!secret_qa) {
            auto* label = new QLabel("Invalid credential", this);
            label->setObjectName("invalidCredentialLabel");

            layout->addRow(label);

            return;
        }

        layout->addRow(create_label("Security question"),
                       create_field(secret_qa->question, "credentialQuestionLineEdit", false));
        layout->addRow(create_label("Answer"), create_field(secret_qa->answer, "credentialAnswerLineEdit", true));
        return;
    }

    // STRING CREDENTIALS
    // All remaining supported credential types contain a string value.
    const auto* value = std::get_if<QString>(&credential.value);

    // Reject credentials containing an unexpected value type.
    if (!value) {
        auto* label = new QLabel("Invalid credential", this);
        label->setObjectName("invalidCredentialLabel");

        layout->addRow(label);

        return;
    }

    QString label;
    bool sensitive = false;

    // Determine the credential's display label and sensitivity.
    switch (credential.type) {
    case core::CredentialType::Username:
        label = "Username";
        break;

    case core::CredentialType::Email:
        label = "Email address";
        break;

    case core::CredentialType::Password:
        label = "Password";
        sensitive = true;
        break;

    case core::CredentialType::RecoveryPhrase:
        label = "Recovery phrase";
        sensitive = true;
        break;

    case core::CredentialType::Pin:
        label = "PIN";
        sensitive = true;
        break;

    case core::CredentialType::ExpiryDate:
        label = "Expiry date";
        break;

    case core::CredentialType::PhoneNumber:
        label = "Phone number";
        break;

    default:
        // Prevent unsupported credential values from being displayed.
        layout->addRow(new QLabel("Unsupported credential", this));
        return;
    }

    // Display the credential using a read-only field.
    layout->addRow(create_label(label), create_field(*value, "credentialValueLineEdit", sensitive));
}

} // namespace ui
