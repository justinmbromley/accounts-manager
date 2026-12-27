#pragma once

#include "AccountImporter.h"

#include <QWidget>

#include <cstddef>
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
     * @param service The account service used to persist imported accounts.
     * @param parent The optional parent widget.
     */
    explicit ImportPage(core::AccountService& service, QWidget* parent = nullptr);

    /**
     * @brief Destroys the account import page.
     */
    ~ImportPage() override;

signals:
    /**
     * @brief Emitted after accounts have been successfully imported.
     *
     * Allows other application components to refresh their account data.
     */
    void import_completed();

private:
    // IMPORT FORMAT

    /**
     * @brief Updates the page when the selected import format changes.
     *
     * Clears the selected source and updates the import button state.
     */
    void on_format_changed();

    // SOURCE

    /**
     * @brief Opens a file dialog to select the import source.
     *
     * Filters files according to the selected import format and
     * validates the selected source before accepting it.
     */
    void browse_source();

    /**
     * @brief Updates the enabled state of the import button.
     *
     * Importing is enabled only when a source file has been selected.
     */
    void update_import_button();

    // ACCOUNT IMPORT

    /**
     * @brief Imports accounts from the selected source file.
     *
     * Reads and deserialises the file, requests user confirmation,
     * and persists the imported accounts through the account service.
     *
     * If validation or persistence fails, no accounts are imported.
     */
    void import_accounts();

    /**
     * @brief Requests confirmation before importing accounts.
     *
     * Informs the user that imported accounts will be added as new
     * accounts and that repeated imports may create duplicates.
     *
     * @param account_count The number of accounts to import.
     * @return True if the user confirms the import; otherwise false.
     */
    bool confirm_import(std::size_t account_count);

    // ERROR HANDLING

    /**
     * @brief Displays an error describing a failed JSON import.
     *
     * @param error The error returned during JSON deserialisation.
     */
    void show_json_error(core::JsonImportError error);

    /**
     * @brief Displays an error describing a failed CSV import.
     *
     * @param error The error returned during CSV deserialisation.
     */
    void show_csv_error(core::CsvImportError error);

    std::unique_ptr<Ui::ImportPage> ui_; ///< Generated user interface.
    core::AccountService& service_;      ///< Non-owning reference to the account service.
};

} // namespace ui
