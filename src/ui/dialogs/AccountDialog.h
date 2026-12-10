#pragma once

#include "Credential.h"
#include "CredentialType.h"

#include <QDialog>
#include <QString>

#include <memory>
#include <vector>

class QComboBox;
class QLineEdit;

namespace Ui {
class AccountDialog;
}

namespace ui {

class AccountDialog : public QDialog {
    Q_OBJECT

public:
    /**
     * Constructs a dialog for entering account information.
     *
     * @param parent The parent widget, if provided.
     */
    explicit AccountDialog(QWidget* parent = nullptr);

    ~AccountDialog() override;

    /**
     * Retrieves the account name entered by the user.
     *
     * Leading and trailing whitespace is removed.
     *
     * @return The entered account name.
     */
    QString account_name() const;

    /**
     * Constructs credentials from the current dialog input.
     *
     * @return The entered credentials, or an empty vector
     *         if no credentials have been added.
     */
    std::vector<core::Credential> credentials() const;

public slots:
    /**
     * Accepts the dialog if the account name and all
     * supplied credentials are valid.
     */
    void accept() override;

private:
    /**
     * Represents the widgets associated with a credential row.
     *
     * These pointers are non-owning because the widgets are
     * managed through Qt's parent-child ownership system.
     */
    struct CredentialRow {
        QWidget* container;
        QComboBox* type_combo_box;
        QLineEdit* value_line_edit;
        QLineEdit* answer_line_edit;
    };

    /**
     * Creates and inserts a new credential input row.
     */
    void add_credential_row();

    /**
     * Removes a credential input row from the dialog.
     *
     * @param container The widget containing the row.
     */
    void remove_credential_row(QWidget* container);

    /**
     * Configures the credential input fields according
     * to the selected credential type.
     *
     * @param row The credential row to configure.
     */
    void configure_credential_row(const CredentialRow& row);

    /**
     * Determines whether the dialog contains valid input.
     *
     * @return True if the account name is non-empty
     *         and all supplied credentials are valid.
     */
    bool can_accept() const;

    /**
     * Updates whether the confirmation button is enabled
     * based on the current dialog input.
     */
    void update_accept_button();

    std::unique_ptr<Ui::AccountDialog> ui_;

    // Tracks the dynamically created credential input rows.
    std::vector<CredentialRow> credential_rows_;
};

} // namespace ui
