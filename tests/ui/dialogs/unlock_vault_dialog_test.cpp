#include "UnlockVaultDialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QtTest>

#include <memory>

class UnlockVaultDialogTest : public QObject {
    Q_OBJECT

private slots:
    // TEST LIFECYCLE
    void init();
    void cleanup();

    // INITIAL STATE
    void initial_state_test();

    // MASTER PASSWORD
    void master_password_test_data();
    void master_password_test();

    // INPUT VALIDATION
    void invalid_password_test_data();
    void invalid_password_test();
    void valid_password_test();
    void validation_error_refresh_test();
    void premature_validation_test();

    // DIALOG CANCELLATION
    void cancel_test();

    // ERROR FEEDBACK
    void error_feedback_test();
    void password_change_clears_error_test();

private:
    std::unique_ptr<ui::UnlockVaultDialog> dialog_;

    QLineEdit* password_edit_ = nullptr;

    QLabel* password_error_label_ = nullptr;
    QLabel* unlock_error_label_ = nullptr;

    QPushButton* accept_button_ = nullptr;
    QPushButton* cancel_button_ = nullptr;
};

// TEST LIFECYCLE
void UnlockVaultDialogTest::init() {
    dialog_ = std::make_unique<ui::UnlockVaultDialog>();

    // Retrieve the widgets required by the tests.
    password_edit_ = dialog_->findChild<QLineEdit*>("passwordLineEdit");

    password_error_label_ = dialog_->findChild<QLabel*>("passwordErrorLabel");
    unlock_error_label_ = dialog_->findChild<QLabel*>("unlockErrorLabel");

    auto* button_box = dialog_->findChild<QDialogButtonBox*>("buttonBox");

    QVERIFY(password_edit_);
    QVERIFY(password_error_label_);
    QVERIFY(unlock_error_label_);
    QVERIFY(button_box);

    accept_button_ = button_box->button(QDialogButtonBox::Ok);
    cancel_button_ = button_box->button(QDialogButtonBox::Cancel);

    QVERIFY(accept_button_);
    QVERIFY(cancel_button_);

    // Display the dialog so widget visibility can be tested.
    dialog_->show();
}

void UnlockVaultDialogTest::cleanup() {
    dialog_.reset();

    password_edit_ = nullptr;

    password_error_label_ = nullptr;
    unlock_error_label_ = nullptr;

    accept_button_ = nullptr;
    cancel_button_ = nullptr;
}

// INITIAL STATE
void UnlockVaultDialogTest::initial_state_test() {
    QVERIFY(password_edit_->text().isEmpty());
    QCOMPARE(password_edit_->echoMode(), QLineEdit::Password);

    QVERIFY(password_error_label_->isHidden());
    QVERIFY(unlock_error_label_->isHidden());

    QCOMPARE(accept_button_->text(), QStringLiteral("Unlock vault"));

    QVERIFY(accept_button_->isDefault());
    QVERIFY(accept_button_->isEnabled());
    QVERIFY(cancel_button_->isEnabled());
}

// MASTER PASSWORD
void UnlockVaultDialogTest::master_password_test_data() {
    QTest::addColumn<QString>("password");

    QTest::newRow("empty") << QString{};

    QTest::newRow("ordinary") << QStringLiteral("test-master-password");

    QTest::newRow("whitespace") << QStringLiteral("  test master password  ");

    QTest::newRow("special and unicode characters") << QStringLiteral("密码🔐'!@#$%");
}

void UnlockVaultDialogTest::master_password_test() {
    QFETCH(QString, password);

    password_edit_->setText(password);

    QCOMPARE(dialog_->master_password(), password);
}

// INPUT VALIDATION
void UnlockVaultDialogTest::invalid_password_test_data() {
    QTest::addColumn<QString>("password");

    QTest::newRow("empty password") << QString{};

    QTest::newRow("invalid format") << QStringLiteral("x'1234'");
}

void UnlockVaultDialogTest::invalid_password_test() {
    QFETCH(QString, password);

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    password_edit_->setText(password);
    accept_button_->click();

    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->isVisible());

    QVERIFY(password_error_label_->isVisible());
    QVERIFY(!password_error_label_->text().isEmpty());

    QVERIFY(unlock_error_label_->isHidden());
}

void UnlockVaultDialogTest::valid_password_test() {
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    password_edit_->setText("test-master-password");
    accept_button_->click();

    QCOMPARE(accepted_spy.count(), 1);
    QCOMPARE(dialog_->result(), QDialog::Accepted);

    QVERIFY(dialog_->isHidden());
}

void UnlockVaultDialogTest::validation_error_refresh_test() {
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    // Introduce a validation error by submitting an empty password.
    accept_button_->click();

    QVERIFY(password_error_label_->isVisible());

    const QString original_error = password_error_label_->text();

    // Replacing invalid input with another invalid input should
    // update the existing validation feedback.
    password_edit_->setText("x'1234'");

    QVERIFY(password_error_label_->isVisible());
    QVERIFY(!password_error_label_->text().isEmpty());
    QVERIFY(password_error_label_->text() != original_error);

    // Correcting the input should clear the error without
    // automatically accepting the dialog.
    password_edit_->setText("valid-password");

    QVERIFY(password_error_label_->isHidden());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->isVisible());

    // The corrected password can now be submitted.
    accept_button_->click();

    QCOMPARE(accepted_spy.count(), 1);
    QCOMPARE(dialog_->result(), QDialog::Accepted);
}

void UnlockVaultDialogTest::premature_validation_test() {
    password_edit_->setText("x'1234'");

    // Validation feedback should only appear after submission.
    QVERIFY(password_error_label_->isHidden());

    accept_button_->click();

    QVERIFY(password_error_label_->isVisible());
}

// DIALOG CANCELLATION
void UnlockVaultDialogTest::cancel_test() {
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};
    QSignalSpy rejected_spy{dialog_.get(), &QDialog::rejected};

    password_edit_->setText("test-master-password");
    cancel_button_->click();

    QCOMPARE(accepted_spy.count(), 0);
    QCOMPARE(rejected_spy.count(), 1);
    QCOMPARE(dialog_->result(), QDialog::Rejected);

    QVERIFY(dialog_->isHidden());
}

// ERROR FEEDBACK
void UnlockVaultDialogTest::error_feedback_test() {
    const QString message = "Incorrect master password.";

    // Display an externally reported authentication failure.
    dialog_->show_error(message);

    QCOMPARE(unlock_error_label_->text(), message);
    QVERIFY(unlock_error_label_->isVisible());
    QVERIFY(password_error_label_->isHidden());
    QVERIFY(dialog_->isVisible());

    // Clear the authentication failure.
    dialog_->show_error(QString{});

    QVERIFY(unlock_error_label_->isHidden());
    QVERIFY(unlock_error_label_->text().isEmpty());
}

void UnlockVaultDialogTest::password_change_clears_error_test() {
    // Simulate a previously unsuccessful authentication attempt.
    password_edit_->setText("incorrect-password");
    dialog_->show_error("Incorrect master password.");

    QVERIFY(unlock_error_label_->isVisible());

    // Changing the password should clear outdated authentication
    // feedback without introducing new validation errors.
    password_edit_->setText("another-password");

    QVERIFY(unlock_error_label_->isHidden());
    QVERIFY(password_error_label_->isHidden());
    QVERIFY(dialog_->isVisible());
}

QTEST_MAIN(UnlockVaultDialogTest)

#include "unlock_vault_dialog_test.moc"
