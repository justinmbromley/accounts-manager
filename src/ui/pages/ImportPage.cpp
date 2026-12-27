#include "ImportPage.h"

#include "AccountService.h"
#include "ui_ImportPage.h"

#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QIODevice>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>

namespace ui {

namespace {

// Limit the amount of untrusted data loaded into memory.
constexpr qint64 MAX_IMPORT_SIZE = 32 * 1024 * 1024;

} // namespace

// CONSTRUCTOR AND DESTRUCTOR
ImportPage::ImportPage(core::AccountService& service, QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::ImportPage>()),
    service_(service) {

    ui_->setupUi(this);

    // IMPORT FORMAT
    connect(ui_->csvRadioButton, &QRadioButton::toggled, this, &ImportPage::on_format_changed);

    // SOURCE
    connect(ui_->browseButton, &QPushButton::clicked, this, &ImportPage::browse_source);

    connect(ui_->sourceLineEdit, &QLineEdit::textChanged, this, &ImportPage::update_import_button);

    // IMPORT ACTION
    connect(ui_->importAccountsButton, &QPushButton::clicked, this, &ImportPage::import_accounts);

    // INITIAL STATE
    ui_->jsonRadioButton->setChecked(true);

    on_format_changed();
}

ImportPage::~ImportPage() = default;

// IMPORT FORMAT
void ImportPage::on_format_changed() {
    // Require a new source when changing formats.
    ui_->sourceLineEdit->clear();

    update_import_button();
}

// SOURCE
void ImportPage::browse_source() {
    const bool csv_selected = ui_->csvRadioButton->isChecked();

    const QString extension = csv_selected ? "csv" : "json";

    const QString filter = csv_selected ? "CSV files (*.csv)" : "JSON files (*.json)";

    // Configure the source file dialog.
    QFileDialog dialog{this, "Import accounts"};

    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setFileMode(QFileDialog::ExistingFile);
    dialog.setNameFilter(filter);

    dialog.setDirectory(QDir::homePath());

    // Preserve the existing source if selection is cancelled.
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const auto files = dialog.selectedFiles();

    if (files.isEmpty()) {
        return;
    }

    const QFileInfo source{files.front()};

    // Require an existing regular file.
    if (!source.isFile()) {
        QMessageBox::warning(this, "Invalid source", "Select an existing file.");

        return;
    }

    // Require the source to match the selected format.
    if (source.suffix().compare(extension, Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, "Invalid source", "The file extension must match the selected import format.");

        return;
    }

    // Reject files exceeding the import size limit.
    if (source.size() > MAX_IMPORT_SIZE) {
        QMessageBox::warning(this, "Invalid source", "The selected file exceeds the 32 MiB import limit.");

        return;
    }

    // Display the selected source.
    ui_->sourceLineEdit->setText(source.absoluteFilePath());
}

void ImportPage::update_import_button() {
    // Importing requires a source file.
    ui_->importAccountsButton->setEnabled(!ui_->sourceLineEdit->text().isEmpty());
}

// ACCOUNT IMPORT
void ImportPage::import_accounts() {
    const QString path = ui_->sourceLineEdit->text();

    // Prevent importing without a source.
    if (path.isEmpty()) {
        return;
    }

    const bool csv_selected = ui_->csvRadioButton->isChecked();

    const QString extension = csv_selected ? "csv" : "json";

    const QFileInfo source{path};

    // Ensure the selected source still exists.
    if (!source.isFile()) {
        QMessageBox::warning(this, "Invalid source", "The selected file no longer exists or is not a regular file.");

        return;
    }

    // Ensure the source matches the selected format.
    if (source.suffix().compare(extension, Qt::CaseInsensitive) != 0) {
        QMessageBox::warning(this, "Invalid source", "The file extension must match the selected import format.");

        return;
    }

    std::size_t account_count = 0;

    try {
        std::vector<core::Account> accounts;

        {
            // Open the source without modifying its contents.
            QFile file{path};

            if (!file.open(QIODevice::ReadOnly)) {
                QMessageBox::critical(this, "Import failed", "Unable to open the selected file.");

                return;
            }

            // Ensure the file does not exceed the import size limit.
            if (file.size() > MAX_IMPORT_SIZE) {
                QMessageBox::warning(this, "Import failed", "The selected file exceeds the 32 MiB import limit.");

                return;
            }

            // Read at most one byte beyond the import limit.
            const QByteArray data = file.read(MAX_IMPORT_SIZE + 1);

            // Check for errors during file reading.
            if (file.error() != QFileDevice::NoError) {
                QMessageBox::critical(this, "Import failed", "Unable to read the selected file.");

                return;
            }

            // Reject files that grew beyond the limit after opening.
            if (data.size() > MAX_IMPORT_SIZE) {
                QMessageBox::warning(this, "Import failed", "The selected file exceeds the 32 MiB import limit.");

                return;
            }

            file.close();

            // Deserialise accounts using the selected format.
            if (csv_selected) {
                auto result = core::import_accounts_from_csv(data);

                if (!result) {
                    show_csv_error(result.error());

                    return;
                }

                accounts = std::move(result.value());

            } else {
                auto result = core::import_accounts_from_json(data);

                if (!result) {
                    show_json_error(result.error());

                    return;
                }

                accounts = std::move(result.value());
            }
        }

        // A valid import document may contain no accounts.
        if (accounts.empty()) {
            QMessageBox::information(this, "No accounts to import", "The selected file does not contain any accounts.");

            return;
        }

        // Require confirmation before modifying the vault.
        if (!confirm_import(accounts.size())) {
            return;
        }

        // Persist all imported accounts atomically.
        const auto result = service_.import_accounts(accounts);

        if (!result) {
            QMessageBox::warning(this, "Import failed", "Unable to import the accounts.");

            return;
        }

        // Preserve the account count for the success message.
        account_count = accounts.size();

    } catch (const std::exception&) {
        QMessageBox::critical(this, "Import failed", "An unexpected error occurred while importing the accounts.");

        return;
    }

    // Reset the source after a successful import.
    ui_->sourceLineEdit->clear();

    // Notify the application that its account list has changed.
    emit import_completed();

    QMessageBox::information(
        this, "Import successful",
        QString{"Successfully imported %1 account(s)."}.arg(static_cast<qulonglong>(account_count)));
}

bool ImportPage::confirm_import(std::size_t account_count) {
    QMessageBox confirmation{this};

    confirmation.setIcon(QMessageBox::Question);
    confirmation.setWindowTitle("Import accounts?");
    confirmation.setTextFormat(Qt::PlainText);

    confirmation.setText(
        QString{"Import %1 account(s) into the current vault?"}.arg(static_cast<qulonglong>(account_count)));

    confirmation.setInformativeText("Imported accounts will be added as new accounts.\n\n"
                                    "Existing accounts will not be modified or replaced. "
                                    "Importing the same file multiple times may create duplicates.");

    auto* import_button = confirmation.addButton("Import accounts", QMessageBox::AcceptRole);

    auto* cancel_button = confirmation.addButton(QMessageBox::Cancel);

    // Prevent accidental confirmation through Enter or Escape.
    confirmation.setDefaultButton(cancel_button);
    confirmation.setEscapeButton(cancel_button);

    confirmation.exec();

    return confirmation.clickedButton() == import_button;
}

// JSON ERROR HANDLING
void ImportPage::show_json_error(core::JsonImportError error) {
    QString message;

    switch (error) {
    case core::JsonImportError::InvalidJson:
        message = "The selected file does not contain valid JSON.";
        break;

    case core::JsonImportError::InvalidFormat:
        message = "The selected file is not a valid Accounts Manager export.";
        break;

    case core::JsonImportError::UnsupportedVersion:
        message = "The export format version is not supported.";
        break;

    case core::JsonImportError::InvalidAccount:
        message = "The file contains invalid account information.";
        break;

    case core::JsonImportError::InvalidCredential:
        message = "The file contains invalid or unsupported credentials.";
        break;

    case core::JsonImportError::InvalidTimestamp:
        message = "The file contains invalid account timestamps.";
        break;
    }

    message += "\n\nNo accounts were imported.";

    QMessageBox::warning(this, "JSON import failed", message);
}

// CSV ERROR HANDLING
void ImportPage::show_csv_error(core::CsvImportError error) {
    QString message;

    switch (error) {
    case core::CsvImportError::InvalidHeader:
        message = "The file must contain the following CSV columns "
                  "in this order:\n\n"
                  "name,username,email,password";
        break;

    case core::CsvImportError::InvalidRecord:
        message = "The file contains a malformed CSV record "
                  "or invalid UTF-8 data.";
        break;

    case core::CsvImportError::InvalidAccount:
        message = "The file contains an invalid account name.";
        break;

    case core::CsvImportError::InvalidCredential:
        message = "The file contains invalid credential values.";
        break;
    }

    message += "\n\nNo accounts were imported.";

    QMessageBox::warning(this, "CSV import failed", message);
}

} // namespace ui
