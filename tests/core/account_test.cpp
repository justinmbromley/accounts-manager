#include "Account.h"
#include "Credential.h"
#include "CredentialType.h"
#include "ids/EntityIds.h"

#include <QDateTime>
#include <QString>
#include <QTest>
#include <vector>

class AccountTest : public QObject {
    Q_OBJECT

private slots:
    void create_account_with_credentials_test();
    void create_account_without_credentials_test();
    void create_account_time_test();

    void restore_account_test();

    void update_details_success_test();
    void update_details_empty_credentials();
    void update_details_unchanged();

    void equality_test();
};

void AccountTest::create_account_with_credentials_test() {
    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "jfitzgerald1998@gmail.com"},
        core::Credential{core::CredentialType::Password, "theSWAGLord()!!"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your favorite color?", "Blue"}},
    };

    const core::Account account{name, credentials};

    QVERIFY(account.id().is_valid());
    QCOMPARE(account.name(), name);
    QCOMPARE(account.credentials(), credentials);
}

void AccountTest::create_account_without_credentials_test() {
    const QString name = "Gmail";

    const core::Account account{name};

    QVERIFY(account.id().is_valid());
    QCOMPARE(account.name(), name);
    QVERIFY(account.credentials().empty());
}

void AccountTest::create_account_time_test() {
    const QString name = "Gmail";

    const core::Account account{name};

    QVERIFY(account.created_at().isValid());
    QVERIFY(account.updated_at().isValid());
    QCOMPARE(account.created_at(), account.updated_at());
}

void AccountTest::restore_account_test() {
    const core::AccountId id = core::AccountId();
    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "jfitzgerald1998@gmail.com"},
        core::Credential{core::CredentialType::Password, "theSWAGLord()!!"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your favorite color?", "Blue"}},
    };

    const QDateTime created_at(QDate(2025, 8, 23), QTime(8, 54, 0));
    const QDateTime updated_at(QDate(2026, 9, 2), QTime(13, 20, 42));

    const auto gmail = core::Account::restore(id, name, credentials, created_at, updated_at);

    // Compare if it's restored or not
    QVERIFY(gmail.id().is_valid());

    QCOMPARE(gmail.id(), id);
    QCOMPARE(gmail.name(), name);
    QCOMPARE(gmail.credentials(), credentials);
    QCOMPARE(gmail.created_at(), created_at);
    QCOMPARE(gmail.updated_at(), updated_at);
}

void AccountTest::update_details_success_test() {
    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "old_password"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your favorite color?", "Blue"}},
    };

    core::Account account{name, credentials};

    const auto id = account.id();
    const auto created_at = account.created_at();
    const auto updated_at = account.updated_at();

    const QString new_name = "Outlook";

    const std::vector<core::Credential> new_credentials{
        core::Credential{core::CredentialType::Password, "new_password"},
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"What is your dog's name?", "Snoopy"}},
    };

    // Ensure the modification timestamp can advance.
    QTest::qWait(10);

    account.update_details(new_name, new_credentials);

    // Verify that the account details were updated.
    QCOMPARE(account.name(), new_name);
    QVERIFY(account.credentials() == new_credentials);

    // Verify that the account's identity was preserved.
    QVERIFY(account.id() == id);
    QCOMPARE(account.created_at(), created_at);

    // Verify that the modification timestamp was updated.
    QVERIFY(account.updated_at() > updated_at);
}

void AccountTest::update_details_empty_credentials() {
    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "password"},
    };

    core::Account account{name, credentials};

    const auto updated_at = account.updated_at();

    // Ensure the modification timestamp can advance.
    QTest::qWait(10);

    // Remove all credentials without changing the account name.
    account.update_details(name, {});

    // Verify that all credentials were removed.
    QCOMPARE(account.name(), name);
    QVERIFY(account.credentials().empty());

    // Verify that the modification timestamp was updated.
    QVERIFY(account.updated_at() > updated_at);
}

void AccountTest::update_details_unchanged() {
    const QString name = "Gmail";

    const std::vector<core::Credential> credentials{
        core::Credential{core::CredentialType::Email, "user@example.com"},
        core::Credential{core::CredentialType::Password, "password"},
    };

    core::Account account{name, credentials};

    const auto updated_at = account.updated_at();

    // Ensure an unintended timestamp update can be detected.
    QTest::qWait(10);

    // Update the account with identical details.
    account.update_details(name, credentials);

    // Verify that the account details remain unchanged.
    QCOMPARE(account.name(), name);
    QVERIFY(account.credentials() == credentials);

    // Verify that the modification timestamp remains unchanged.
    QCOMPARE(account.updated_at(), updated_at);
}

void AccountTest::equality_test() {
    const core::Account account{"Gmail"};
    core::Account copy = account;

    // Accounts with identical state are equal.
    QVERIFY(account == copy);

    // Accounts with different identities are not equal.
    QVERIFY(account != core::Account{"Gmail"});

    // Accounts with the same identity but different state are not equal.
    copy.update_details("Personal Gmail", copy.credentials());

    QCOMPARE(account.id(), copy.id());
    QVERIFY(account != copy);
}

QTEST_MAIN(AccountTest)

#include "account_test.moc"
