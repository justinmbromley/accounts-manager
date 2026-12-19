#pragma once

#include "Credential.h"
#include "CredentialType.h"

#include <QAction>
#include <QDialog>
#include <QString>
#include <memory>
#include <vector>

class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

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
        QAction* visibility_action;
        QAction* answer_visibility_action;
        QLabel* error_label;

        core::CredentialId id{};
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
     * Validates the current account information and updates
     * the associated validation error labels.
     *
     * @param show_all_errors Whether to display all validation
     *                        errors or only update existing ones.
     *
     * @return The first invalid input field, or nullptr
     *         if all supplied information is valid.
     */
    QLineEdit* validate_inputs(bool show_all_errors);

    /**
     * Updates validation errors that have already been displayed.
     *
     * Does not display new errors or change keyboard focus
     * while the user is entering information.
     */
    void refresh_validation_errors();

    /**
     * Creates a visibility action for a sensitive input field.
     *
     * The action allows the user to toggle between masked
     * and visible text.
     *
     * @param line_edit The input field controlled by the action.
     * @param object_name The object name assigned to the action.
     * @return The visibility action managed by the input field.
     */
    QAction* create_visibility_action(QLineEdit* line_edit, const QString& object_name);

    std::unique_ptr<Ui::AccountDialog> ui_;

    // Tracks the dynamically created credential input rows.
    std::vector<CredentialRow> credential_rows_;
};

} // namespace ui
