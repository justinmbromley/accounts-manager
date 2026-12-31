#pragma once

#include <QMainWindow>

#include <memory>

class QCloseEvent;

namespace core {
class AccountService;
} // namespace core

namespace Ui {
class MainWindow;
} // namespace Ui

namespace ui {

class AccountsPage;
class ExportPage;
class ImportPage;
class SecurityPage;

/**
 * @brief Application shell for the unlocked vault.
 *
 * Owns the application pages and coordinates application-wide
 * actions and the window lifecycle.
 */
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(core::AccountService& service, QWidget* parent = nullptr);
    ~MainWindow() override;

    // VAULT INFORMATION
    /**
     * @brief Updates the displayed information about the vault.
     */
    void set_vault_information(const QString& path, const QString& cipher_version, qint64 file_size_bytes);

    // MASTER PASSWORD CHANGES
    [[nodiscard]] bool is_changing_master_password() const;

    [[nodiscard]] QString current_master_password() const;
    [[nodiscard]] QString new_master_password() const;

    void show_password_change_error(const QString& message);
    void reset_password_change();

signals:
    void lock_requested();
    void change_master_password_requested();

protected:
    /**
     * @brief Confirms closing when an account editing session is active.
     * @param event The window close event.
     */
    void closeEvent(QCloseEvent* event) override;

private:
    // APPLICATION INFORMATION
    void show_about();

    // APPLICATION NAVIGATION
    void switch_page(QWidget* page);

    // VAULT ACTIONS
    void request_lock();

    std::unique_ptr<Ui::MainWindow> ui_;

    // Owned through Qt's parent-child ownership.
    AccountsPage* accounts_page_ = nullptr;
    ExportPage* export_page_ = nullptr;
    ImportPage* import_page_ = nullptr;
    SecurityPage* security_page_ = nullptr;
};

} // namespace ui
