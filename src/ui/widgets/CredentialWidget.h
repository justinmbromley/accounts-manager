#pragma once

#include <QList>
#include <QWidget>

class QAction;

namespace core {
struct Credential;
}

namespace ui {

/**
 * A read-only widget for displaying an individual credential.
 *
 * Configures its displayed fields according to the credential type.
 * Sensitive credential values are masked by default and may be
 * revealed or hidden individually or through account-wide controls.
 */
class CredentialWidget : public QWidget {
    Q_OBJECT

public:
    /**
     * Constructs a widget displaying the supplied credential.
     *
     * @param credential The credential to display.
     * @param parent The parent widget responsible for its lifetime.
     */
    explicit CredentialWidget(const core::Credential& credential, QWidget* parent = nullptr);

    /**
     * Sets the visibility of sensitive credential values.
     *
     * Has no effect if the credential contains no sensitive values.
     *
     * @param visible Whether sensitive values should be revealed.
     */
    void set_secrets_visible(bool visible);

    /**
     * Returns whether the credential contains a sensitive value.
     */
    [[nodiscard]]
    bool has_secrets() const noexcept;

    /**
     * Returns whether a sensitive credential value is currently revealed.
     */
    [[nodiscard]]
    bool has_visible_secrets() const noexcept;

    /**
     * Returns the keyboard-focusable widgets in their intended tab order.
     */
    [[nodiscard]]
    const QList<QWidget*>& tab_widgets() const noexcept;

signals:
    /**
     * Emitted whenever the visibility of a sensitive value changes.
     */
    void visibility_changed();

private:
    // Non-owning pointer to the sensitive field's visibility action.
    QAction* visibility_action_ = nullptr;

    // Widgets participating in keyboard navigation.
    QList<QWidget*> tab_widgets_;
};

} // namespace ui
