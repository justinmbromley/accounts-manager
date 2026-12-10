#include "AccountDialog.h"

#include "CredentialValidator.h"
#include "ui_AccountDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <memory>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR

AccountDialog::AccountDialog(QWidget* parent) :
    QDialog(parent),
    ui_(std::make_unique<Ui::AccountDialog>()) {

    // Initialise the widgets defined in AccountDialog.ui.
    ui_->setupUi(this);

    // Revalidate the dialog whenever the account name changes.
    connect(ui_->accountNameLineEdit, &QLineEdit::textChanged, this, &AccountDialog::update_accept_button);

    // Create a credential input row when the add button is clicked.
    connect(ui_->addCredentialButton, &QPushButton::clicked, this, &AccountDialog::add_credential_row);

    // Initialise the confirmation button based on the current input.
    update_accept_button();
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
    // Prevent acceptance if the account name or credentials are invalid.
    if (!can_accept()) {
        return;
    }

    // Accept and close the dialog using QDialog's default behaviour.
    QDialog::accept();
}

// CREDENTIAL ROW MANAGEMENT

void AccountDialog::add_credential_row() {
    // Create a container to hold the widgets belonging to this credential.
    auto* container = new QWidget(ui_->credentialsContainer);

    // Arrange the credential input fields vertically.
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    // Arrange the credential type selector and remove button horizontally.
    auto* header_layout = new QHBoxLayout();

    // Create the credential type selector.
    auto* type_combo_box = new QComboBox(container);
    type_combo_box->setObjectName("credentialTypeComboBox");

    // Associate each displayed option with its corresponding credential type.
    type_combo_box->addItem("Username", static_cast<int>(core::CredentialType::Username));

    type_combo_box->addItem("Email", static_cast<int>(core::CredentialType::Email));

    type_combo_box->addItem("Password", static_cast<int>(core::CredentialType::Password));

    type_combo_box->addItem("Secret Q&A", static_cast<int>(core::CredentialType::SecretQA));

    type_combo_box->addItem("Recovery phrase", static_cast<int>(core::CredentialType::RecoveryPhrase));

    type_combo_box->addItem("PIN", static_cast<int>(core::CredentialType::Pin));

    type_combo_box->addItem("Expiry date", static_cast<int>(core::CredentialType::ExpiryDate));

    type_combo_box->addItem("Phone number", static_cast<int>(core::CredentialType::PhoneNumber));

    // Create a button for removing this credential row.
    auto* remove_button = new QPushButton("Remove", container);
    remove_button->setObjectName("removeCredentialButton");
    remove_button->setAutoDefault(false);

    // Add the type selector and remove button to the header layout.
    header_layout->addWidget(type_combo_box, 1);
    header_layout->addWidget(remove_button);

    // Create the primary input field for the credential value.
    auto* value_line_edit = new QLineEdit(container);
    value_line_edit->setObjectName("credentialValueLineEdit");

    // Create an additional input field for security question answers.
    auto* answer_line_edit = new QLineEdit(container);
    answer_line_edit->setObjectName("credentialAnswerLineEdit");
    answer_line_edit->setPlaceholderText("Answer");
    answer_line_edit->setEchoMode(QLineEdit::Password);

    // Arrange the header and input fields within the container.
    layout->addLayout(header_layout);
    layout->addWidget(value_line_edit);
    layout->addWidget(answer_line_edit);

    // Group the related widgets into a credential row.
    const CredentialRow row{container, type_combo_box, value_line_edit, answer_line_edit};

    // Track the credential row for later retrieval and validation.
    credential_rows_.push_back(row);

    // Insert the credential row before the existing vertical spacer.
    ui_->credentialsLayout->insertWidget(ui_->credentialsLayout->count() - 1, container);

    // Configure the input fields for the initially selected credential type.
    configure_credential_row(row);

    // Reconfigure the input fields when the credential type changes.
    connect(type_combo_box, &QComboBox::currentIndexChanged, this, [this, row](int) {
        configure_credential_row(row);
        update_accept_button();
    });

    // Revalidate the dialog whenever the credential value changes.
    connect(value_line_edit, &QLineEdit::textChanged, this, &AccountDialog::update_accept_button);

    // Revalidate the dialog whenever the security question answer changes.
    connect(answer_line_edit, &QLineEdit::textChanged, this, &AccountDialog::update_accept_button);

    // Remove this particular credential when its remove button is clicked.
    connect(remove_button, &QPushButton::clicked, this, [this, container]() { remove_credential_row(container); });

    // A newly added empty credential prevents confirmation.
    update_accept_button();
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

    // Revalidate the dialog using the remaining credentials.
    update_accept_button();
}

// CREDENTIAL INPUT CONFIGURATION

void AccountDialog::configure_credential_row(const CredentialRow& row) {
    // Retrieve the credential type associated with the selected item.
    const auto type = static_cast<core::CredentialType>(row.type_combo_box->currentData().toInt());

    // Prevent intermediate text changes from repeatedly triggering validation.
    const QSignalBlocker value_blocker{row.value_line_edit};
    const QSignalBlocker answer_blocker{row.answer_line_edit};

    // Clear previous input when switching credential types.
    // This also resets the line edits' undo and redo history.
    row.value_line_edit->setText(QString{});
    row.answer_line_edit->setText(QString{});

    // Restore the default input configuration.
    row.value_line_edit->setEchoMode(QLineEdit::Normal);
    row.answer_line_edit->hide();

    // Configure the input fields according to the selected credential type.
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
        break;

    case core::CredentialType::SecretQA:
        // Security questions require both a question and an answer.
        row.value_line_edit->setPlaceholderText("Security question");
        row.answer_line_edit->show();
        break;

    case core::CredentialType::RecoveryPhrase:
        row.value_line_edit->setPlaceholderText("Recovery phrase");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
        break;

    case core::CredentialType::Pin:
        row.value_line_edit->setPlaceholderText("PIN");
        row.value_line_edit->setEchoMode(QLineEdit::Password);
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

// INPUT VALIDATION

bool AccountDialog::can_accept() const {
    // An account must have a non-empty name.
    if (account_name().isEmpty()) {
        return false;
    }

    // Retrieve the credentials constructed from the current input.
    const auto entered_credentials = credentials();

    // Ensure every supplied credential satisfies the domain validation rules.
    // An empty credential collection is valid because credentials are optional.
    return std::ranges::all_of(
        entered_credentials, [](const core::Credential& credential) { return core::is_valid_credential(credential); });
}

void AccountDialog::update_accept_button() {
    // Retrieve the standard confirmation button.
    auto* accept_button = ui_->buttonBox->button(QDialogButtonBox::Ok);

    // Enable confirmation only when the dialog contains valid input.
    accept_button->setEnabled(can_accept());
}

} // namespace ui
