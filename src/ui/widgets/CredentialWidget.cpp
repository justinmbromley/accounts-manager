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

    // Construct a read-only credential field with visibility and copy controls.
    const auto create_field = [this](const QString& value, const QString& object_name, bool sensitive) {
        // Create a container for the credential field and its actions.
        auto* container = new QWidget(this);

        auto* field_layout = new QHBoxLayout(container);

        field_layout->setContentsMargins(0, 0, 0, 0);
        field_layout->setSpacing(4);

        // Create the read-only credential value field.
        auto* field = new QLineEdit(value, container);

        field->setObjectName(object_name);
        field->setReadOnly(true);
        field->setEchoMode(sensitive ? QLineEdit::Password : QLineEdit::Normal);

        // Allow the value field to occupy the remaining horizontal space.
        field_layout->addWidget(field, 1);

        // Create a visibility button for sensitive credentials.
        auto* visibility_button = new QToolButton(container);

        visibility_button->setObjectName("credentialVisibilityButton");
        visibility_button->setCheckable(true);
        visibility_button->setAutoRaise(true);

        visibility_button->setFocusPolicy(Qt::StrongFocus);

        // Configure the button according to the current visibility state.
        const auto update_visibility_button = [field, visibility_button](bool visible) {
            field->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);

            const QString description = visible ? "Hide credential" : "Show credential";

            // Retrieve the corresponding icon from the system theme.
            const auto icon = QIcon::fromTheme(visible ? "view-hidden" : "view-visible");

            visibility_button->setIcon(icon);

            // Fall back to text when the icon is unavailable.
            visibility_button->setText(visible ? "Hide" : "Show");

            visibility_button->setToolButtonStyle(icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);

            visibility_button->setToolTip(description + " (Ctrl+Shift+V)");

            visibility_button->setAccessibleName(description);
        };

        if (sensitive) {
            // Sensitive credentials are masked initially.
            update_visibility_button(false);

            // Toggle credential visibility when the button is pressed.
            connect(visibility_button, &QToolButton::toggled, field, update_visibility_button);

            // Allow keyboard users to toggle credential visibility.
            auto* shortcut = new QShortcut(QKeySequence("Ctrl+Shift+V"), field);

            shortcut->setContext(Qt::WidgetShortcut);
            shortcut->setAutoRepeat(false);

            connect(shortcut, &QShortcut::activated, visibility_button, &QToolButton::click);

        } else {
            // Preserve alignment without displaying an unnecessary button.
            visibility_button->setEnabled(false);

            auto policy = visibility_button->sizePolicy();
            policy.setRetainSizeWhenHidden(true);
            visibility_button->setSizePolicy(policy);

            visibility_button->hide();
        }

        field_layout->addWidget(visibility_button);

        // Create a button for copying the credential to the clipboard.
        auto* copy_button = new QToolButton(container);

        copy_button->setObjectName("credentialCopyButton");
        copy_button->setAutoRaise(true);
        copy_button->setFocusPolicy(Qt::StrongFocus);

        const auto copy_icon = QIcon::fromTheme("edit-copy");

        copy_button->setIcon(copy_icon);
        copy_button->setText("Copy");

        // Fall back to text when the copy icon is unavailable.
        copy_button->setToolButtonStyle(copy_icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);

        copy_button->setToolTip("Copy credential");
        copy_button->setAccessibleName("Copy credential");

        // Copy the underlying value regardless of its visibility.
        connect(copy_button, &QToolButton::clicked, field,
                [field]() { QApplication::clipboard()->setText(field->text()); });

        field_layout->addWidget(copy_button);

        // Return the complete credential field and its controls.
        return container;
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
