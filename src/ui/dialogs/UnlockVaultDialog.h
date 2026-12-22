#pragma once

#include <QDialog>
#include <QString>

#include <memory>

namespace Ui {
class UnlockVaultDialog;
}

namespace ui {

/**
 * @brief Collects a master password for unlocking an encrypted vault.
 *
 * Validates the supplied password before allowing the dialog
 * to be accepted.
 *
 * Does not authenticate the password or open the underlying
 * vault database.
 */
class UnlockVaultDialog : public QDialog {
    Q_OBJECT

public:
    /**
     * @brief Constructs the vault unlock dialog.
     *
     * @param parent Optional parent widget.
     */
    explicit UnlockVaultDialog(QWidget* parent = nullptr);

    ~UnlockVaultDialog() override;

    /**
     * @brief Retrieves the entered master password.
     *
     * Leading and trailing whitespace are preserved.
     *
     * @return The entered master password.
     */
    [[nodiscard]] QString master_password() const;

    /**
     * @brief Displays a vault authentication or unlock failure.
     *
     * @param message User-facing error description.
     */
    void show_error(const QString& message);

public slots:
    /**
     * @brief Validates the supplied password before acceptance.
     *
     * Prevents acceptance when the password input is invalid.
     * Does not verify whether the password can decrypt the vault.
     */
    void accept() override;

private:
    /**
     * @brief Validates the current password input.
     *
     * @param show_all_errors Whether to introduce new validation errors.
     * @return The invalid input, or nullptr if the input is valid.
     */
    QWidget* validate_inputs(bool show_all_errors);

    /**
     * @brief Updates previously displayed validation errors.
     */
    void refresh_validation_errors();

    std::unique_ptr<Ui::UnlockVaultDialog> ui_;
};

} // namespace ui
