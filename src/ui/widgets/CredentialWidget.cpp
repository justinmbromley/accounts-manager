#include "CredentialWidget.h"

#include "Credential.h"
#include "CredentialType.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QShortcut>
#include <QSizePolicy>
#include <QToolButton>
#include <QVBoxLayout>

#include <variant>

namespace ui {

CredentialWidget::CredentialWidget(const core::Credential& credential, QWidget* parent) :
    QWidget(parent) {

    // Allow horizontal expansion but prevent vertical stretching.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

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
        // Create a container for the credential field and copy button.
        auto* container = new QWidget(this);
        container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        // Arrange the credential field and copy button horizontally.
        auto* field_layout = new QHBoxLayout(container);

        field_layout->setContentsMargins(0, 0, 0, 0);
        field_layout->setSpacing(4);

        // Create the read-only credential value field.
        auto* field = new QLineEdit(value, container);

        field->setObjectName(object_name);
        field->setReadOnly(true);
        field->setFocusPolicy(Qt::StrongFocus);

        // Mask sensitive credential values by default.
        field->setEchoMode(sensitive ? QLineEdit::Password : QLineEdit::Normal);

        // CREDENTIAL VISIBILITY

        // Only sensitive credentials require a visibility action.
        if (sensitive) {
            // Embed the visibility action inside the credential field.
            auto* visibility_action = field->addAction(QIcon::fromTheme("view-visible"), QLineEdit::TrailingPosition);

            // Retain the visibility action for account-wide visibility controls.
            visibility_action_ = visibility_action;

            visibility_action->setObjectName("credentialVisibilityAction");
            visibility_action->setCheckable(true);
            visibility_action->setChecked(false);
            visibility_action->setText("Show credential");
            visibility_action->setToolTip("Show credential (Ctrl+Shift+V)");

            // Respond to changes in the credential visibility state.
            connect(visibility_action, &QAction::toggled, field, [this, field, visibility_action](bool visible) {
                // Switch between masked and visible text.
                field->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);

                // Update the icon according to the current visibility.
                visibility_action->setIcon(QIcon::fromTheme(visible ? "view-hidden" : "view-visible"));

                // Update the action description.
                const QString description = visible ? "Hide credential" : "Show credential";

                visibility_action->setText(description);
                visibility_action->setToolTip(description + " (Ctrl+Shift+V)");

                // Notify observers that credential visibility has changed.
                emit visibility_changed();
            });

            // Allow keyboard users to toggle credential visibility.
            auto* shortcut = new QShortcut(QKeySequence("Ctrl+Shift+V"), field);

            // Only activate the shortcut when this field has focus.
            shortcut->setContext(Qt::WidgetShortcut);
            shortcut->setAutoRepeat(false);

            // Perform the same action as clicking the eye icon.
            connect(shortcut, &QShortcut::activated, visibility_action, &QAction::trigger);
        }

        // Allow the credential field to occupy the remaining horizontal space.
        field_layout->addWidget(field, 1);

        // CLIPBOARD FUNCTIONALITY

        // Create an external button for copying the credential.
        auto* copy_button = new QToolButton(container);

        copy_button->setObjectName("credentialCopyButton");
        copy_button->setAutoRaise(true);
        copy_button->setFocusPolicy(Qt::StrongFocus);

        // Retrieve the copy icon from the system icon theme.
        const auto copy_icon = QIcon::fromTheme("edit-copy");

        copy_button->setIcon(copy_icon);
        copy_button->setText("Copy");

        // Fall back to text when the copy icon is unavailable.
        copy_button->setToolButtonStyle(copy_icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);

        copy_button->setToolTip("Copy credential");
        copy_button->setAccessibleName("Copy credential");

        // Copy the underlying credential regardless of its visibility.
        connect(copy_button, &QToolButton::clicked, field,
                [field]() { QApplication::clipboard()->setText(field->text()); });

        // Place the copy button beside the credential field.
        field_layout->addWidget(copy_button);

        // Navigate through the credential value and its copy button.
        tab_widgets_.append(field);
        tab_widgets_.append(copy_button);

        // Return the complete credential field and its controls.
        return container;
    };

    // SECURITY QUESTION AND ANSWER
    if (credential.type == core::CredentialType::SecretQA) {
        const auto* secret_qa = std::get_if<core::SecretQA>(&credential.value);

        // Reject credentials containing an unexpected value type.
        if (!secret_qa) {
            auto* label = new QLabel("Invalid credential", this);
            label->setObjectName("invalidCredentialLabel");

            layout->addRow(label);
            return;
        }

        // Use a single label for the entire credential.
        auto* type_label = create_label("Security Q&A");
        type_label->setAlignment(Qt::AlignLeft | Qt::AlignTop);

        // Group the question and answer without vertical expansion.
        auto* group = new QWidget(this);

        group->setObjectName("secretQAGroup");
        group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        auto* group_layout = new QHBoxLayout(group);

        group_layout->setContentsMargins(0, 0, 0, 0);
        group_layout->setSpacing(8);

        // Add a vertical indicator spanning the grouped fields.
        auto* indicator = new QFrame(group);

        indicator->setObjectName("secretQAIndicator");
        indicator->setFixedWidth(2);
        indicator->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);

        indicator->setStyleSheet("background-color: #60686c;"
                                 "border-radius: 1px;");

        group_layout->addWidget(indicator);

        // Arrange the question and answer vertically.
        auto* fields_layout = new QVBoxLayout;

        fields_layout->setContentsMargins(0, 0, 0, 0);
        fields_layout->setSpacing(4);

        // Construct secondary labels for the related fields.
        const auto create_component_label = [group](const QString& text) {
            auto* label = new QLabel(text, group);

            label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

            auto font = label->font();

            if (font.pointSizeF() > 0) {
                font.setPointSizeF(font.pointSizeF() * 0.9);
            }

            label->setFont(font);

            return label;
        };

        // Display the security question.
        fields_layout->addWidget(create_component_label("Question"));

        fields_layout->addWidget(create_field(secret_qa->question, "credentialQuestionLineEdit", false));

        fields_layout->addSpacing(4);

        // Display the masked security answer.
        fields_layout->addWidget(create_component_label("Answer"));

        fields_layout->addWidget(create_field(secret_qa->answer, "credentialAnswerLineEdit", true));

        group_layout->addLayout(fields_layout, 1);

        // Display both fields as a single credential.
        layout->addRow(type_label, group);
        layout->setAlignment(type_label, Qt::AlignTop);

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

const QList<QWidget*>& CredentialWidget::tab_widgets() const noexcept { return tab_widgets_; }

// CREDENTIAL VISIBILITY
void CredentialWidget::set_secrets_visible(bool visible) {
    // Non-sensitive credentials do not have a visibility action.
    if (!visibility_action_) {
        return;
    }

    // Reuse the existing visibility action to update the field.
    visibility_action_->setChecked(visible);
}

bool CredentialWidget::has_secrets() const noexcept { return visibility_action_ != nullptr; }

bool CredentialWidget::has_visible_secrets() const noexcept {
    return visibility_action_ && visibility_action_->isChecked();
}

} // namespace ui
