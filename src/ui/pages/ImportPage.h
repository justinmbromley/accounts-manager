#pragma once

#include "AccountErrors.h"
#include "AccountImporter.h"

#include <QWidget>

#include <memory>

namespace Ui {
class ImportPage;
}

namespace core {
class AccountService;
}

namespace ui {

/**
 * @brief Provides the user interface for importing accounts and credentials.
 *
 * Supports importing accounts from the native JSON export format
 * and conventional CSV files.
 *
 * Imported accounts are added to the current vault without modifying
 * or replacing existing accounts.
 */
class ImportPage : public QWidget {
    Q_OBJECT

public:
    /**
     * @brief Constructs the account import page.
     *
     * @param service The account service used to import accounts.
     * @param parent The optional parent widget.
     */
    explicit ImportPage(core::AccountService& service, QWidget* parent = nullptr);

    /**
     * @brief Destroys the account import page.
     */
    ~ImportPage() override;

signals:
    /**
     * @brief Emitted after a successful import operation.
     *
     * Allows other application components to refresh their account data.
     */
    void import_completed();

private:
    // IMPORT FORMAT
    void on_format_changed();

    // SOURCE
    void browse_source();
    void update_import_button();

    // ACCOUNT IMPORT
    void import_accounts();
    bool confirm_import();

    // ERROR HANDLING
    void show_json_error(core::JsonImportError error);
    void show_csv_error(core::CsvImportError error);
    void show_create_error(core::CreateAccountError error);

    std::unique_ptr<Ui::ImportPage> ui_; ///< Generated user interface.
    core::AccountService& service_;      ///< Non-owning reference to the account service.
};

} // namespace ui
