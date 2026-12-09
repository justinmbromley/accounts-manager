#include "MainWindow.h"
#include "ui_MainWindow.h"

namespace ui {

MainWindow::MainWindow(core::AccountService& service, QWidget* parent) :
    QMainWindow(parent),
    ui_(std::make_unique<Ui::MainWindow>()),
    service_(service) {

    ui_->setupUi(this);

    // Set the initial splitter proportions.
    ui_->mainSplitter->setSizes({330, 660});

    // Disable actions until an account is selected.
    ui_->editAccountButton->setEnabled(false);
    ui_->deleteAccountButton->setEnabled(false);
}

MainWindow::~MainWindow() = default;

} // namespace ui
