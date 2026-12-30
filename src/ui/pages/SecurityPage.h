
#pragma once

#include <QString>
#include <QWidget>

#include <memory>

namespace Ui {
class SecurityPage;
}

namespace ui {

class SecurityPage : public QWidget {
    Q_OBJECT

public:
    // CONSTRUCTOR AND DESTRUCTOR
    explicit SecurityPage(QWidget* parent = nullptr);
    ~SecurityPage() override;

    // PASSWORD CHANGE STATE
    [[nodiscard]] bool is_editing() const;

    [[nodiscard]] QString current_password() const;
    [[nodiscard]] QString new_password() const;

    // VAULT INFORMATION
    void set_vault_information(const QString& path, const QString& cipher_version, qint64 file_size_bytes);

    // PAGE STATE
    void show_error(const QString& message);
    void reset();

signals:
    void change_master_password_requested();

private:
    // PASSWORD CHANGE ACTIONS
    void begin_password_change();
    void cancel_password_change();
    void submit_password_change();

    // PASSWORD FIELD MANAGEMENT
    void clear_password_fields();

    std::unique_ptr<Ui::SecurityPage> ui_;
};

} // namespace ui
