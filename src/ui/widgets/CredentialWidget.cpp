#include "CredentialWidget.h"

#include "SecretEdit.h"

#include <QApplication>
#include <QClipboard>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QSizePolicy>
#include <QString>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <variant>

namespace {

// Calculate a consistent label width across all credential widgets.
int credential_label_width(QWidget* parent) {
    QLabel label{parent};

    label.setTextFormat(Qt::PlainText);

    int width = 0;

    for (const auto* text : {
             "Email",
             "Username",
             "Password",
             "Secret Q&A",
             "Recovery phrase",
             "PIN",
             "Expiry date",
             "Phone number",
         }) {

        label.setText(text);

        width = std::max(width, label.sizeHint().width());
    }

    return width;
}

} // namespace

namespace ui {

// CONSTRUCTOR
CredentialWidget::CredentialWidget(const core::Credential& credential, QWidget* parent) :
    QWidget(parent) {

    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* layout = new QGridLayout(this);

    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(8);
    layout->setVerticalSpacing(6);

    // Maintain consistent label and value columns.
    const int label_width = credential_label_width(this);

    layout->setColumnMinimumWidth(0, label_width);
    layout->setColumnStretch(0, 0);
    layout->setColumnStretch(1, 1);

    // Construct a read-only credential field with an external copy button.
    const auto create_field = [this](QLabel* label, const QString& accessible_name, const QString& value, bool secret) {
        auto* container = new QWidget(this);
        auto* field_layout = new QHBoxLayout(container);

        field_layout->setContentsMargins(0, 0, 0, 0);
        field_layout->setSpacing(6);

        // CREDENTIAL VALUE
        auto* field = new SecretEdit(container);

        field->setObjectName("credentialValueLineEdit");
        field->setAccessibleName(accessible_name);
        field->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

        field->set_secret_mode(secret);
        field->setReadOnly(true);
        field->setText(value);

        label->setBuddy(field);

        fields_.push_back(field);

        // Forward individual visibility changes to the parent.
        connect(field, &SecretEdit::visibility_changed, this, &CredentialWidget::visibility_changed);

        // COPY BUTTON
        auto* copy_button = new QToolButton(container);

        copy_button->setObjectName("copyCredentialButton");
        copy_button->setToolTip("Copy to clipboard");
        copy_button->setAccessibleName(QString{"Copy %1"}.arg(accessible_name));
        copy_button->setFocusPolicy(Qt::StrongFocus);
        copy_button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

        const auto icon = QIcon::fromTheme("edit-copy");

        if (!icon.isNull()) {
            copy_button->setIcon(icon);
            copy_button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        } else {
            // Provide a text fallback when the icon theme is unavailable.
            copy_button->setText("Copy");
            copy_button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        }

        // Copy the original value regardless of its visibility.
        connect(copy_button, &QToolButton::clicked, field,
                [field]() { QApplication::clipboard()->setText(field->text()); });

        // Preserve keyboard navigation through both controls.
        tab_widgets_.push_back(field);
        tab_widgets_.push_back(copy_button);

        // Keep the copy button outside the credential input.
        field_layout->addWidget(field, 1);
        field_layout->addWidget(copy_button, 0, Qt::AlignVCenter);

        return container;
    };

    // Construct an ordinary single-value credential.
    const auto add_field = [this, layout, label_width, &create_field](const QString& label, const QString& value,
                                                                      bool secret) {
        auto* field_label = new QLabel(label, this);

        field_label->setTextFormat(Qt::PlainText);
        field_label->setFixedWidth(label_width);
        field_label->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        auto* container = create_field(field_label, label, value, secret);

        layout->addWidget(field_label, 0, 0);
        layout->addWidget(container, 0, 1);
    };

    // Display malformed credentials without exposing their values.
    const auto show_invalid = [this, layout]() {
        auto* label = new QLabel("Invalid credential", this);

        label->setObjectName("invalidCredentialLabel");

        layout->addWidget(label, 0, 0, 1, 2);
    };

    using core::CredentialType;

    // SECRET Q&A
    // Group the question and answer under a single credential type.
    if (credential.type == CredentialType::SecretQA) {
        const auto* qa = std::get_if<core::SecretQA>(&credential.value);

        if (!qa) {
            show_invalid();
            return;
        }

        auto* type_label = new QLabel("Secret Q&A", this);

        type_label->setTextFormat(Qt::PlainText);
        type_label->setFixedWidth(label_width);
        type_label->setAlignment(Qt::AlignLeft | Qt::AlignTop);

        layout->addWidget(type_label, 0, 0, Qt::AlignTop);

        // Group the question and answer within the value column.
        auto* qa_layout = new QVBoxLayout;

        qa_layout->setContentsMargins(0, 0, 0, 0);
        qa_layout->setSpacing(4);

        // QUESTION
        auto* question_label = new QLabel("Question", this);

        auto* question_field = create_field(question_label, "Security question", qa->question, false);

        qa_layout->addWidget(question_label);
        qa_layout->addWidget(question_field);

        qa_layout->addSpacing(4);

        // ANSWER
        auto* answer_label = new QLabel("Answer", this);

        auto* answer_field = create_field(answer_label, "Security question answer", qa->answer, true);

        qa_layout->addWidget(answer_label);
        qa_layout->addWidget(answer_field);

        layout->addLayout(qa_layout, 0, 1);

        return;
    }

    // SINGLE-VALUE CREDENTIALS
    // All other credential types require a string value.
    const auto* value = std::get_if<QString>(&credential.value);

    if (!value) {
        show_invalid();
        return;
    }

    switch (credential.type) {
    case CredentialType::Email:
        add_field("Email", *value, false);
        break;

    case CredentialType::Username:
        add_field("Username", *value, false);
        break;

    case CredentialType::Password:
        add_field("Password", *value, true);
        break;

    case CredentialType::RecoveryPhrase:
        add_field("Recovery phrase", *value, true);
        break;

    case CredentialType::Pin:
        add_field("PIN", *value, true);
        break;

    case CredentialType::ExpiryDate:
        add_field("Expiry date", *value, false);
        break;

    case CredentialType::PhoneNumber:
        add_field("Phone number", *value, false);
        break;

    default:
        show_invalid();
        break;
    }
}

// CREDENTIAL VISIBILITY
void CredentialWidget::set_secrets_visible(bool visible) {
    for (auto* field : fields_) {
        if (field->is_secret()) {
            field->set_revealed(visible);
        }
    }
}

bool CredentialWidget::has_secrets() const {
    return std::ranges::any_of(fields_, [](const SecretEdit* field) { return field->is_secret(); });
}

bool CredentialWidget::has_visible_secrets() const {
    return std::ranges::any_of(fields_, [](const SecretEdit* field) { return field->is_revealed(); });
}

// KEYBOARD NAVIGATION
std::vector<QWidget*> CredentialWidget::tab_widgets() const { return tab_widgets_; }

} // namespace ui
