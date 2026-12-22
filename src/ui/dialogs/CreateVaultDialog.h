#pragma once

#include <QDialog>
#include <QString>

#include <memory>

namespace Ui {
class CreateVaultDialog;
}

namespace ui {

/**
 * @brief Collects a master password for creating an encrypted vault.
 *
 * Validates the supplied password and its confirmation before
 * allowing the dialog to be accepted.
 *
 * Does not create or modify the underlying vault database.
 */
class CreateVaultDialog : public QDialog {
    Q_OBJECT

public:
    /**
     * @brief Constructs the vault creation dialog.
     *
     * @param parent Optional parent widget.
     */
    explicit CreateVaultDialog(QWidget* parent = nullptr);

    ~CreateVaultDialog() override;

    /**
     * @brief Retrieves the entered master password.
     *
     * Leading and trailing whitespace are preserved.
     *
     * @return The entered master password.
     */
    [[nodiscard]] QString master_password() const;

    /**
     * @brief Displays a vault creation failure.
     *
     * @param message User-facing error description.
     */
    void show_error(const QString& message);

public slots:
    /**
     * @brief Validates the supplied passwords before acceptance.
     *
     * Prevents acceptance when the password is invalid or the
     * confirmation does not match.
     */
    void accept() override;

private:
    /**
     * @brief Validates the current password inputs.
     *
     * @param show_all_errors Whether to introduce new validation errors.
     * @return The first invalid input, or nullptr if all inputs are valid.
     */
    QWidget* validate_inputs(bool show_all_errors);

    /**
     * @brief Updates previously displayed validation errors.
     */
    void refresh_validation_errors();

    std::unique_ptr<Ui::CreateVaultDialog> ui_;
};

} // namespace ui
