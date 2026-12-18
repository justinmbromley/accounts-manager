#include "AccountEditor.h"

#include "Account.h"
#include "AccountValidator.h"
#include "CredentialValidator.h"
#include "ui_AccountEditor.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDrag>
#include <QDropEvent>
#include <QEvent>
#include <QGridLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

const QString CREDENTIAL_ROW_MIME_TYPE = QStringLiteral("application/x-accounts-manager-credential-row");

// Make Enter activate the focused button without accepting a parent dialog.
void enable_enter_activation(QPushButton* button) {
    button->setFocusPolicy(Qt::StrongFocus);
    button->setAutoDefault(false);

    auto* shortcut = new QShortcut(button);
    shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});
    shortcut->setContext(Qt::WidgetShortcut);
    shortcut->setAutoRepeat(false);

    QObject::connect(shortcut, &QShortcut::activated, button, &QPushButton::click);
}

} // namespace

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
AccountEditor::AccountEditor(QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::AccountEditor>()) {
    ui_->setupUi(this);

    ui_->accountNameErrorLabel->hide();
    ui_->accountNameErrorLabel->setStyleSheet("color: #d96b6b;");
    ui_->credentialsScrollArea->setFocusPolicy(Qt::NoFocus);

    // Forward focus to the first editable field when entering the form.
    setFocusProxy(ui_->accountNameLineEdit);
    enable_enter_activation(ui_->addCredentialButton);

    QWidget::setTabOrder(ui_->accountNameLineEdit, ui_->addCredentialButton);

    connect(ui_->accountNameLineEdit, &QLineEdit::textChanged, this, &AccountEditor::refresh_validation_errors);
    connect(ui_->addCredentialButton, &QPushButton::clicked, this, &AccountEditor::add_credential_row);

    // Allow credential rows to be dropped within the editor.
    ui_->credentialsContainer->setAcceptDrops(true);
    ui_->credentialsContainer->installEventFilter(this);

    // Display the intended insertion position during dragging.
    drop_indicator_ = new QWidget(ui_->credentialsContainer);

    drop_indicator_->setAttribute(Qt::WA_TransparentForMouseEvents);

    drop_indicator_->setStyleSheet("background-color: palette(highlight);"
                                   "border-radius: 1px;");

    drop_indicator_->hide();
}

AccountEditor::~AccountEditor() = default;

// ACCOUNT INFORMATION
void AccountEditor::set_account(const core::Account& account) {
    clear();

    try {
        ui_->accountNameLineEdit->setText(account.name());

        for (const auto& credential : account.credentials()) {
            append_credential_row(&credential);
        }
    } catch (...) {
        // Do not leave a partially loaded account in the editor.
        clear();
        throw;
    }

    ui_->credentialsScrollArea->verticalScrollBar()->setValue(0);
}

void AccountEditor::clear() {
    // Immediately destroy all active credential inputs, including secrets.
    for (const auto& row : credential_rows_) {
        ui_->credentialsLayout->removeWidget(row.container);
        delete row.container;
    }

    credential_rows_.clear();

    const QSignalBlocker blocker{ui_->accountNameLineEdit};
    ui_->accountNameLineEdit->clear();
    ui_->accountNameErrorLabel->clear();
    ui_->accountNameErrorLabel->hide();
    ui_->credentialsScrollArea->verticalScrollBar()->setValue(0);
}

void AccountEditor::focus_account_name() { ui_->accountNameLineEdit->setFocus(Qt::OtherFocusReason); }

QString AccountEditor::account_name() const { return ui_->accountNameLineEdit->text().trimmed(); }

std::vector<core::Credential> AccountEditor::credentials() const {
    std::vector<core::Credential> credentials;
    credentials.reserve(credential_rows_.size());

    for (const auto& row : credential_rows_) {
        core::Credential credential;

        // Retain the identity of the row across validation and saving.
        credential.id = row.id;
        credential.type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

        if (credential.type == core::CredentialType::SecretQA) {
            credential.value = core::SecretQA{row.value_line_edit->text(), row.answer_line_edit->text()};
        } else {
            credential.value = row.value_line_edit->text();
        }

        credentials.push_back(std::move(credential));
    }

    return credentials;
}

// CREDENTIAL ROW MANAGEMENT
void AccountEditor::add_credential_row() { append_credential_row(nullptr); }

void AccountEditor::append_credential_row(const core::Credential* existing) {
    // Keep ownership local until the row has been constructed successfully.
    auto container_owner = std::make_unique<QWidget>(ui_->credentialsContainer);
    auto* container = container_owner.get();
    auto* layout = new QGridLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(8);
    layout->setVerticalSpacing(6);
    layout->setColumnStretch(2, 1);

    // DRAG HANDLE
    auto* drag_handle = new QToolButton(container);

    drag_handle->setObjectName("credentialDragHandle");
    drag_handle->setAccessibleName("Reorder credential");
    drag_handle->setToolTip("Drag to reorder (Alt+Up / Alt+Down)");

    drag_handle->setText(QStringLiteral("\u283f"));
    drag_handle->setAutoRaise(true);
    drag_handle->setFixedWidth(24);
    drag_handle->setFocusPolicy(Qt::StrongFocus);
    drag_handle->setCursor(Qt::OpenHandCursor);

    drag_handle->installEventFilter(this);

    // CREDENTIAL TYPE
    auto* type_combo_box = new QComboBox(container);
    type_combo_box->setObjectName("credentialTypeComboBox");
    type_combo_box->setAccessibleName("Credential type");
    type_combo_box->setSizeAdjustPolicy(QComboBox::AdjustToContents);

    using core::CredentialType;
    type_combo_box->addItem("Email", static_cast<int>(CredentialType::Email));
    type_combo_box->addItem("Username", static_cast<int>(CredentialType::Username));
    type_combo_box->addItem("Password", static_cast<int>(CredentialType::Password));
    type_combo_box->addItem("Secret Q&A", static_cast<int>(CredentialType::SecretQA));
    type_combo_box->addItem("Recovery phrase", static_cast<int>(CredentialType::RecoveryPhrase));
    type_combo_box->addItem("PIN", static_cast<int>(CredentialType::Pin));
    type_combo_box->addItem("Expiry date", static_cast<int>(CredentialType::ExpiryDate));
    type_combo_box->addItem("Phone number", static_cast<int>(CredentialType::PhoneNumber));

    // CREDENTIAL INPUTS
    auto* value_line_edit = new QLineEdit(container);
    value_line_edit->setObjectName("credentialValueLineEdit");
    auto* visibility_action = create_visibility_action(value_line_edit, "credentialVisibilityAction");

    auto* answer_line_edit = new QLineEdit(container);
    answer_line_edit->setObjectName("credentialAnswerLineEdit");
    answer_line_edit->setPlaceholderText("Answer");
    answer_line_edit->setAccessibleName("Security question answer");
    answer_line_edit->setEchoMode(QLineEdit::Password);
    auto* answer_visibility_action = create_visibility_action(answer_line_edit, "credentialAnswerVisibilityAction");

    // VALIDATION FEEDBACK
    auto* error_label = new QLabel(container);
    error_label->setObjectName("credentialErrorLabel");
    error_label->setTextFormat(Qt::PlainText);
    error_label->setWordWrap(true);
    error_label->setStyleSheet("color: #d96b6b;");
    error_label->hide();

    // REMOVE BUTTON
    auto* remove_button = new QPushButton(container);
    remove_button->setObjectName("removeCredentialButton");

    const auto remove_icon = QIcon::fromTheme("edit-delete");
    if (remove_icon.isNull()) {
        remove_button->setText("Remove");
    } else {
        remove_button->setIcon(remove_icon);
        remove_button->setFixedWidth(34);
    }

    remove_button->setToolTip("Remove credential");
    remove_button->setAccessibleName("Remove credential");
    enable_enter_activation(remove_button);

    layout->addWidget(drag_handle, 0, 0);
    layout->addWidget(type_combo_box, 0, 1);
    layout->addWidget(value_line_edit, 0, 2);
    layout->addWidget(remove_button, 0, 3);
    layout->addWidget(answer_line_edit, 1, 2);
    layout->addWidget(error_label, 2, 2);

    CredentialRow row{
        .container = container,
        .type_combo_box = type_combo_box,
        .value_line_edit = value_line_edit,
        .answer_line_edit = answer_line_edit,
        .visibility_action = visibility_action,
        .answer_visibility_action = answer_visibility_action,
        .error_label = error_label,
        .remove_button = remove_button,
        .drag_handle = drag_handle,
    };

    // Restore the type and identity before configuring the inputs.
    if (existing) {
        const int index = type_combo_box->findData(static_cast<int>(existing->type));
        if (index < 0) {
            throw std::runtime_error("Unsupported credential type");
        }

        row.id = existing->id;
        type_combo_box->setCurrentIndex(index);
    }

    // Configuration clears input values, so it must precede population.
    configure_credential_row(row);

    if (existing) {
        if (existing->type == CredentialType::SecretQA) {
            const auto& qa = std::get<core::SecretQA>(existing->value);
            value_line_edit->setText(qa.question);
            answer_line_edit->setText(qa.answer);
        } else {
            value_line_edit->setText(std::get<QString>(existing->value));
        }
    }

    credential_rows_.push_back(row);
    const int add_button_index = ui_->credentialsLayout->indexOf(ui_->addCredentialButton);
    ui_->credentialsLayout->insertWidget(add_button_index, container);
    container_owner.release();

    // Reconfigure and reset input when the user changes the credential type.
    connect(type_combo_box, &QComboBox::currentIndexChanged, this, [this, row]() {
        configure_credential_row(row);
        row.error_label->clear();
        row.error_label->hide();

        if (static_cast<CredentialType>(row.type_combo_box->currentData().toInt()) != CredentialType::SecretQA) {
            return;
        }

        // Scroll after the newly expanded row has been laid out.
        QTimer::singleShot(0, row.container, [this, row]() {
            if (row.container->isHidden()) {
                return;
            }

            ui_->credentialsLayout->activate();

            if (!credential_rows_.empty() && credential_rows_.back().container == row.container) {
                auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();
                scroll_bar->setValue(scroll_bar->maximum());
            } else {
                ui_->credentialsScrollArea->ensureWidgetVisible(row.container);
            }
        });
    });

    connect(value_line_edit, &QLineEdit::textChanged, this, &AccountEditor::refresh_validation_errors);
    connect(answer_line_edit, &QLineEdit::textChanged, this, &AccountEditor::refresh_validation_errors);
    connect(remove_button, &QPushButton::clicked, this, [this, container]() { remove_credential_row(container); });

    // Synchronise the keyboard navigation with the credential order
    update_tab_order();

    container->show();

    // Loading an existing account must not move focus or scroll for every row.
    if (!existing) {
        ui_->credentialsLayout->activate();
        type_combo_box->setFocus(Qt::TabFocusReason);

        QTimer::singleShot(0, container, [this, container]() {
            if (container->isHidden()) {
                return;
            }

            ui_->credentialsLayout->activate();
            auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();
            scroll_bar->setValue(scroll_bar->maximum());
        });
    }

    // KEYBOARD REORDERING
    auto* move_up_shortcut = new QShortcut(QKeySequence("Alt+Up"), container);

    move_up_shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    move_up_shortcut->setAutoRepeat(false);

    connect(move_up_shortcut, &QShortcut::activated, this, [this, container]() { move_credential_row(container, -1); });

    auto* move_down_shortcut = new QShortcut(QKeySequence("Alt+Down"), container);

    move_down_shortcut->setContext(Qt::WidgetWithChildrenShortcut);
    move_down_shortcut->setAutoRepeat(false);

    connect(move_down_shortcut, &QShortcut::activated, this,
            [this, container]() { move_credential_row(container, 1); });
}

void AccountEditor::remove_credential_row(QWidget* container) {
    const auto it = std::ranges::find_if(credential_rows_,
                                         [container](const CredentialRow& row) { return row.container == container; });

    if (it == credential_rows_.end()) {
        return;
    }

    const auto next = credential_rows_.erase(it);
    QWidget* next_focus = ui_->addCredentialButton;
    if (next != credential_rows_.end()) {
        next_focus = next->type_combo_box;
    }

    ui_->credentialsLayout->removeWidget(container);
    container->hide();
    // Disable pending row interactions while the widget awaits destruction.
    container->setEnabled(false);
    container->deleteLater();
    next_focus->setFocus(Qt::OtherFocusReason);
}

// CREDENTIAL INPUT CONFIGURATION
void AccountEditor::configure_credential_row(const CredentialRow& row) {
    using core::CredentialType;
    const auto type = static_cast<CredentialType>(row.type_combo_box->currentData().toInt());

    const QSignalBlocker value_blocker{row.value_line_edit};
    const QSignalBlocker answer_blocker{row.answer_line_edit};

    row.value_line_edit->clear();
    row.answer_line_edit->clear();
    row.value_line_edit->setEchoMode(QLineEdit::Normal);
    row.answer_line_edit->setEchoMode(QLineEdit::Password);
    row.answer_line_edit->hide();

    // Reset both visibility actions when changing credential types.
    for (auto* action : {row.visibility_action, row.answer_visibility_action}) {
        action->setChecked(false);
        action->setIcon(QIcon::fromTheme("view-visible"));
        action->setText("Show credential");
        action->setToolTip("Show credential (Ctrl+Shift+V)");
        action->setVisible(false);
    }

    switch (type) {
    case CredentialType::Username:
        row.value_line_edit->setPlaceholderText("Username");
        break;
    case CredentialType::Email:
        row.value_line_edit->setPlaceholderText("Email address");
        break;
    case CredentialType::Password:
        row.value_line_edit->setPlaceholderText("Password");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;
    case CredentialType::SecretQA:
        row.value_line_edit->setPlaceholderText("Security question");
        row.answer_line_edit->show();
        row.answer_visibility_action->setVisible(true);
        break;
    case CredentialType::RecoveryPhrase:
        row.value_line_edit->setPlaceholderText("Recovery phrase");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;
    case CredentialType::Pin:
        row.value_line_edit->setPlaceholderText("PIN");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;
    case CredentialType::ExpiryDate:
        row.value_line_edit->setPlaceholderText("Expiry date");
        break;
    case CredentialType::PhoneNumber:
        row.value_line_edit->setPlaceholderText("Phone number");
        break;
    default:
        row.value_line_edit->setPlaceholderText("Value");
        break;
    }

    row.value_line_edit->setAccessibleName(row.value_line_edit->placeholderText());
}

QAction* AccountEditor::create_visibility_action(QLineEdit* line_edit, const QString& object_name) {
    auto* action = line_edit->addAction(QIcon::fromTheme("view-visible"), QLineEdit::TrailingPosition);
    action->setObjectName(object_name);
    action->setCheckable(true);
    action->setText("Show credential");
    action->setToolTip("Show credential (Ctrl+Shift+V)");
    action->setVisible(false);

    connect(action, &QAction::triggered, line_edit, [line_edit, action](bool visible) {
        line_edit->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);
        action->setIcon(QIcon::fromTheme(visible ? "view-hidden" : "view-visible"));
        action->setText(visible ? "Hide credential" : "Show credential");
        action->setToolTip(visible ? "Hide credential (Ctrl+Shift+V)" : "Show credential (Ctrl+Shift+V)");
    });

    auto* shortcut = new QShortcut(QKeySequence("Ctrl+Shift+V"), line_edit);
    shortcut->setContext(Qt::WidgetShortcut);
    shortcut->setAutoRepeat(false);

    connect(shortcut, &QShortcut::activated, action, [action]() {
        if (action->isVisible() && action->isEnabled()) {
            action->trigger();
        }
    });

    return action;
}

// INPUT VALIDATION
bool AccountEditor::validate() {
    auto* invalid_field = validate_inputs(true);
    if (!invalid_field) {
        return true;
    }

    invalid_field->setFocus(Qt::OtherFocusReason);
    if (invalid_field != ui_->accountNameLineEdit) {
        ui_->credentialsScrollArea->ensureWidgetVisible(invalid_field);
    }

    return false;
}

QLineEdit* AccountEditor::validate_inputs(bool show_all_errors) {
    QLineEdit* first_invalid = nullptr;

    const auto update_error_label = [show_all_errors](QLabel* label, const QString& message) {
        if (!show_all_errors && label->isHidden()) {
            return;
        }

        label->setText(message);
        label->setVisible(!message.isEmpty());
    };

    const bool valid_name = core::is_valid_account_name(account_name());
    if (!valid_name) {
        first_invalid = ui_->accountNameLineEdit;
    }

    update_error_label(ui_->accountNameErrorLabel, valid_name ? QString{} : QString{"Enter an account name."});

    const auto entered_credentials = credentials();
    for (std::size_t i = 0; i < credential_rows_.size(); ++i) {
        const auto& row = credential_rows_[i];
        const auto& credential = entered_credentials[i];

        if (core::is_valid_credential(credential)) {
            update_error_label(row.error_label, QString{});
            continue;
        }

        QString message;
        QLineEdit* invalid_field = row.value_line_edit;

        switch (credential.type) {
        case core::CredentialType::Email:
            message = "Enter an email address or remove this credential.";
            break;
        case core::CredentialType::SecretQA: {
            const bool empty_question = row.value_line_edit->text().trimmed().isEmpty();
            const bool empty_answer = row.answer_line_edit->text().trimmed().isEmpty();

            if (empty_question && empty_answer) {
                message = "Enter a security question and an answer.";
            } else if (empty_question) {
                message = "Enter a security question.";
            } else if (empty_answer) {
                message = "Enter an answer to the security question.";
                invalid_field = row.answer_line_edit;
            } else {
                message = "The security question or answer is invalid.";
            }
            break;
        }
        default:
            message = QString{"Complete the %1 credential or remove it."}.arg(row.type_combo_box->currentText());
            break;
        }

        if (!first_invalid) {
            first_invalid = invalid_field;
        }

        update_error_label(row.error_label, message);
    }

    return first_invalid;
}

void AccountEditor::refresh_validation_errors() { validate_inputs(false); }

int AccountEditor::credential_row_index(QWidget* container) const {
    for (std::size_t i = 0; i < credential_rows_.size(); ++i) {
        if (credential_rows_[i].container == container) {
            return static_cast<int>(i);
        }
    }

    return -1;
}

void AccountEditor::move_credential_row(QWidget* container, int offset) {
    const int source = credential_row_index(container);

    if (source < 0) {
        return;
    }

    const int destination = source + offset;
    const int count = static_cast<int>(credential_rows_.size());

    // Reject movements outside the credential list.
    if (destination < 0 || destination >= count || destination == source) {
        return;
    }

    // Reorder the underlying credential collection.
    auto begin = credential_rows_.begin();

    if (source < destination) {
        std::rotate(begin + source, begin + source + 1, begin + destination + 1);
    } else {
        std::rotate(begin + destination, begin + source, begin + source + 1);
    }

    // Move the existing widget to its new position.
    ui_->credentialsLayout->removeWidget(container);
    ui_->credentialsLayout->insertWidget(destination, container);

    // Synchronise keyboard navigation with the new order.
    update_tab_order();

    // Ensure the moved credential remains visible.
    ui_->credentialsLayout->activate();
    ui_->credentialsScrollArea->ensureWidgetVisible(container);
}

void AccountEditor::update_tab_order() {
    QWidget* previous = ui_->accountNameLineEdit;

    for (const auto& row : credential_rows_) {
        QWidget::setTabOrder(previous, row.drag_handle);

        QWidget::setTabOrder(row.drag_handle, row.type_combo_box);

        QWidget::setTabOrder(row.type_combo_box, row.value_line_edit);

        QWidget::setTabOrder(row.value_line_edit, row.answer_line_edit);

        QWidget::setTabOrder(row.answer_line_edit, row.remove_button);

        previous = row.remove_button;
    }

    QWidget::setTabOrder(previous, ui_->addCredentialButton);
}

void AccountEditor::start_credential_drag(QWidget* container) {
    if (credential_rows_.size() < 2 || credential_row_index(container) < 0) {
        return;
    }

    dragged_row_ = container;

    auto* mime_data = new QMimeData;

    // Only identify the operation; never include credential values.
    mime_data->setData(CREDENTIAL_ROW_MIME_TYPE, QByteArray("reorder"));

    auto* drag = new QDrag(this);
    drag->setMimeData(mime_data);

    const auto index = credential_row_index(container);
    auto* handle = credential_rows_[index].drag_handle;

    // Display only the grip while dragging.
    drag->setPixmap(handle->grab());

    const QPointer<AccountEditor> guard{this};

    // Start the native drag-and-drop operation.
    drag->exec(Qt::MoveAction);

    if (!guard) {
        return;
    }

    // Clean up after either completion or cancellation.
    dragged_row_.clear();
    drop_indicator_->hide();
}

int AccountEditor::insertion_index_at(int y) const {
    for (std::size_t i = 0; i < credential_rows_.size(); ++i) {
        const auto geometry = credential_rows_[i].container->geometry();

        if (y < geometry.center().y()) {
            return static_cast<int>(i);
        }
    }

    // Insert after the final credential.
    return static_cast<int>(credential_rows_.size());
}

void AccountEditor::show_drop_indicator(int index) {
    QWidget* next_widget = ui_->addCredentialButton;

    if (index < static_cast<int>(credential_rows_.size())) {
        next_widget = credential_rows_[index].container;
    }

    const int spacing = ui_->credentialsLayout->spacing();

    const int y = std::max(0, next_widget->geometry().top() - spacing / 2);

    drop_indicator_->setGeometry(0, y, ui_->credentialsContainer->width(), 3);

    drop_indicator_->raise();
    drop_indicator_->show();
}

bool AccountEditor::eventFilter(QObject* watched, QEvent* event) {
    // DRAG HANDLE EVENTS
    if (auto* handle = qobject_cast<QToolButton*>(watched)) {
        switch (event->type()) {
        case QEvent::MouseButtonPress: {
            auto* mouse_event = static_cast<QMouseEvent*>(event);

            if (mouse_event->button() == Qt::LeftButton) {
                pressed_handle_ = handle;
                drag_start_position_ = mouse_event->position().toPoint();

                handle->setFocus(Qt::MouseFocusReason);

                return true;
            }

            break;
        }

        case QEvent::MouseMove: {
            auto* mouse_event = static_cast<QMouseEvent*>(event);

            if (pressed_handle_.data() != handle || !(mouse_event->buttons() & Qt::LeftButton)) {
                break;
            }

            const auto distance = (mouse_event->position().toPoint() - drag_start_position_).manhattanLength();

            // Distinguish dragging from an ordinary click.
            if (distance < QApplication::startDragDistance()) {
                return true;
            }

            pressed_handle_.clear();

            start_credential_drag(handle->parentWidget());

            return true;
        }

        case QEvent::MouseButtonRelease:
            if (pressed_handle_.data() == handle) {
                pressed_handle_.clear();
                return true;
            }

            break;

        default:
            break;
        }
    }

    // DROP TARGET EVENTS
    if (watched == ui_->credentialsContainer) {
        switch (event->type()) {
        case QEvent::DragEnter:
        case QEvent::DragMove:
        case QEvent::Drop: {
            auto* drop_event = static_cast<QDropEvent*>(event);

            // Only accept credential drags from this editor.
            if (!dragged_row_ || drop_event->source() != this ||
                !drop_event->mimeData()->hasFormat(CREDENTIAL_ROW_MIME_TYPE)) {

                drop_event->ignore();
                return true;
            }

            const int insertion_index = insertion_index_at(drop_event->position().toPoint().y());

            if (event->type() == QEvent::Drop) {
                const int source = credential_row_index(dragged_row_.data());

                if (source < 0) {
                    drop_event->ignore();
                    drop_indicator_->hide();
                    return true;
                }

                // Removing the original row shifts subsequent
                // insertion positions by one.
                const int destination = insertion_index > source ? insertion_index - 1 : insertion_index;

                move_credential_row(dragged_row_.data(), destination - source);

                drop_indicator_->hide();
            } else {
                show_drop_indicator(insertion_index);
            }

            drop_event->setDropAction(Qt::MoveAction);
            drop_event->accept();

            return true;
        }

        case QEvent::DragLeave:
            drop_indicator_->hide();
            event->accept();
            return true;

        default:
            break;
        }
    }

    return QWidget::eventFilter(watched, event);
}

} // namespace ui
