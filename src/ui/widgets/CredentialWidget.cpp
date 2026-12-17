#include "CredentialWidget.h"

#include "Credential.h"
#include "CredentialType.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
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

namespace {

// Constructs a fallback label for credentials with an unexpected value type.
QLabel* create_invalid_credential_label(QWidget* parent) {
    auto* label = new QLabel("Invalid credential", parent);

    label->setObjectName("invalidCredentialLabel");

    return label;
}

// Constructs a secondary label for a security question or answer.
QLabel* create_component_label(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);

    label->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto font = label->font();

    if (font.pointSizeF() > 0) {
        font.setPointSizeF(font.pointSizeF() * 0.9);
    }

    label->setFont(font);

    return label;
}

} // namespace

namespace ui {

// CONSTRUCTOR
CredentialWidget::CredentialWidget(const core::Credential& credential, QWidget* parent) :
    QWidget(parent) {

    // Allow horizontal expansion but prevent vertical stretching.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* layout = new QFormLayout(this);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(8);
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);

    // Construct the appropriate presentation for the credential type.
    if (credential.type == core::CredentialType::SecretQA) {
        add_secret_qa(layout, credential);
    } else {
        add_string_credential(layout, credential);
    }
}

// CREDENTIAL CONSTRUCTION

void CredentialWidget::add_string_credential(QFormLayout* layout, const core::Credential& credential) {
    // All ordinary credential types contain a string value.
    const auto* value = std::get_if<QString>(&credential.value);

    if (!value) {
        layout->addRow(create_invalid_credential_label(this));
        return;
    }

    QString label;
    bool sensitive = false;

    // Determine the display label and sensitivity of the credential.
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
        layout->addRow(new QLabel("Unsupported credential", this));
        return;
    }

    layout->addRow(create_label(label), create_field(*value, "credentialValueLineEdit", sensitive));
}

void CredentialWidget::add_secret_qa(QFormLayout* layout, const core::Credential& credential) {
    const auto* secret_qa = std::get_if<core::SecretQA>(&credential.value);

    if (!secret_qa) {
        layout->addRow(create_invalid_credential_label(this));
        return;
    }

    // Use a single label for the complete security Q&A credential.
    auto* type_label = create_label("Security Q&A");
    type_label->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    // Group the question and answer without vertical expansion.
    auto* group = new QWidget(this);

    group->setObjectName("secretQAGroup");
    group->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* group_layout = new QHBoxLayout(group);

    group_layout->setContentsMargins(0, 0, 0, 0);
    group_layout->setSpacing(8);

    // Add a vertical indicator spanning the related fields.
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

    // Display the security question without masking.
    fields_layout->addWidget(create_component_label("Question", group));
    fields_layout->addWidget(create_field(secret_qa->question, "credentialQuestionLineEdit", false));

    fields_layout->addSpacing(4);

    // Display the sensitive security answer.
    fields_layout->addWidget(create_component_label("Answer", group));
    fields_layout->addWidget(create_field(secret_qa->answer, "credentialAnswerLineEdit", true));

    group_layout->addLayout(fields_layout, 1);

    // Display both fields as a single credential row.
    layout->addRow(type_label, group);
    layout->setAlignment(type_label, Qt::AlignTop);
}

// WIDGET CONSTRUCTION

QLabel* CredentialWidget::create_label(const QString& text) {
    auto* label = new QLabel(text, this);

    label->setFixedWidth(140);
    label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    label->setWordWrap(true);

    return label;
}

QWidget* CredentialWidget::create_field(const QString& value, const QString& object_name, bool sensitive) {
    auto* container = new QWidget(this);

    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto* layout = new QHBoxLayout(container);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);

    // Construct the read-only credential value field.
    auto* field = new QLineEdit(value, container);

    field->setObjectName(object_name);
    field->setReadOnly(true);
    field->setFocusPolicy(Qt::StrongFocus);
    field->setEchoMode(sensitive ? QLineEdit::Password : QLineEdit::Normal);

    // Only sensitive fields provide visibility controls.
    if (sensitive) {
        configure_visibility(field);
    }

    auto* copy_button = create_copy_button(field, container);

    layout->addWidget(field, 1);
    layout->addWidget(copy_button);

    // Register controls in their intended keyboard navigation order.
    tab_widgets_.append(field);
    tab_widgets_.append(copy_button);

    return container;
}

QToolButton* CredentialWidget::create_copy_button(QLineEdit* field, QWidget* parent) {
    auto* copy_button = new QToolButton(parent);

    copy_button->setObjectName("credentialCopyButton");
    copy_button->setAutoRaise(true);
    copy_button->setFocusPolicy(Qt::StrongFocus);

    const auto copy_icon = QIcon::fromTheme("edit-copy");

    copy_button->setIcon(copy_icon);
    copy_button->setText("Copy");

    // Fall back to text if the system icon is unavailable.
    copy_button->setToolButtonStyle(copy_icon.isNull() ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);

    copy_button->setToolTip("Copy credential");
    copy_button->setAccessibleName("Copy credential");

    // Copy the underlying value regardless of its visibility.
    connect(copy_button, &QToolButton::clicked, field,
            [field]() { QApplication::clipboard()->setText(field->text()); });

    return copy_button;
}

// CREDENTIAL VISIBILITY

void CredentialWidget::configure_visibility(QLineEdit* field) {
    // Embed the visibility action inside the credential field.
    auto* action = field->addAction(QIcon::fromTheme("view-visible"), QLineEdit::TrailingPosition);

    // Retain the action for account-wide visibility controls.
    visibility_action_ = action;

    action->setObjectName("credentialVisibilityAction");
    action->setCheckable(true);
    action->setChecked(false);
    action->setText("Show credential");
    action->setToolTip("Show credential (Ctrl+Shift+V)");

    // Keep the field and action presentation synchronised.
    connect(action, &QAction::toggled, field, [this, field, action](bool visible) {
        field->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);

        action->setIcon(QIcon::fromTheme(visible ? "view-hidden" : "view-visible"));

        const QString description = visible ? "Hide credential" : "Show credential";

        action->setText(description);
        action->setToolTip(description + " (Ctrl+Shift+V)");

        emit visibility_changed();
    });

    // Allow visibility to be toggled using the keyboard.
    auto* shortcut = new QShortcut(QKeySequence("Ctrl+Shift+V"), field);

    shortcut->setContext(Qt::WidgetShortcut);
    shortcut->setAutoRepeat(false);

    connect(shortcut, &QShortcut::activated, action, &QAction::trigger);
}

void CredentialWidget::set_secrets_visible(bool visible) {
    // Non-sensitive credentials do not have a visibility action.
    if (!visibility_action_) {
        return;
    }

    visibility_action_->setChecked(visible);
}

bool CredentialWidget::has_secrets() const noexcept { return visibility_action_ != nullptr; }

bool CredentialWidget::has_visible_secrets() const noexcept {
    return visibility_action_ && visibility_action_->isChecked();
}

// KEYBOARD NAVIGATION

const QList<QWidget*>& CredentialWidget::tab_widgets() const noexcept { return tab_widgets_; }

} // namespace ui
