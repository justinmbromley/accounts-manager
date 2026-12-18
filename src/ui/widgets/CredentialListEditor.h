#pragma once

#include "Credential.h"

#include <QPointer>
#include <QWidget>

#include <memory>
#include <vector>

class QEvent;

namespace Ui {
class CredentialListEditor;
}

namespace ui {

class CredentialEditor;

class CredentialListEditor : public QWidget {
    Q_OBJECT

public:
    explicit CredentialListEditor(QWidget* parent = nullptr);
    ~CredentialListEditor() override;

    // CREDENTIAL COLLECTION
    void set_credentials(const std::vector<core::Credential>& credentials);
    void clear();

    [[nodiscard]]
    std::vector<core::Credential> credentials() const;

    // VALIDATION
    QWidget* validate();

    // KEYBOARD NAVIGATION
    void set_tab_order_predecessor(QWidget* widget);

    // SCROLLING
    void ensure_visible(QWidget* widget);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    // CREDENTIAL ROW MANAGEMENT
    void add_row();
    void append_row(const core::Credential* existing);
    void remove_row(CredentialEditor* row);

    // CREDENTIAL REORDERING
    int row_index(const CredentialEditor* row) const;
    void move_row(CredentialEditor* row, int offset);

    // KEYBOARD NAVIGATION
    void update_tab_order();

    // SCROLLING
    void scroll_to_row_later(CredentialEditor* row);

    // DRAG AND DROP
    void start_drag(CredentialEditor* row);
    int insertion_index_at(int y) const;
    void show_drop_indicator(int index);
    bool handle_drop_event(QEvent* event);

    std::unique_ptr<Ui::CredentialListEditor> ui_;
    std::vector<CredentialEditor*> rows_;

    QPointer<QWidget> tab_order_predecessor_;

    // DRAG STATE
    QPointer<CredentialEditor> dragged_row_;
    QWidget* drop_indicator_ = nullptr;
};

} // namespace ui
