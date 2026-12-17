#pragma once

#include <QList>
#include <QWidget>

class QAction;
class QFormLayout;
class QLabel;
class QLineEdit;
class QToolButton;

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
    // CREDENTIAL CONSTRUCTION
    void add_string_credential(QFormLayout* layout, const core::Credential& credential);
    void add_secret_qa(QFormLayout* layout, const core::Credential& credential);

    // WIDGET CONSTRUCTION
    QLabel* create_label(const QString& text);
    QWidget* create_field(const QString& value, const QString& object_name, bool sensitive);
    QToolButton* create_copy_button(QLineEdit* field, QWidget* parent);

    // CREDENTIAL VISIBILITY
    void configure_visibility(QLineEdit* field);

    // STATE
    QAction* visibility_action_ = nullptr;
    QList<QWidget*> tab_widgets_;
};

} // namespace ui
