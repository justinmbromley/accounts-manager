#pragma once

#include "Credential.h"

#include <QPixmap>
#include <QPoint>
#include <QWidget>

#include <memory>
#include <vector>

class QEvent;

namespace Ui {
class CredentialEditor;
}

namespace ui {

class CredentialEditor : public QWidget {
    Q_OBJECT

public:
    explicit CredentialEditor(QWidget* parent = nullptr);
    ~CredentialEditor() override;

    // CREDENTIAL INFORMATION
    void set_credential(const core::Credential& credential);

    [[nodiscard]]
    core::Credential credential() const;

    // VALIDATION
    QWidget* validate(bool show_errors = true);

    // KEYBOARD NAVIGATION
    void focus_type();

    [[nodiscard]]
    std::vector<QWidget*> tab_widgets() const;

    // DRAG AND DROP
    [[nodiscard]]
    QPixmap drag_pixmap() const;

signals:
    void changed();
    void remove_requested();
    void move_requested(int offset);
    void drag_requested();
    void expanded();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void configure_inputs();
    void refresh_validation_error();

    std::unique_ptr<Ui::CredentialEditor> ui_;

    core::CredentialId id_{};

    // DRAG STATE
    bool drag_pressed_ = false;
    QPoint drag_start_position_;
};

} // namespace ui
