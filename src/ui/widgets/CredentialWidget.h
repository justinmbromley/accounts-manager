#pragma once

#include "Credential.h"

#include <QWidget>

#include <vector>

namespace ui {

class SecretEdit;

class CredentialWidget : public QWidget {
    Q_OBJECT

public:
    explicit CredentialWidget(const core::Credential& credential, QWidget* parent = nullptr);

    // CREDENTIAL VISIBILITY
    void set_secrets_visible(bool visible);

    [[nodiscard]]
    bool has_secrets() const;

    [[nodiscard]]
    bool has_visible_secrets() const;

    // KEYBOARD NAVIGATION
    [[nodiscard]]
    std::vector<QWidget*> tab_widgets() const;

signals:
    void visibility_changed();

private:
    std::vector<SecretEdit*> fields_;
    std::vector<QWidget*> tab_widgets_;
};

} // namespace ui
