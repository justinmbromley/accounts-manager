#include "SecretEdit.h"

#include <QAction>
#include <QIcon>
#include <QKeySequence>
#include <QShortcut>

namespace ui {

// CONSTRUCTOR
SecretEdit::SecretEdit(QWidget* parent) :
    QLineEdit(parent) {

    // Create the visibility action inside the input.
    visibility_action_ = addAction(QIcon::fromTheme("view-visible"), QLineEdit::TrailingPosition);

    visibility_action_->setObjectName("visibilityAction");
    visibility_action_->setCheckable(true);

    connect(visibility_action_, &QAction::triggered, this, &SecretEdit::set_revealed);

    // Allow visibility to be toggled using the keyboard.
    visibility_shortcut_ = new QShortcut(QKeySequence("Ctrl+Shift+V"), this);

    visibility_shortcut_->setContext(Qt::WidgetShortcut);
    visibility_shortcut_->setAutoRepeat(false);

    connect(visibility_shortcut_, &QShortcut::activated, this, [this]() {
        if (secret_mode_) {
            set_revealed(!is_revealed());
        }
    });

    // Sensitive inputs are masked by default.
    set_secret_mode(true);
}

// SECRET MODE
void SecretEdit::set_secret_mode(bool enabled) {
    secret_mode_ = enabled;

    visibility_action_->setVisible(enabled);
    visibility_action_->setEnabled(enabled);
    visibility_shortcut_->setEnabled(enabled);

    // Reset visibility whenever the input mode changes.
    set_revealed(false);
}

void SecretEdit::hide_secret() { set_revealed(false); }

// VISIBILITY
void SecretEdit::set_revealed(bool revealed) {
    revealed = secret_mode_ && revealed;

    const bool changed = revealed_ != revealed;

    revealed_ = revealed;

    setEchoMode(secret_mode_ && !revealed ? QLineEdit::Password : QLineEdit::Normal);

    visibility_action_->setChecked(revealed);

    visibility_action_->setIcon(QIcon::fromTheme(revealed ? "view-hidden" : "view-visible"));

    visibility_action_->setText(revealed ? "Hide credential" : "Show credential");

    visibility_action_->setToolTip(revealed ? "Hide credential (Ctrl+Shift+V)" : "Show credential (Ctrl+Shift+V)");

    if (changed) {
        emit visibility_changed(revealed_);
    }
}

// GETTERS
bool SecretEdit::is_secret() const noexcept { return secret_mode_; }

bool SecretEdit::is_revealed() const noexcept { return revealed_; }

} // namespace ui
