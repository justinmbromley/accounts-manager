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

    connect(ui_->accountsButton, &QToolButton::clicked, this, [this]() {
        security_page_->reset();

        ui_->applicationStack->setCurrentWidget(accounts_page_);
    });

    connect(ui_->securityButton, &QToolButton::clicked, this, &MainWindow::show_security_page);

    connect(ui_->importButton, &QToolButton::clicked, this, [this]() {
        // Prevent navigation during an active editing session.
        if (accounts_page_->is_editing()) {
            ui_->accountsButton->setChecked(true);

            QMessageBox::information(this, "Account editing in progress",
                                     "Save or cancel your account changes before switching pages.");

            return;
        }

        security_page_->reset();

        ui_->applicationStack->setCurrentWidget(import_page_);
    });

    connect(ui_->exportButton, &QToolButton::clicked, this, [this]() {
        // Prevent navigation during an active editing session.
        if (accounts_page_->is_editing()) {
            ui_->accountsButton->setChecked(true);

            QMessageBox::information(this, "Account editing in progress",
                                     "Save or cancel your account changes before switching pages.");

            return;
        }

        security_page_->reset();

        ui_->applicationStack->setCurrentWidget(export_page_);
    });

    connect(ui_->exportButton, &QToolButton::clicked, this, [this]() {
        // Prevent navigation during an active editing session.
        if (accounts_page_->is_editing()) {
            ui_->accountsButton->setChecked(true);

            QMessageBox::information(this, "Account editing in progress",
                                     "Save or cancel your account changes before switching pages.");

            return;
        }

        ui_->applicationStack->setCurrentWidget(export_page_);
    });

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
void MainWindow::show_security_page() {
    // Prevent navigation during an active editing session.
    if (accounts_page_->is_editing()) {
        ui_->accountsButton->setChecked(true);

        QMessageBox::information(this, "Account editing in progress",
                                 "Save or cancel your account changes before switching pages.");

        return;
    }

    ui_->applicationStack->setCurrentWidget(security_page_);
}

} // namespace ui
