#pragma once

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
    std::unique_ptr<Ui::MainWindow> ui_;

    core::AccountService& service_;
};

} // namespace ui
