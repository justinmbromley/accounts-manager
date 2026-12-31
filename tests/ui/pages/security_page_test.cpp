#include "SecretEdit.h"
#include "SecurityPage.h"

#include <QGroupBox>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include <memory>

namespace {

const QString CURRENT_PASSWORD = QStringLiteral("current-master-password");

const QString NEW_PASSWORD = QStringLiteral("new-master-password");

} // namespace

class SecurityPageTest : public QObject {
    Q_OBJECT

private slots:
    // Test lifecycle.
    void init();
    void cleanup();

    // Initial state.
    void initial_state_test();
    void password_fields_masked_test();

    // Password change lifecycle.
    void begin_password_change_test();
    void cancel_password_change_test();
    void cancel_clears_passwords_test();
    void reset_test();
    void reset_restores_password_visibility_test();
    void password_change_layout_test();

    // Password access.
    void password_accessors_test();

    // Password validation.
    void invalid_password_input_test_data();
    void invalid_password_input_test();
    void valid_password_input_test();

    // Error handling.
    void show_error_test();

    // Vault information.
    void set_vault_information_test();
    void reset_preserves_vault_information_test();

private:
    void enter_password_change_page();

    void populate_password_fields(const QString& current, const QString& replacement, const QString& confirmation);

    std::unique_ptr<ui::SecurityPage> page_;

    QWidget* overview_page_ = nullptr;
    QWidget* change_password_page_ = nullptr;

    ui::SecretEdit* current_password_edit_ = nullptr;
    ui::SecretEdit* new_password_edit_ = nullptr;
    ui::SecretEdit* confirmation_edit_ = nullptr;

    QPushButton* change_password_button_ = nullptr;
    QPushButton* cancel_button_ = nullptr;
    QPushButton* submit_button_ = nullptr;

    QLabel* error_label_ = nullptr;

    QLabel* encryption_status_label_ = nullptr;
    QLabel* cipher_version_label_ = nullptr;
    QLabel* vault_path_label_ = nullptr;
    QLabel* file_size_label_ = nullptr;
};

// TEST LIFECYCLE
void SecurityPageTest::init() {
    page_ = std::make_unique<ui::SecurityPage>();

    overview_page_ = page_->findChild<QWidget*>("overviewPage");

    change_password_page_ = page_->findChild<QWidget*>("changePasswordPage");

    current_password_edit_ = page_->findChild<ui::SecretEdit*>("currentPasswordEdit");

    new_password_edit_ = page_->findChild<ui::SecretEdit*>("newPasswordEdit");

    confirmation_edit_ = page_->findChild<ui::SecretEdit*>("confirmationEdit");

    change_password_button_ = page_->findChild<QPushButton*>("changeMasterPasswordButton");

    cancel_button_ = page_->findChild<QPushButton*>("cancelButton");

    submit_button_ = page_->findChild<QPushButton*>("submitPasswordButton");

    error_label_ = page_->findChild<QLabel*>("passwordErrorLabel");

    encryption_status_label_ = page_->findChild<QLabel*>("encryptionStatusLabel");

    cipher_version_label_ = page_->findChild<QLabel*>("cipherVersionLabel");

    vault_path_label_ = page_->findChild<QLabel*>("vaultPathLabel");

    file_size_label_ = page_->findChild<QLabel*>("fileSizeLabel");

    QVERIFY(overview_page_);
    QVERIFY(change_password_page_);

    QVERIFY(current_password_edit_);
    QVERIFY(new_password_edit_);
    QVERIFY(confirmation_edit_);

    QVERIFY(change_password_button_);
    QVERIFY(cancel_button_);
    QVERIFY(submit_button_);

    QVERIFY(error_label_);

    QVERIFY(encryption_status_label_);
    QVERIFY(cipher_version_label_);
    QVERIFY(vault_path_label_);
    QVERIFY(file_size_label_);

    page_->show();
}

void SecurityPageTest::cleanup() { page_.reset(); }

void SecurityPageTest::enter_password_change_page() { change_password_button_->click(); }

void SecurityPageTest::populate_password_fields(const QString& current, const QString& replacement,
                                                const QString& confirmation) {

    current_password_edit_->setText(current);
    new_password_edit_->setText(replacement);
    confirmation_edit_->setText(confirmation);
}

// INITIAL STATE
void SecurityPageTest::initial_state_test() {
    QVERIFY(!page_->is_editing());

    QVERIFY(overview_page_->isVisible());
    QVERIFY(!change_password_page_->isVisible());

    QVERIFY(change_password_button_->isVisible());

    QVERIFY(current_password_edit_->text().isEmpty());
    QVERIFY(new_password_edit_->text().isEmpty());
    QVERIFY(confirmation_edit_->text().isEmpty());

    QVERIFY(error_label_->isHidden());
}

void SecurityPageTest::password_fields_masked_test() {
    QCOMPARE(current_password_edit_->echoMode(), QLineEdit::Password);

    QCOMPARE(new_password_edit_->echoMode(), QLineEdit::Password);

    QCOMPARE(confirmation_edit_->echoMode(), QLineEdit::Password);
}

// PASSWORD CHANGE LIFECYCLE
void SecurityPageTest::begin_password_change_test() {
    QVERIFY(!page_->is_editing());

    change_password_button_->click();

    QVERIFY(page_->is_editing());

    QVERIFY(change_password_page_->isVisible());
    QVERIFY(!overview_page_->isVisible());

    QVERIFY(current_password_edit_->isVisible());
    QVERIFY(new_password_edit_->isVisible());
    QVERIFY(confirmation_edit_->isVisible());
}

void SecurityPageTest::cancel_password_change_test() {
    enter_password_change_page();

    QVERIFY(page_->is_editing());

    QSignalSpy spy(page_.get(), &ui::SecurityPage::change_master_password_requested);

    QVERIFY(spy.isValid());

    cancel_button_->click();

    QVERIFY(!page_->is_editing());

    QVERIFY(overview_page_->isVisible());
    QVERIFY(!change_password_page_->isVisible());

    QCOMPARE(spy.count(), 0);
}

void SecurityPageTest::cancel_clears_passwords_test() {
    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    // Simulate an existing validation error.
    error_label_->setText("Incorrect master password.");
    error_label_->show();

    cancel_button_->click();

    QVERIFY(current_password_edit_->text().isEmpty());
    QVERIFY(new_password_edit_->text().isEmpty());
    QVERIFY(confirmation_edit_->text().isEmpty());

    QVERIFY(error_label_->text().isEmpty());
    QVERIFY(error_label_->isHidden());
}

void SecurityPageTest::reset_test() {
    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    error_label_->setText("Example error.");
    error_label_->show();

    page_->reset();

    QVERIFY(!page_->is_editing());

    QVERIFY(overview_page_->isVisible());
    QVERIFY(!change_password_page_->isVisible());

    QVERIFY(current_password_edit_->text().isEmpty());
    QVERIFY(new_password_edit_->text().isEmpty());
    QVERIFY(confirmation_edit_->text().isEmpty());

    QVERIFY(error_label_->text().isEmpty());
    QVERIFY(error_label_->isHidden());
}

void SecurityPageTest::reset_restores_password_visibility_test() {
    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    // Simulate the user revealing their passwords.
    current_password_edit_->setEchoMode(QLineEdit::Normal);
    new_password_edit_->setEchoMode(QLineEdit::Normal);
    confirmation_edit_->setEchoMode(QLineEdit::Normal);

    page_->reset();

    // Password fields must return to their masked state.
    QCOMPARE(current_password_edit_->echoMode(), QLineEdit::Password);

    QCOMPARE(new_password_edit_->echoMode(), QLineEdit::Password);

    QCOMPARE(confirmation_edit_->echoMode(), QLineEdit::Password);
}

void SecurityPageTest::password_change_layout_test() {
    auto* group = page_->findChild<QGroupBox*>("masterPasswordGroup");

    QVERIFY(group);

    QCoreApplication::processEvents();

    const int overview_height = group->height();

    // Entering the password change form must expand the group.
    enter_password_change_page();

    QTRY_VERIFY(group->height() > overview_height);

    // Cancelling must restore the original compact layout.
    cancel_button_->click();

    QTRY_COMPARE(group->height(), overview_height);
}

// PASSWORD ACCESS
void SecurityPageTest::password_accessors_test() {
    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    QCOMPARE(page_->current_password(), CURRENT_PASSWORD);
    QCOMPARE(page_->new_password(), NEW_PASSWORD);
}

// PASSWORD VALIDATION
void SecurityPageTest::invalid_password_input_test_data() {
    QTest::addColumn<QString>("current");
    QTest::addColumn<QString>("replacement");
    QTest::addColumn<QString>("confirmation");

    QTest::newRow("all fields empty") << QString{} << QString{} << QString{};

    QTest::newRow("empty current password") << QString{} << NEW_PASSWORD << NEW_PASSWORD;

    QTest::newRow("empty new password") << CURRENT_PASSWORD << QString{} << QString{};

    QTest::newRow("empty confirmation") << CURRENT_PASSWORD << NEW_PASSWORD << QString{};

    QTest::newRow("mismatched confirmation")
        << CURRENT_PASSWORD << NEW_PASSWORD << QStringLiteral("different-password");

    QTest::newRow("unchanged password") << CURRENT_PASSWORD << CURRENT_PASSWORD << CURRENT_PASSWORD;

    QTest::newRow("invalid new password")
        << CURRENT_PASSWORD << QStringLiteral("x'0123456789abcdef'") << QStringLiteral("x'0123456789abcdef'");

    QTest::newRow("invalid current password") << QStringLiteral("x'0123456789abcdef'") << NEW_PASSWORD << NEW_PASSWORD;
}

void SecurityPageTest::invalid_password_input_test() {
    QFETCH(QString, current);
    QFETCH(QString, replacement);
    QFETCH(QString, confirmation);

    enter_password_change_page();

    populate_password_fields(current, replacement, confirmation);

    QSignalSpy spy(page_.get(), &ui::SecurityPage::change_master_password_requested);

    QVERIFY(spy.isValid());

    submit_button_->click();

    // Invalid inputs must not initiate database operations.
    QCOMPARE(spy.count(), 0);

    // The user must remain in the password change form.
    QVERIFY(page_->is_editing());

    // Explain why submission was rejected.
    QVERIFY(error_label_->isVisible());
    QVERIFY(!error_label_->text().isEmpty());
}

void SecurityPageTest::valid_password_input_test() {
    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    // Simulate an error from a previous submission.
    error_label_->setText("Previous error.");
    error_label_->show();

    QSignalSpy spy(page_.get(), &ui::SecurityPage::change_master_password_requested);

    QVERIFY(spy.isValid());

    submit_button_->click();

    // Exactly one password change must be requested.
    QCOMPARE(spy.count(), 1);

    // The controller must be able to retrieve the inputs.
    QCOMPARE(page_->current_password(), CURRENT_PASSWORD);
    QCOMPARE(page_->new_password(), NEW_PASSWORD);

    // Clear previous validation errors.
    QVERIFY(error_label_->isHidden());
    QVERIFY(error_label_->text().isEmpty());

    // The operation has been requested, not completed.
    QVERIFY(page_->is_editing());
}

// ERROR HANDLING
void SecurityPageTest::show_error_test() {
    enter_password_change_page();

    const QString message = "Incorrect master password.";

    page_->show_error(message);

    QVERIFY(error_label_->isVisible());

    QCOMPARE(error_label_->text(), message);

    QVERIFY(page_->is_editing());
}

// VAULT INFORMATION
void SecurityPageTest::set_vault_information_test() {
    const QString path = "/example/accounts.db";
    const QString cipher_version = "4.10.0";
    constexpr qint64 file_size = 4096;

    page_->set_vault_information(path, cipher_version, file_size);

    QCOMPARE(encryption_status_label_->text(), QString{"Encrypted"});

    QCOMPARE(vault_path_label_->text(), path);

    QCOMPARE(cipher_version_label_->text(), cipher_version);

    QCOMPARE(file_size_label_->text(), QLocale().formattedDataSize(file_size));
}

void SecurityPageTest::reset_preserves_vault_information_test() {
    const QString path = "/example/accounts.db";
    const QString cipher_version = "4.10.0";
    constexpr qint64 file_size = 4096;

    page_->set_vault_information(path, cipher_version, file_size);

    enter_password_change_page();

    populate_password_fields(CURRENT_PASSWORD, NEW_PASSWORD, NEW_PASSWORD);

    page_->reset();

    // Resetting the password form must not clear vault metadata.
    QCOMPARE(vault_path_label_->text(), path);

    QCOMPARE(cipher_version_label_->text(), cipher_version);

    QCOMPARE(file_size_label_->text(), QLocale().formattedDataSize(file_size));

    QCOMPARE(encryption_status_label_->text(), QString{"Encrypted"});
}

QTEST_MAIN(SecurityPageTest)

#include "security_page_test.moc"
