#include "MainWindow.h"

#include "AccountsPage.h"
#include "ExportPage.h"
#include "ImportPage.h"
#include "SecurityPage.h"
#include "ui_MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolButton>

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()) {

    ui_->setupUi(this);

    // APPLICATION PAGES
    accounts_page_ = new AccountsPage(service, ui_->applicationStack);
    import_page_ = new ImportPage(service, ui_->applicationStack);
    export_page_ = new ExportPage(service, ui_->applicationStack);
    security_page_ = new SecurityPage(ui_->applicationStack);

    ui_->applicationStack->addWidget(accounts_page_);
    ui_->applicationStack->addWidget(import_page_);
    ui_->applicationStack->addWidget(export_page_);
    ui_->applicationStack->addWidget(security_page_);

    // APPLICATION NAVIGATION
    ui_->securityButton->setEnabled(true);

    connect(ui_->accountsButton, &QToolButton::clicked, this, [this] { switch_page(accounts_page_); });
    connect(ui_->securityButton, &QToolButton::clicked, this, [this] { switch_page(security_page_); });
    connect(ui_->importButton, &QToolButton::clicked, this, [this] { switch_page(import_page_); });
    connect(ui_->exportButton, &QToolButton::clicked, this, [this] { switch_page(export_page_); });

    // PAGE SYNCHRONISATION
    connect(import_page_, &ImportPage::import_completed, accounts_page_, &AccountsPage::refresh_accounts);

    connect(security_page_, &SecurityPage::change_master_password_requested, this,
            &MainWindow::change_master_password_requested);

    // APPLICATION ACTIONS
    // Register the exit action independently of a menu bar.
    addAction(ui_->actionExit);

    connect(ui_->actionExit, &QAction::triggered, this, &QWidget::close);

    connect(ui_->aboutButton, &QToolButton::clicked, this, &MainWindow::show_about);

    // VAULT ACTIONS
    ui_->lockVaultButton->setEnabled(true);

    connect(ui_->lockVaultButton, &QPushButton::clicked, this, &MainWindow::request_lock);

    // INITIAL STATE
    ui_->applicationStack->setCurrentWidget(accounts_page_);
    ui_->accountsButton->setChecked(true);

    ui_->statusbar->showMessage("Local encrypted vault");
}

// VAULT INFORMATION
void MainWindow::set_vault_information(const QString& path, const QString& cipher_version, qint64 file_size_bytes) {

    security_page_->set_vault_information(path, cipher_version, file_size_bytes);
}

// MASTER PASSWORD CHANGES
bool MainWindow::is_changing_master_password() const { return security_page_->is_editing(); }

QString MainWindow::current_master_password() const { return security_page_->current_password(); }

QString MainWindow::new_master_password() const { return security_page_->new_password(); }

void MainWindow::show_password_change_error(const QString& message) { security_page_->show_error(message); }

void MainWindow::reset_password_change() { security_page_->reset(); }

MainWindow::~MainWindow() = default;

// APPLICATION INFORMATION
void MainWindow::show_about() {
    QMessageBox::about(this, "About Accounts Manager",
                       "<h3>Accounts Manager</h3>"
                       "<p>A local password and credential manager.</p>"
                       "<p>Stores accounts and credentials in an encrypted vault.</p>"
                       "<p>Built with C++, Qt and SQLCipher.</p>");
}

// WINDOW LIFECYCLE
void MainWindow::closeEvent(QCloseEvent* event) {
    // Confirm before discarding an active editing session.
    if (accounts_page_->is_editing()) {
        const auto result =
            QMessageBox::question(this, "Discard changes?", "Any unsaved changes will be lost. Close the application?",
                                  QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);

        if (result != QMessageBox::Discard) {
            event->ignore();
            return;
        }
    }

    // Clear sensitive input before closing the application.
    security_page_->reset();

    QMainWindow::closeEvent(event);
}

// VAULT ACTIONS
void MainWindow::request_lock() {
    // Confirm before discarding an active editing session.
    if (accounts_page_->is_editing()) {
        const auto result =
            QMessageBox::question(this, "Discard changes?", "Any unsaved changes will be lost. Lock the vault?",
                                  QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Cancel);

        if (result != QMessageBox::Discard) {
            return;
        }
    }

    // Clear sensitive input before locking the vault.
    security_page_->reset();

    // Prevent repeated lock requests during the transition.
    ui_->lockVaultButton->setEnabled(false);

    // Request the application controller to lock the vault.
    emit lock_requested();
}

// APPLICATION NAVIGATION
void MainWindow::switch_page(QWidget* page) {
    // Prevent navigation away from an active account editing session.
    if (page != accounts_page_ && accounts_page_->is_editing()) {
        ui_->accountsButton->setChecked(true);

        QMessageBox::information(this, "Account editing in progress",
                                 "Save or cancel your account changes before switching pages.");

        return;
    }

    // Clear sensitive input when navigating away from Security.
    if (page != security_page_) {
        security_page_->reset();
    }

    ui_->applicationStack->setCurrentWidget(page);
}

} // namespace ui
