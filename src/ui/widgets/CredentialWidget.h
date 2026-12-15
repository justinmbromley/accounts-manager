#pragma once

#include <QWidget>

namespace core {
struct Credential;
}

namespace ui {

/**
 * A read-only widget for displaying an individual credential.
 *
 * Configures its displayed fields according to the credential type.
 * Sensitive credential values are masked by default.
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
};

} // namespace ui
