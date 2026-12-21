#include "MasterPasswordValidator.h"

#include <QString>
#include <QTest>

class MasterPasswordValidatorTest : public QObject {
    Q_OBJECT

private slots:
    void is_valid_master_password_test_data();
    void is_valid_master_password_test();
};

// TEST DATA
void MasterPasswordValidatorTest::is_valid_master_password_test_data() {
    QTest::addColumn<QString>("password");
    QTest::addColumn<bool>("expected");

    // VALID PASSWORDS
    QTest::newRow("ordinary_password") << QStringLiteral("master-password") << true;

    QTest::newRow("special_characters") << QStringLiteral("password'\"!@#$%") << true;

    QTest::newRow("unicode_password") << QStringLiteral("\u65E5\u672C\u8A9E") << true;

    QTest::newRow("whitespace") << QStringLiteral(" master password ") << true;

    QTest::newRow("whitespace_only") << QStringLiteral("   ") << true;

    QTest::newRow("internal_raw_key_prefix") << QStringLiteral("passwordx'1234") << true;

    // INVALID PASSWORDS
    QTest::newRow("empty_password") << QString{} << false;

    QString null_password = QStringLiteral("password");
    null_password.append(QChar(u'\0'));
    null_password.append(QStringLiteral("suffix"));

    QTest::newRow("embedded_null_character") << null_password << false;

    QTest::newRow("lowercase_raw_key_prefix") << QStringLiteral("x'123456'") << false;

    QTest::newRow("uppercase_raw_key_prefix") << QStringLiteral("X'123456'") << false;
}

// VALIDATION
void MasterPasswordValidatorTest::is_valid_master_password_test() {
    QFETCH(QString, password);
    QFETCH(bool, expected);

    QCOMPARE(core::is_valid_master_password(password), expected);
}

QTEST_APPLESS_MAIN(MasterPasswordValidatorTest)

#include "master_password_validator_test.moc"
