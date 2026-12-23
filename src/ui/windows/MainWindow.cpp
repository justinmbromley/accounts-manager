#include "MainWindow.h"

#include "AccountsPage.h"
#include "ui_MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QMessageBox>
#include <QStackedWidget>

namespace ui {

MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()) {

    ui_->setupUi(this);

    // APPLICATION PAGES
    accounts_page_ = new AccountsPage(service, ui_->applicationStack);

    ui_->applicationStack->addWidget(accounts_page_);
    ui_->applicationStack->setCurrentWidget(accounts_page_);

    // MENU ACTIONS
    connect(ui_->actionExit, &QAction::triggered, this, &QWidget::close);
    connect(ui_->actionAbout, &QAction::triggered, this, &MainWindow::show_about);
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

    QMainWindow::closeEvent(event);
}

} // namespace ui
