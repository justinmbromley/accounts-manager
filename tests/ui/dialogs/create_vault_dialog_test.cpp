#include "CreateVaultDialog.h"

#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

class CreateVaultDialogTest : public QObject {
    Q_OBJECT

private slots:
    // TEST LIFECYCLE
    void init();
    void cleanup();

    // TESTS
    void master_password_preserves_whitespace();
    void rejects_invalid_password();
    void rejects_mismatched_passwords();
    void accepts_valid_matching_passwords();
    void clears_errors_when_corrected();

private:
    std::unique_ptr<ui::CreateVaultDialog> dialog_;

    QLineEdit* password_ = nullptr;
    QLineEdit* confirmation_ = nullptr;

    QLabel* password_error_ = nullptr;
    QLabel* confirmation_error_ = nullptr;

    const QString valid_password_ = "ExampleMasterPassword123!";
};

// TEST LIFECYCLE

void CreateVaultDialogTest::init() {
    dialog_ = std::make_unique<ui::CreateVaultDialog>();

    password_ = dialog_->findChild<QLineEdit*>("passwordLineEdit");
    confirmation_ = dialog_->findChild<QLineEdit*>("confirmationLineEdit");

    password_error_ = dialog_->findChild<QLabel*>("passwordErrorLabel");
    confirmation_error_ = dialog_->findChild<QLabel*>("confirmationErrorLabel");

    QVERIFY(password_);
    QVERIFY(confirmation_);
    QVERIFY(password_error_);
    QVERIFY(confirmation_error_);
}

void CreateVaultDialogTest::cleanup() {
    dialog_.reset();

    password_ = nullptr;
    confirmation_ = nullptr;

    password_error_ = nullptr;
    confirmation_error_ = nullptr;
}

// MASTER PASSWORD

void CreateVaultDialogTest::master_password_preserves_whitespace() {
    const QString password = "  ExampleMasterPassword123!  ";

    password_->setText(password);

    QCOMPARE(dialog_->master_password(), password);
}

// INVALID PASSWORD

void CreateVaultDialogTest::rejects_invalid_password() {
    QSignalSpy accepted(dialog_.get(), &QDialog::accepted);

    // Submit an empty password.
    password_->clear();
    confirmation_->clear();

    dialog_->accept();

    // The dialog must not be accepted.
    QCOMPARE(accepted.count(), 0);

    // Password validation feedback must be displayed.
    QVERIFY(!password_error_->isHidden());
    QVERIFY(!password_error_->text().isEmpty());
}

// MISMATCHED PASSWORDS

void CreateVaultDialogTest::rejects_mismatched_passwords() {
    QSignalSpy accepted(dialog_.get(), &QDialog::accepted);

    password_->setText(valid_password_);
    confirmation_->setText(valid_password_ + "different");

    dialog_->accept();

    // The dialog must not be accepted.
    QCOMPARE(accepted.count(), 0);

    // Only the confirmation should be invalid.
    QVERIFY(password_error_->isHidden());
    QVERIFY(!confirmation_error_->isHidden());
    QVERIFY(!confirmation_error_->text().isEmpty());
}

// VALID PASSWORDS

void CreateVaultDialogTest::accepts_valid_matching_passwords() {
    QSignalSpy accepted(dialog_.get(), &QDialog::accepted);

    password_->setText(valid_password_);
    confirmation_->setText(valid_password_);

    dialog_->accept();

    // The dialog must be accepted exactly once.
    QCOMPARE(accepted.count(), 1);
    QCOMPARE(dialog_->result(), int(QDialog::Accepted));

    // The entered master password must remain accessible.
    QCOMPARE(dialog_->master_password(), valid_password_);

    // No validation errors should remain.
    QVERIFY(password_error_->isHidden());
    QVERIFY(confirmation_error_->isHidden());
}

// VALIDATION FEEDBACK

void CreateVaultDialogTest::clears_errors_when_corrected() {
    QSignalSpy accepted(dialog_.get(), &QDialog::accepted);

    // Submit an invalid password.
    password_->clear();
    confirmation_->clear();

    dialog_->accept();

    QVERIFY(!password_error_->isHidden());

    // Correct the password.
    password_->setText(valid_password_);

    QVERIFY(password_error_->isHidden());

    // Submit a mismatched confirmation.
    confirmation_->setText(valid_password_ + "different");

    dialog_->accept();

    QVERIFY(!confirmation_error_->isHidden());

    // Correct the confirmation.
    confirmation_->setText(valid_password_);

    QVERIFY(confirmation_error_->isHidden());

    // Correcting inputs must not automatically accept the dialog.
    QCOMPARE(accepted.count(), 0);
}

QTEST_MAIN(CreateVaultDialogTest)

#include "create_vault_dialog_test.moc"
