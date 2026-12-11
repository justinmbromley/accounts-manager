#include "AccountValidator.h"

#include <QTest>

class AccountValidatorTest : public QObject {
    Q_OBJECT

private slots:
    void valid_account_name();
    void valid_account_name_with_spaces();
    void valid_account_name_with_surrounding_whitespace();

    void invalid_empty_account_name();
    void invalid_whitespace_account_name();
    void invalid_tabs_and_newlines_account_name();
};

void AccountValidatorTest::valid_account_name() { QVERIFY(core::is_valid_account_name("Gmail")); }

void AccountValidatorTest::valid_account_name_with_spaces() { QVERIFY(core::is_valid_account_name("Personal Gmail")); }

void AccountValidatorTest::valid_account_name_with_surrounding_whitespace() {
    QVERIFY(core::is_valid_account_name("  Gmail  "));
}

void AccountValidatorTest::invalid_empty_account_name() { QVERIFY(!core::is_valid_account_name("")); }

void AccountValidatorTest::invalid_whitespace_account_name() { QVERIFY(!core::is_valid_account_name("   ")); }

void AccountValidatorTest::invalid_tabs_and_newlines_account_name() { QVERIFY(!core::is_valid_account_name("\t\n\r")); }

QTEST_GUILESS_MAIN(AccountValidatorTest)

#include "account_validator_test.moc"
