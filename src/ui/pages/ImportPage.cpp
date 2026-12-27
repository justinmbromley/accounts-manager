#include "ImportPage.h"

#include "AccountService.h"
#include "ui_ImportPage.h"

#include <QDebug>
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
void ImportPage::browse_source() {}

void ImportPage::update_import_button() {
    // Importing requires a source file.
    ui_->importAccountsButton->setEnabled(!ui_->sourceLineEdit->text().isEmpty());
}

// ACCOUNT IMPORT
void ImportPage::import_accounts() {}

bool ImportPage::confirm_import(std::size_t account_count) { return false; }

// JSON ERROR HANDLING
void ImportPage::show_json_error(core::JsonImportError error) {}

// CSV ERROR HANDLING
void ImportPage::show_csv_error(core::CsvImportError error) {}

} // namespace ui
