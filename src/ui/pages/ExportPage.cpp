#include "ExportPage.h"

#include "AccountService.h"
#include "ui_ExportPage.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QIODevice>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTemporaryFile>

#include <exception>
#include <utility>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
ExportPage::ExportPage(core::AccountService& service, QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::ExportPage>()),
    service_(service) {

    ui_->setupUi(this);

    // EXPORT FORMAT
    connect(ui_->csvRadioButton, &QRadioButton::toggled, this, &ExportPage::on_format_changed);

    // DESTINATION
    connect(ui_->browseButton, &QPushButton::clicked, this, &ExportPage::browse_destination);

    connect(ui_->destinationLineEdit, &QLineEdit::textChanged, this, &ExportPage::update_export_button);

    // EXPORT ACTION
    connect(ui_->exportAccountsButton, &QPushButton::clicked, this, &ExportPage::export_accounts);

    // INITIAL STATE
    ui_->jsonRadioButton->setChecked(true);

    on_format_changed();
}

ExportPage::~ExportPage() = default;

// EXPORT FORMAT
void ExportPage::on_format_changed() {
    const bool csv_selected = ui_->csvRadioButton->isChecked();

    // Display the limitations of CSV only when selected.
    ui_->csvWarningLabel->setVisible(csv_selected);

    // Require a new destination when changing formats.
    ui_->destinationLineEdit->clear();

    update_export_button();
}

// DESTINATION
void ExportPage::browse_destination() {
    const bool csv_selected = ui_->csvRadioButton->isChecked();

    const QString extension = csv_selected ? "csv" : "json";

    const QString filter = csv_selected ? "CSV files (*.csv)" : "JSON files (*.json)";

    // Configure the save file dialog.
    QFileDialog dialog{this, "Export accounts"};

    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setOption(QFileDialog::DontConfirmOverwrite, true);

    dialog.setNameFilter(filter);
    dialog.setDefaultSuffix(extension);

    dialog.setDirectory(QDir::homePath());

    dialog.selectFile(QString{"accounts-export.%1"}.arg(extension));

    // Preserve the existing destination if selection is cancelled.
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    const auto files = dialog.selectedFiles();

    if (files.isEmpty()) {
        return;
    }

    const QString path = files.front();

    const QFileInfo destination{path};

    // Require the destination to match the selected format.
    if (destination.suffix().compare(extension, Qt::CaseInsensitive) != 0) {

        QMessageBox::warning(this, "Invalid destination", "The file extension must match the selected export format.");

        return;
    }

    // Do not overwrite existing files.
    if (destination.exists() || destination.isSymLink()) {
        QMessageBox::warning(this, "Destination already exists", "Select a new file that does not already exist.");

        return;
    }

    ui_->destinationLineEdit->setText(destination.absoluteFilePath());
}

void ExportPage::update_export_button() {
    // Exporting requires a destination file.
    ui_->exportAccountsButton->setEnabled(!ui_->destinationLineEdit->text().isEmpty());
}

// ACCOUNT EXPORT
void ExportPage::export_accounts() {
    const QString path = ui_->destinationLineEdit->text();

    // Prevent exporting without a destination.
    if (path.isEmpty()) {
        return;
    }

    // Ensure the destination has not appeared since selection.
    const QFileInfo destination{path};

    if (destination.exists() || destination.isSymLink()) {
        QMessageBox::warning(this, "Destination already exists", "Select a new file before exporting.");

        return;
    }

    // Require explicit confirmation before retrieving credentials.
    if (!confirm_export()) {
        return;
    }

    try {
        // Retrieve the complete accounts through the service.
        const auto accounts = service_.list_accounts();

        QByteArray data;

        // Serialise accounts into the selected format.
        if (ui_->csvRadioButton->isChecked()) {
            auto result = core::export_accounts_to_csv(accounts);

            if (!result.has_value()) {
                show_csv_error(result.error());

                return;
            }

            data = std::move(result.value());

        } else {
            data = core::export_accounts_to_json(accounts);
        }

        // Persist the serialised account data.
        if (!write_export_file(path, data)) {
            return;
        }

    } catch (const std::exception&) {
        QMessageBox::critical(this, "Export failed", "An unexpected error occurred while exporting the accounts.");

        return;
    }

    // Reset the destination after a successful export.
    ui_->destinationLineEdit->clear();

    QMessageBox::information(this, "Export successful", "The accounts and credentials were exported successfully.");
}

bool ExportPage::confirm_export() {
    QMessageBox confirmation{this};

    confirmation.setIcon(QMessageBox::Warning);
    confirmation.setWindowTitle("Export unencrypted credentials?");
    confirmation.setTextFormat(Qt::PlainText);

    confirmation.setText("The exported file will contain unencrypted passwords "
                         "and other credentials.");

    confirmation.setInformativeText("Anyone with access to the file may read its contents.\n\n"
                                    "Keep the exported file somewhere secure.");

    auto* export_button = confirmation.addButton("Export accounts", QMessageBox::AcceptRole);

    auto* cancel_button = confirmation.addButton(QMessageBox::Cancel);

    // Prevent accidental confirmation through Enter or Escape.
    confirmation.setDefaultButton(cancel_button);
    confirmation.setEscapeButton(cancel_button);

    confirmation.exec();

    return confirmation.clickedButton() == export_button;
}

// FILE WRITING
bool ExportPage::write_export_file(const QString& path, const QByteArray& data) {

    const QFileInfo destination{path};

    // Create the temporary file in the destination directory.
    QTemporaryFile file{destination.absoluteDir().filePath(".accounts-export-XXXXXX")};

    // Remove the temporary file automatically if exporting fails.
    file.setAutoRemove(true);

    if (!file.open()) {
        QMessageBox::critical(this, "Export failed", "Unable to create the export file.");

        return false;
    }

    // Restrict access before writing plaintext credentials.
    if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {

        QMessageBox::critical(this, "Export failed", "Unable to restrict permissions on the export file.");

        return false;
    }

    // Write the complete document.
    if (file.write(data) != data.size() || !file.flush()) {
        QMessageBox::critical(this, "Export failed", "Unable to write the complete export file.");

        return false;
    }

    // Close the temporary file before publishing it.
    file.close();

    // Rename the completed file without replacing an existing file.
    if (!file.rename(path)) {
        QMessageBox::critical(this, "Export failed", "Unable to save the export to the selected destination.");

        return false;
    }

    // Preserve the completed export after destruction.
    file.setAutoRemove(false);

    return true;
}

// CSV ERROR HANDLING
void ExportPage::show_csv_error(core::CsvExportError error) {
    QString message;

    switch (error) {
    case core::CsvExportError::UnsupportedCredentialType:
        message = "One or more accounts contain credential types "
                  "that are not supported by CSV export.";
        break;

    case core::CsvExportError::DuplicateCredentialType:
        message = "One or more accounts contain multiple credentials "
                  "of the same type.";
        break;

    case core::CsvExportError::InvalidCredentialValue:
        message = "One or more accounts contain credential values "
                  "that cannot be represented in CSV.";
        break;
    }

    message += "\n\nUse JSON export to preserve your credentials.";

    QMessageBox::warning(this, "CSV export failed", message);
}

} // namespace ui
