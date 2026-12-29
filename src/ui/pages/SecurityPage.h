class SecurityPage : public QWidget {
    Q_OBJECT

public:
    explicit SecurityPage(QWidget* parent = nullptr);
    ~SecurityPage() override;

    bool is_editing() const noexcept;

    void set_vault_information(const QString& path, const QString& cipher_version, qint64 file_size_bytes);

signals:
    void change_master_password_requested();

private:
    void begin_password_change();
    void cancel_password_change();
    void save_password_change();

    std::unique_ptr<Ui::SecurityPage> ui_;

    ChangeMasterPasswordEditor* password_editor_ = nullptr;
};
