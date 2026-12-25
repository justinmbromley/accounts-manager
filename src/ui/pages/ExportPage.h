#pragma once

#include "AccountExporter.h"

#include <QWidget>

#include <memory>

namespace core {
class AccountService;
} // namespace core

namespace Ui {
class ExportPage;
} // namespace Ui

namespace ui {

/**
 * @brief Provides the account export interface for an unlocked vault.
 *
 * Coordinates export format selection, destination selection,
 * plaintext export confirmation and file writing.
 */
class ExportPage : public QWidget {
    Q_OBJECT

public:
    explicit ExportPage(core::AccountService& service, QWidget* parent = nullptr);

    ~ExportPage() override;

private:
    // EXPORT FORMAT
    /** @brief Updates the interface when the export format changes. */
    void on_format_changed();

    // DESTINATION
    /** @brief Opens a file dialog for selecting an export destination. */
    void browse_destination();

    /** @brief Updates the enabled state of the export action. */
    void update_export_button();

    // ACCOUNT EXPORT
    /** @brief Retrieves, serialises and exports the stored accounts. */
    void export_accounts();

    /** @brief Requests confirmation before exporting plaintext credentials. */
    [[nodiscard]] bool confirm_export();

    /** @brief Writes serialised account data to a new destination file. */
    [[nodiscard]] bool write_export_file(const QString& path, const QByteArray& data);

    /** @brief Displays an error returned by CSV serialisation. */
    void show_csv_error(core::CsvExportError error);

    // MEMBER VARIABLES
    std::unique_ptr<Ui::ExportPage> ui_;
    core::AccountService& service_;
};

} // namespace ui
