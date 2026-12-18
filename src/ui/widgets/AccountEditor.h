#pragma once

#include "Credential.h"

#include <QPoint>
#include <QPointer>
#include <QString>
#include <QWidget>

#include <memory>
#include <vector>

class QAction;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QEvent;
class QToolButton;

namespace Ui {
class AccountEditor;
}

namespace core {
class Account;
}

namespace ui {

class AccountEditor : public QWidget {
    Q_OBJECT

public:
    explicit AccountEditor(QWidget* parent = nullptr);
    ~AccountEditor() override;

    // ACCOUNT INFORMATION
    void set_account(const core::Account& account);
    void clear();

    [[nodiscard]] QString account_name() const;
    [[nodiscard]] std::vector<core::Credential> credentials() const;

    // Display validation errors and focus the first invalid input.
    [[nodiscard]] bool validate();
    void focus_account_name();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct CredentialRow {
        QWidget* container;
        QComboBox* type_combo_box;
        QLineEdit* value_line_edit;
        QLineEdit* answer_line_edit;
        QAction* visibility_action;
        QAction* answer_visibility_action;
        QLabel* error_label;
        QPushButton* remove_button;
        QToolButton* drag_handle;
        core::CredentialId id{};
    };

    // CREDENTIAL ROW MANAGEMENT
    void add_credential_row();
    void append_credential_row(const core::Credential* existing);
    void remove_credential_row(QWidget* container);
    void configure_credential_row(const CredentialRow& row);

    QAction* create_visibility_action(QLineEdit* line_edit, const QString& object_name);

    // INPUT VALIDATION
    QLineEdit* validate_inputs(bool show_all_errors);
    void refresh_validation_errors();

    std::unique_ptr<Ui::AccountEditor> ui_;
    std::vector<CredentialRow> credential_rows_;

    // CREDENTIAL REORDERING
    int credential_row_index(QWidget* container) const;
    void move_credential_row(QWidget* container, int offset);
    void update_tab_order();

    // DRAG AND DROP
    int insertion_index_at(int y) const;
    void show_drop_indicator(int index);
    void start_credential_drag(QWidget* container);

    // DRAG STATE
    QPointer<QWidget> pressed_handle_;
    QPointer<QWidget> dragged_row_;
    QPoint drag_start_position_;

    QWidget* drop_indicator_ = nullptr;
};

} // namespace ui
