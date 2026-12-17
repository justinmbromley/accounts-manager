#include "AccountDialog.h"

#include "AccountValidator.h"
#include "CredentialValidator.h"
#include "ui_AccountDialog.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDebug>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

#include <memory>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
AccountDialog::AccountDialog(QWidget* parent) :
    QDialog(parent),
    ui_(std::make_unique<Ui::AccountDialog>()) {

    // Initialise the widgets defined in AccountDialog.ui.
    ui_->setupUi(this);

    ui_->accountNameErrorLabel->hide();
    ui_->accountNameErrorLabel->setStyleSheet("color: #d96b6b;");

    // Its child widgets remain accessible through keyboard navigation.
    ui_->credentialsScrollArea->setFocusPolicy(Qt::NoFocus);

    // Allow keyboard navigation and Enter activation.
    ui_->addCredentialButton->setFocusPolicy(Qt::StrongFocus);
    ui_->addCredentialButton->setAutoDefault(true);

    // Retrieve the dialog confirmation and cancellation buttons.
    auto* accept_button = ui_->buttonBox->button(QDialogButtonBox::Ok);
    auto* cancel_button = ui_->buttonBox->button(QDialogButtonBox::Cancel);

    // Set OK as the default confirmation action.
    accept_button->setDefault(true);

    // Establish the initial keyboard navigation order.
    QWidget::setTabOrder(ui_->accountNameLineEdit, ui_->addCredentialButton);
    QWidget::setTabOrder(ui_->addCredentialButton, accept_button);
    QWidget::setTabOrder(accept_button, cancel_button);

    // Update previously displayed validation errors.
    connect(ui_->accountNameLineEdit, &QLineEdit::textChanged, this, &AccountDialog::refresh_validation_errors);

    // Create a credential input row when the add button is clicked.
    connect(ui_->addCredentialButton, &QPushButton::clicked, this, &AccountDialog::add_credential_row);

    // Begin with the account name input focused.
    ui_->accountNameLineEdit->setFocus();

    // DEBUG: Monitor changes to the scrollbar range and position.
    auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();

    connect(scroll_bar, &QScrollBar::rangeChanged, this,
            [](int minimum, int maximum) { qDebug() << "Scrollbar range changed:" << minimum << maximum; });

    connect(scroll_bar, &QScrollBar::valueChanged, this,
            [](int value) { qDebug() << "Scrollbar value changed:" << value; });
}

AccountDialog::~AccountDialog() = default;

// ACCOUNT INFORMATION
QString AccountDialog::account_name() const {
    // Remove leading and trailing whitespace from the account name.
    return ui_->accountNameLineEdit->text().trimmed();
}

std::vector<core::Credential> AccountDialog::credentials() const {
    std::vector<core::Credential> credentials;

    // Reserve enough space for all currently available credential rows.
    credentials.reserve(credential_rows_.size());

    // Construct a domain credential from each credential input row.
    for (const auto& row : credential_rows_) {
        // Retrieve the credential type associated with the selected item.
        const auto type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

        if (type == core::CredentialType::SecretQA) {
            // Security questions contain both a question and an answer.
            credentials.emplace_back(type, core::SecretQA{row.value_line_edit->text(), row.answer_line_edit->text()});
        } else {
            // Other credential types contain a single string value.
            credentials.emplace_back(type, row.value_line_edit->text());
        }
    }

    return credentials;
}

// DIALOG ACCEPTANCE
void AccountDialog::accept() {
    // Validate all input and display any validation errors.
    auto* invalid_field = validate_inputs(true);

    // Prevent acceptance if any supplied information is invalid.
    if (invalid_field) {
        // Focus the first invalid input.
        invalid_field->setFocus(Qt::OtherFocusReason);

        // Ensure invalid credentials are visible in the scroll area.
        if (invalid_field != ui_->accountNameLineEdit) {
            ui_->credentialsScrollArea->ensureWidgetVisible(invalid_field);
        }

        return;
    }

    // Accept and close the dialog once all input is valid.
    QDialog::accept();
}

// CREDENTIAL ROW MANAGEMENT
void AccountDialog::add_credential_row() {
    // Create a container to hold the widgets belonging to this credential.
    auto* container = new QWidget(ui_->credentialsContainer);

    // Arrange each credential into three columns: type, value and actions.
    auto* layout = new QGridLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(8);
    layout->setVerticalSpacing(6);

    // Allow the credential value field to occupy the remaining space.
    layout->setColumnStretch(1, 1);

    // Create the credential type selector.
    auto* type_combo_box = new QComboBox(container);
    type_combo_box->setObjectName("credentialTypeComboBox");

    // Associate each displayed option with its corresponding credential type.
    type_combo_box->addItem("Email", static_cast<int>(core::CredentialType::Email));
    type_combo_box->addItem("Username", static_cast<int>(core::CredentialType::Username));
    type_combo_box->addItem("Password", static_cast<int>(core::CredentialType::Password));
    type_combo_box->addItem("Secret Q&A", static_cast<int>(core::CredentialType::SecretQA));
    type_combo_box->addItem("Recovery phrase", static_cast<int>(core::CredentialType::RecoveryPhrase));
    type_combo_box->addItem("PIN", static_cast<int>(core::CredentialType::Pin));
    type_combo_box->addItem("Expiry date", static_cast<int>(core::CredentialType::ExpiryDate));
    type_combo_box->addItem("Phone number", static_cast<int>(core::CredentialType::PhoneNumber));

    // Keep the type selector wide enough to display every credential type.
    type_combo_box->setSizeAdjustPolicy(QComboBox::AdjustToContents);

    // Create the primary input field for the credential value.
    auto* value_line_edit = new QLineEdit(container);
    value_line_edit->setObjectName("credentialValueLineEdit");

    // Attach visibility functionality to the primary input.
    auto* visibility_action = create_visibility_action(value_line_edit, "credentialVisibilityAction");

    // Create an additional input field for security question answers.
    auto* answer_line_edit = new QLineEdit(container);
    answer_line_edit->setObjectName("credentialAnswerLineEdit");
    answer_line_edit->setPlaceholderText("Answer");
    answer_line_edit->setEchoMode(QLineEdit::Password);

    // Attach visibility functionality to the security answer.
    auto* answer_visibility_action = create_visibility_action(answer_line_edit, "credentialAnswerVisibilityAction");

    // Create a label for displaying credential validation errors.
    auto* error_label = new QLabel(container);
    error_label->setObjectName("credentialErrorLabel");
    error_label->setTextFormat(Qt::PlainText);
    error_label->setWordWrap(true);
    error_label->setStyleSheet("color: #d96b6b;");

    // Hide validation feedback until submission is attempted.
    error_label->hide();

    // Create a compact button for removing this credential.
    auto* remove_button = new QPushButton(container);
    remove_button->setObjectName("removeCredentialButton");

    // Retrieve the delete icon from the system icon theme.
    const auto remove_icon = QIcon::fromTheme("edit-delete");

    // Fall back to text if the icon is unavailable.
    if (remove_icon.isNull()) {
        remove_button->setText("Remove");
    } else {
        remove_button->setIcon(remove_icon);
        remove_button->setFixedWidth(34);
    }

    // Provide a description for mouse and assistive technology users.
    remove_button->setToolTip("Remove credential");
    remove_button->setAccessibleName("Remove credential");

    // Allow the remove button to receive keyboard focus.
    remove_button->setFocusPolicy(Qt::StrongFocus);
    remove_button->setAutoDefault(true);

    // Explicitly handle Enter and Return when the remove button has focus.
    auto* remove_shortcut = new QShortcut(remove_button);

    remove_shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});

    // Restrict the shortcut to this particular remove button.
    remove_shortcut->setContext(Qt::WidgetShortcut);
    remove_shortcut->setAutoRepeat(false);

    // Perform the same action as clicking the remove button.
    connect(remove_shortcut, &QShortcut::activated, remove_button, &QPushButton::click);

    // Arrange the credential type, value and remove button on one row.
    layout->addWidget(type_combo_box, 0, 0);
    layout->addWidget(value_line_edit, 0, 1);
    layout->addWidget(remove_button, 0, 2);

    // Security question answers appear below the primary value field.
    layout->addWidget(answer_line_edit, 1, 1);

    // Display validation feedback beneath the credential input fields.
    layout->addWidget(error_label, 2, 1);

    // Group the related widgets and actions into a credential row.
    const CredentialRow row{container,         type_combo_box,           value_line_edit, answer_line_edit,
                            visibility_action, answer_visibility_action, error_label};

    // Track the credential row for later retrieval and validation.
    credential_rows_.push_back(row);

    // Insert the new credential immediately before the add button.
    const int add_button_index = ui_->credentialsLayout->indexOf(ui_->addCredentialButton);

    ui_->credentialsLayout->insertWidget(add_button_index, container);

    // Configure the input fields for the initially selected credential type.
    configure_credential_row(row);

    // Reconfigure the input fields when the credential type changes.
    connect(type_combo_box, &QComboBox::currentIndexChanged, this, [this, row](int) {
        configure_credential_row(row);

        // Reset validation feedback for the newly selected type.
        row.error_label->clear();
        row.error_label->hide();

        const auto type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

        // Only adjust scrolling when the credential row expands.
        if (type != core::CredentialType::SecretQA) {
            return;
        }

        // Defer scrolling until the layout geometry has updated.
        QTimer::singleShot(0, row.container, [this, row]() {
            // Keep the add button visible if the final row expands.
            if (!credential_rows_.empty() && credential_rows_.back().container == row.container) {

                auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();

                scroll_bar->setValue(scroll_bar->maximum());
            } else {
                // Reveal the expanded row without jumping to the bottom.
                ui_->credentialsScrollArea->ensureWidgetVisible(row.container);
            }
        });
    });

    // Update existing validation feedback when the value changes.
    connect(value_line_edit, &QLineEdit::textChanged, this, &AccountDialog::refresh_validation_errors);

    // Update existing validation feedback when the answer changes.
    connect(answer_line_edit, &QLineEdit::textChanged, this, &AccountDialog::refresh_validation_errors);

    // Remove this particular credential when its remove button is clicked.
    connect(remove_button, &QPushButton::clicked, this, [this, container]() { remove_credential_row(container); });

    // Identify the widget that should precede the new credential.
    QWidget* previous_widget = ui_->accountNameLineEdit;

    // If another credential exists, insert the new credential
    // after the previous credential's remove button.
    if (credential_rows_.size() > 1) {
        const auto& previous_row = credential_rows_[credential_rows_.size() - 2];

        previous_widget = previous_row.container->findChild<QPushButton*>("removeCredentialButton");
    }

    // Insert the new credential into the keyboard navigation order.
    QWidget::setTabOrder(previous_widget, type_combo_box);
    QWidget::setTabOrder(type_combo_box, value_line_edit);
    QWidget::setTabOrder(value_line_edit, answer_line_edit);
    QWidget::setTabOrder(answer_line_edit, remove_button);

    // The add button follows the final credential row.
    QWidget::setTabOrder(remove_button, ui_->addCredentialButton);

    // Retrieve the scrollbar before assigning focus.
    auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();

    const auto row_number = credential_rows_.size();

    qDebug() << "Adding credential:" << row_number;

    qDebug() << "Before focus:" << scroll_bar->value() << scroll_bar->maximum();

    // Focus the newly added credential type selector.
    type_combo_box->setFocus(Qt::TabFocusReason);

    qDebug() << "After focus:" << scroll_bar->value() << scroll_bar->maximum();

    // Defer scrolling and observe the scrollbar state.
    QTimer::singleShot(0, container, [scroll_bar, row_number]() {
        qDebug() << "Timer executed for credential:" << row_number << "Value:" << scroll_bar->value()
                 << "Maximum:" << scroll_bar->maximum();

        scroll_bar->setValue(scroll_bar->maximum());

        qDebug() << "Scrolled to:" << scroll_bar->value() << scroll_bar->maximum();
    });
}

void AccountDialog::remove_credential_row(QWidget* container) {
    // Remove the credential row from the tracked collection.
    std::erase_if(credential_rows_, [container](const CredentialRow& row) { return row.container == container; });

    // Remove the container from the credentials layout.
    ui_->credentialsLayout->removeWidget(container);

    // Immediately hide the credential row from the user.
    container->hide();

    // Schedule the container and its child widgets for destruction.
    container->deleteLater();
}

// CREDENTIAL INPUT CONFIGURATION

void AccountDialog::configure_credential_row(const CredentialRow& row) {
    // Retrieve the selected credential type.
    const auto type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

    // Prevent intermediate text changes from triggering validation.
    const QSignalBlocker value_blocker{row.value_line_edit};
    const QSignalBlocker answer_blocker{row.answer_line_edit};

    // Clear previous input when switching credential types.
    row.value_line_edit->setText(QString{});
    row.answer_line_edit->setText(QString{});

    // Restore the default input configuration.
    row.value_line_edit->setEchoMode(QLineEdit::Normal);
    row.answer_line_edit->setEchoMode(QLineEdit::Password);
    row.answer_line_edit->hide();

    // Reset both visibility actions whenever the credential type changes.
    for (auto* action : {row.visibility_action, row.answer_visibility_action}) {
        action->setChecked(false);
        action->setIcon(QIcon::fromTheme("view-visible"));
        action->setText("Show credential");
        action->setToolTip("Show credential (Ctrl+Shift+V)");
        action->setVisible(false);
    }

    // Configure the input fields according to the credential type.
    switch (type) {
    case core::CredentialType::Username:
        row.value_line_edit->setPlaceholderText("Username");
        break;

    case core::CredentialType::Email:
        row.value_line_edit->setPlaceholderText("Email address");
        break;

    case core::CredentialType::Password:
        row.value_line_edit->setPlaceholderText("Password");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;

    case core::CredentialType::SecretQA:
        // The security question remains visible.
        row.value_line_edit->setPlaceholderText("Security question");

        // Display the masked answer field with its visibility action.
        row.answer_line_edit->show();
        row.answer_visibility_action->setVisible(true);
        break;

    case core::CredentialType::RecoveryPhrase:
        row.value_line_edit->setPlaceholderText("Recovery phrase");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;

    case core::CredentialType::Pin:
        row.value_line_edit->setPlaceholderText("PIN");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        row.visibility_action->setVisible(true);
        break;

    case core::CredentialType::ExpiryDate:
        row.value_line_edit->setPlaceholderText("Expiry date");
        break;

    case core::CredentialType::PhoneNumber:
        row.value_line_edit->setPlaceholderText("Phone number");
        break;

    default:
        row.value_line_edit->setPlaceholderText("Value");
        break;
    }
}

QAction* AccountDialog::create_visibility_action(QLineEdit* line_edit, const QString& object_name) {
    // Add a visibility action inside the input field.
    auto* action = line_edit->addAction(QIcon::fromTheme("view-visible"), QLineEdit::TrailingPosition);

    action->setObjectName(object_name);
    action->setCheckable(true);
    action->setText("Show credential");
    action->setToolTip("Show credential (Ctrl+Shift+V)");

    // Hide the action until it is required by a sensitive field.
    action->setVisible(false);

    // Toggle between masked and visible input.
    connect(action, &QAction::triggered, line_edit, [line_edit, action](bool visible) {
        line_edit->setEchoMode(visible ? QLineEdit::Normal : QLineEdit::Password);

        // Update the icon according to the current visibility.
        action->setIcon(QIcon::fromTheme(visible ? "view-hidden" : "view-visible"));

        // Update the action description.
        action->setText(visible ? "Hide credential" : "Show credential");
        action->setToolTip(visible ? "Hide credential (Ctrl+Shift+V)" : "Show credential (Ctrl+Shift+V)");
    });

    // Allow keyboard users to toggle credential visibility.
    auto* shortcut = new QShortcut(QKeySequence("Ctrl+Shift+V"), line_edit);

    // Only activate the shortcut when this input field has focus.
    shortcut->setContext(Qt::WidgetShortcut);
    shortcut->setAutoRepeat(false);

    // Only toggle visibility for sensitive credential fields.
    connect(shortcut, &QShortcut::activated, action, [action]() {
        if (action->isVisible() && action->isEnabled()) {
            action->trigger();
        }
    });

    return action;
}

// INPUT VALIDATION
QLineEdit* AccountDialog::validate_inputs(bool show_all_errors) {
    // Track the first invalid input field.
    QLineEdit* first_invalid = nullptr;

    // Only display new errors when submission is attempted.
    const auto update_error_label = [show_all_errors](QLabel* label, const QString& message) {
        if (!show_all_errors && label->isHidden()) {
            return;
        }

        label->setText(message);
        label->setVisible(!message.isEmpty());
    };

    // Validate the account name.
    const bool valid_name = core::is_valid_account_name(account_name());

    if (!valid_name) {
        first_invalid = ui_->accountNameLineEdit;
    }

    update_error_label(ui_->accountNameErrorLabel, valid_name ? QString{} : QString{"Enter an account name."});

    // Construct credentials from the current input.
    const auto entered_credentials = credentials();

    // Validate each credential independently.
    for (std::size_t i = 0; i < credential_rows_.size(); ++i) {
        const auto& row = credential_rows_[i];
        const auto& credential = entered_credentials[i];

        // Clear validation feedback for valid credentials.
        if (core::is_valid_credential(credential)) {
            update_error_label(row.error_label, QString{});
            continue;
        }

        QString message;
        QLineEdit* invalid_field = row.value_line_edit;

        // Retrieve the selected credential type.
        const auto type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

        switch (type) {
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

        // Preserve the first invalid field.
        if (!first_invalid) {
            first_invalid = invalid_field;
        }

        // Display or update validation feedback.
        update_error_label(row.error_label, message);
    }

    // Return nullptr if all input is valid.
    return first_invalid;
}

void AccountDialog::refresh_validation_errors() {
    // Update existing errors without displaying new ones.
    validate_inputs(false);
}

} // namespace ui
