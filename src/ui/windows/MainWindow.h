#pragma once

#include "AccountListModel.h"
#include <QMainWindow>
#include <memory>

namespace core {
class AccountService;
}

namespace Ui {
class MainWindow;
}

namespace ui {

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::AccountService& service, QWidget* parent = nullptr);

    ~MainWindow() override;

private:
private:
    // Refreshes the account list using the accounts stored in the repository.
    void refresh_accounts();

    // Model providing account summaries to the account list view.
    AccountListModel* account_list_model_ = nullptr;

    std::unique_ptr<Ui::MainWindow> ui_;

    core::AccountService& service_;
};

} // namespace ui
