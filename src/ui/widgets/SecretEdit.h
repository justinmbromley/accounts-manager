#pragma once

#include <QLineEdit>

class QAction;
class QShortcut;

namespace ui {

class SecretEdit : public QLineEdit {
    Q_OBJECT

public:
    explicit SecretEdit(QWidget* parent = nullptr);

    // SECRET MODE
    void set_secret_mode(bool enabled);
    void hide_secret();

    // VISIBILITY
    void set_revealed(bool revealed);

    [[nodiscard]]
    bool is_secret() const noexcept;

    [[nodiscard]]
    bool is_revealed() const noexcept;

signals:
    void visibility_changed(bool revealed);

private:
    QAction* visibility_action_ = nullptr;
    QShortcut* visibility_shortcut_ = nullptr;

    bool secret_mode_ = true;
    bool revealed_ = false;
};

} // namespace ui
