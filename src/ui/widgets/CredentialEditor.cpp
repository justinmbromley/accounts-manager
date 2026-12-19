#include "CredentialEditor.h"

#include "CredentialValidator.h"
#include "SecretEdit.h"
#include "ui_CredentialEditor.h"

#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QString>
#include <QToolButton>

#include <stdexcept>
#include <variant>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
CredentialEditor::CredentialEditor(QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::CredentialEditor>()) {
    ui_->setupUi(this);

    // CREDENTIAL TYPES
    using core::CredentialType;

    ui_->typeComboBox->addItem("Email", static_cast<int>(CredentialType::Email));
    ui_->typeComboBox->addItem("Username", static_cast<int>(CredentialType::Username));
    ui_->typeComboBox->addItem("Password", static_cast<int>(CredentialType::Password));
    ui_->typeComboBox->addItem("Secret Q&A", static_cast<int>(CredentialType::SecretQA));
    ui_->typeComboBox->addItem("Recovery phrase", static_cast<int>(CredentialType::RecoveryPhrase));
    ui_->typeComboBox->addItem("PIN", static_cast<int>(CredentialType::Pin));
    ui_->typeComboBox->addItem("Expiry date", static_cast<int>(CredentialType::ExpiryDate));
    ui_->typeComboBox->addItem("Phone number", static_cast<int>(CredentialType::PhoneNumber));

    // REMOVE BUTTON
    const auto icon = QIcon::fromTheme("edit-delete");

    if (!icon.isNull()) {
        ui_->removeButton->setIcon(icon);
        ui_->removeButton->setText(QString{});
        ui_->removeButton->setFixedWidth(34);
    }

    connect(ui_->removeButton, &QPushButton::clicked, this, &CredentialEditor::remove_requested);

    // Make Enter activate the remove button without accepting a dialog.
    auto* enter_shortcut = new QShortcut(ui_->removeButton);

    enter_shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});

    enter_shortcut->setContext(Qt::WidgetShortcut);
    enter_shortcut->setAutoRepeat(false);

    connect(enter_shortcut, &QShortcut::activated, ui_->removeButton, &QPushButton::click);

    // INPUT CONFIGURATION
    connect(ui_->typeComboBox, &QComboBox::currentIndexChanged, this, [this]() {
        configure_inputs();

        const auto type = static_cast<CredentialType>(ui_->typeComboBox->currentData().toInt());

        // Notify the list when the row expands to include an answer.
        if (type == CredentialType::SecretQA) {
            emit expanded();
        }

        emit changed();
    });

    const auto on_input_changed = [this]() {
        refresh_validation_error();
        emit changed();
    };

    connect(ui_->valueLineEdit, &QLineEdit::textChanged, this, on_input_changed);

    connect(ui_->answerLineEdit, &QLineEdit::textChanged, this, on_input_changed);

    // KEYBOARD REORDERING
    auto* move_up = new QShortcut(QKeySequence("Alt+Up"), this);
    auto* move_down = new QShortcut(QKeySequence("Alt+Down"), this);

    move_up->setContext(Qt::WidgetWithChildrenShortcut);
    move_down->setContext(Qt::WidgetWithChildrenShortcut);

    move_up->setAutoRepeat(false);
    move_down->setAutoRepeat(false);

    connect(move_up, &QShortcut::activated, this, [this]() { emit move_requested(-1); });

    connect(move_down, &QShortcut::activated, this, [this]() { emit move_requested(1); });

    // DRAG HANDLE
    ui_->dragHandle->installEventFilter(this);

    // Configure the initial credential type.
    configure_inputs();
}

CredentialEditor::~CredentialEditor() = default;

// CREDENTIAL INFORMATION
void CredentialEditor::set_credential(const core::Credential& credential) {
    const int index = ui_->typeComboBox->findData(static_cast<int>(credential.type));

    if (index < 0) {
        throw std::runtime_error("Unsupported credential type");
    }

    // Prevent change notifications while restoring an existing credential.
    const QSignalBlocker type_blocker{ui_->typeComboBox};
    const QSignalBlocker value_blocker{ui_->valueLineEdit};
    const QSignalBlocker answer_blocker{ui_->answerLineEdit};

    // Preserve the credential's original identity.
    id_ = credential.id;

    ui_->typeComboBox->setCurrentIndex(index);

    // Configure the inputs before restoring their values.
    configure_inputs();

    if (credential.type == core::CredentialType::SecretQA) {
        const auto& qa = std::get<core::SecretQA>(credential.value);

        ui_->valueLineEdit->setText(qa.question);
        ui_->answerLineEdit->setText(qa.answer);
    } else {
        ui_->valueLineEdit->setText(std::get<QString>(credential.value));
    }
}

core::Credential CredentialEditor::credential() const {
    core::Credential credential;

    // Retain the same identity across validation and saving.
    credential.id = id_;

    credential.type = static_cast<core::CredentialType>(ui_->typeComboBox->currentData().toInt());

    if (credential.type == core::CredentialType::SecretQA) {
        credential.value = core::SecretQA{ui_->valueLineEdit->text(), ui_->answerLineEdit->text()};
    } else {
        credential.value = ui_->valueLineEdit->text();
    }

    return credential;
}

// INPUT CONFIGURATION
void CredentialEditor::configure_inputs() {
    using core::CredentialType;

    const auto type = static_cast<CredentialType>(ui_->typeComboBox->currentData().toInt());

    // Prevent validation and change notifications during configuration.
    const QSignalBlocker value_blocker{ui_->valueLineEdit};
    const QSignalBlocker answer_blocker{ui_->answerLineEdit};

    // Reset values when changing credential types.
    ui_->valueLineEdit->clear();
    ui_->answerLineEdit->clear();

    // Determine whether the primary input contains a secret.
    const bool secret =
        type == CredentialType::Password || type == CredentialType::RecoveryPhrase || type == CredentialType::Pin;

    // SecretEdit manages masking and visibility actions.
    ui_->valueLineEdit->set_secret_mode(secret);
    ui_->answerLineEdit->set_secret_mode(true);

    // Security questions require labelled question and answer fields.
    const bool is_qa = type == CredentialType::SecretQA;

    ui_->questionLabel->setVisible(is_qa);
    ui_->answerLabel->setVisible(is_qa);
    ui_->answerLineEdit->setVisible(is_qa);

    QString placeholder;

    switch (type) {
    case CredentialType::Email:
        placeholder = "Email address";
        break;

    case CredentialType::Username:
        placeholder = "Username";
        break;

    case CredentialType::Password:
        placeholder = "Password";
        break;

    case CredentialType::SecretQA:
        placeholder = "Security question";
        break;

    case CredentialType::RecoveryPhrase:
        placeholder = "Recovery phrase";
        break;

    case CredentialType::Pin:
        placeholder = "PIN";
        break;

    case CredentialType::ExpiryDate:
        placeholder = "Expiry date";
        break;

    case CredentialType::PhoneNumber:
        placeholder = "Phone number";
        break;

    default:
        placeholder = "Value";
        break;
    }

    ui_->valueLineEdit->setPlaceholderText(placeholder);
    ui_->valueLineEdit->setAccessibleName(placeholder);

    // Discard validation errors associated with the previous type.
    ui_->errorLabel->clear();
    ui_->errorLabel->hide();
}

// VALIDATION
QWidget* CredentialEditor::validate(bool show_errors) {
    const auto entered = credential();

    QString message;
    QWidget* invalid_field = nullptr;

    if (!core::is_valid_credential(entered)) {
        invalid_field = ui_->valueLineEdit;

        switch (entered.type) {
        case core::CredentialType::Email:
            message = "Enter an email address or remove this credential.";
            break;

        case core::CredentialType::SecretQA: {
            const auto& qa = std::get<core::SecretQA>(entered.value);

            const bool empty_question = qa.question.trimmed().isEmpty();
            const bool empty_answer = qa.answer.trimmed().isEmpty();

            if (empty_question && empty_answer) {
                message = "Enter a security question and an answer.";
            } else if (empty_question) {
                message = "Enter a security question.";
            } else if (empty_answer) {
                message = "Enter an answer to the security question.";
                invalid_field = ui_->answerLineEdit;
            } else {
                message = "The security question or answer is invalid.";
            }

            break;
        }

        default:
            message = QString{"Complete the %1 credential or remove it."}.arg(ui_->typeComboBox->currentText());
            break;
        }
    }

    // Only introduce new errors during explicit validation.
    if (show_errors || !ui_->errorLabel->isHidden()) {
        ui_->errorLabel->setText(message);
        ui_->errorLabel->setVisible(!message.isEmpty());
    }

    return invalid_field;
}

void CredentialEditor::refresh_validation_error() { validate(false); }

// KEYBOARD NAVIGATION
void CredentialEditor::focus_type() { ui_->typeComboBox->setFocus(Qt::OtherFocusReason); }

std::vector<QWidget*> CredentialEditor::tab_widgets() const {
    return {ui_->dragHandle, ui_->typeComboBox, ui_->valueLineEdit, ui_->answerLineEdit, ui_->removeButton};
}

// DRAG AND DROP
QPixmap CredentialEditor::drag_pixmap() const {
    // Never include credential values in the drag preview.
    return ui_->dragHandle->grab();
}

// EVENT FILTER
bool CredentialEditor::eventFilter(QObject* watched, QEvent* event) {
    // Only intercept events belonging to the drag handle.
    if (watched != ui_->dragHandle) {
        return QWidget::eventFilter(watched, event);
    }

    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto* mouse_event = static_cast<QMouseEvent*>(event);

        if (mouse_event->button() == Qt::LeftButton) {
            drag_pressed_ = true;
            drag_start_position_ = mouse_event->position().toPoint();

            ui_->dragHandle->setFocus(Qt::MouseFocusReason);

            return true;
        }

        break;
    }

    case QEvent::MouseMove: {
        auto* mouse_event = static_cast<QMouseEvent*>(event);

        if (!drag_pressed_ || !(mouse_event->buttons() & Qt::LeftButton)) {
            break;
        }

        const auto distance = (mouse_event->position().toPoint() - drag_start_position_).manhattanLength();

        // Distinguish dragging from an ordinary click.
        if (distance < QApplication::startDragDistance()) {
            return true;
        }

        drag_pressed_ = false;

        // Delegate the actual drag operation to CredentialListEditor.
        emit drag_requested();

        return true;
    }

    case QEvent::MouseButtonRelease:
        if (drag_pressed_) {
            drag_pressed_ = false;
            return true;
        }

        break;

    default:
        break;
    }

    return QWidget::eventFilter(watched, event);
}

} // namespace ui
