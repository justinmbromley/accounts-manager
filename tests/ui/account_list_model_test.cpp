#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QStringListModel>
#include <QtTest>

#include "Account.h"
#include "AccountListModel.h"
#include "AccountSummary.h"
#include "Credential.h"
#include "CredentialType.h"

class AccountListModelTest : public QObject {
    Q_OBJECT

private slots:
    // Row count
    void row_count_empty_test();
    void row_count_with_accounts_test();
    void row_count_valid_parent_test();
    void row_count_no_child_rows_test();

    // Data retrieval
    void data_display_role_test();
    void data_display_role_empty_identifier_test();
    void data_custom_roles_test();
    void data_invalid_index_test();
    void data_unsupported_role_test();

    // Model population
    void set_accounts_replaces_existing_test();
    void set_accounts_empty_test();

    // Account identification
    void account_id_at_success_test();
    void account_id_at_invalid_index_test();

    // Index validation
    void foreign_model_index_test();

    // Qt model behaviour
    void model_reset_signal_test();
    void model_consistency_test();
};

// ROW COUNT

void AccountListModelTest::row_count_empty_test() {
    ui::AccountListModel model{};

    QCOMPARE(model.rowCount(), 0);
}

void AccountListModelTest::row_count_with_accounts_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};
    const core::Account outlook{"Outlook"};

    model.set_accounts({
        core::to_account_summary(gmail),
        core::to_account_summary(github),
        core::to_account_summary(outlook),
    });

    QCOMPARE(model.rowCount(), 3);
}

void AccountListModelTest::row_count_valid_parent_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    const auto parent = model.index(0, 0);

    QVERIFY(parent.isValid());

    // A list model should not contain child rows.
    QCOMPARE(model.rowCount(parent), 0);
}

void AccountListModelTest::row_count_no_child_rows_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({core::to_account_summary(gmail)});

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.rowCount(index), 0);
}

// DATA RETRIEVAL
void AccountListModelTest::data_display_role_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail",
                              {
                                  core::Credential{core::CredentialType::Email, "user@example.com"},
                              }};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    const auto result = model.data(index, Qt::DisplayRole);

    QCOMPARE(result.toString(), QString{"Gmail\nuser@example.com"});
}

void AccountListModelTest::data_display_role_empty_identifier_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    const auto result = model.data(index, Qt::DisplayRole);

    // No identifier means only the account name should be displayed.
    QCOMPARE(result.toString(), QString{"Gmail"});
}

void AccountListModelTest::data_custom_roles_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail",
                              {
                                  core::Credential{core::CredentialType::Email, "user@example.com"},
                              }};

    const auto summary = core::to_account_summary(gmail);

    model.set_accounts({summary});

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    QCOMPARE(model.data(index, ui::AccountListModel::NameRole).toString(), summary.name);

    QCOMPARE(model.data(index, ui::AccountListModel::IdentifierRole).toString(), summary.identifier);

    QCOMPARE(model.data(index, ui::AccountListModel::UpdatedAtRole).toDateTime(), summary.updated_at);
}

void AccountListModelTest::data_invalid_index_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    // Default-constructed invalid index.
    QVERIFY(!model.data(QModelIndex{}, Qt::DisplayRole).isValid());

    // Out-of-bounds row.
    const auto invalid_row = model.index(1, 0);

    QVERIFY(!invalid_row.isValid());
    QVERIFY(!model.data(invalid_row, Qt::DisplayRole).isValid());

    // Invalid column.
    const auto invalid_column = model.index(0, 1);

    QVERIFY(!invalid_column.isValid());
    QVERIFY(!model.data(invalid_column, Qt::DisplayRole).isValid());
}

void AccountListModelTest::data_unsupported_role_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    const int unsupported_role = Qt::UserRole + 100;

    const auto result = model.data(index, unsupported_role);

    QVERIFY(!result.isValid());
}

// MODEL POPULATION
void AccountListModelTest::set_accounts_replaces_existing_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};
    const core::Account outlook{"Outlook"};

    model.set_accounts({
        core::to_account_summary(gmail),
        core::to_account_summary(github),
    });

    QCOMPARE(model.rowCount(), 2);

    // Replace the existing accounts.
    model.set_accounts({
        core::to_account_summary(outlook),
    });

    QCOMPARE(model.rowCount(), 1);

    const auto index = model.index(0, 0);

    QVERIFY(index.isValid());

    QCOMPARE(model.data(index, ui::AccountListModel::NameRole).toString(), outlook.name());

    const auto id = model.account_id_at(index);

    QVERIFY(id.has_value());
    QCOMPARE(id.value(), outlook.id());
}

void AccountListModelTest::set_accounts_empty_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    QCOMPARE(model.rowCount(), 1);

    // Clear the existing accounts.
    model.set_accounts({});

    QCOMPARE(model.rowCount(), 0);
    QVERIFY(!model.index(0, 0).isValid());
}

// ACCOUNT IDENTIFICATION
void AccountListModelTest::account_id_at_success_test() {
    ui::AccountListModel model{};

    // Accounts can have identical names but different identities.
    const core::Account first{"Gmail"};
    const core::Account second{"Gmail"};

    QVERIFY(first.id() != second.id());

    model.set_accounts({
        core::to_account_summary(first),
        core::to_account_summary(second),
    });

    const auto first_id = model.account_id_at(model.index(0, 0));
    const auto second_id = model.account_id_at(model.index(1, 0));

    QVERIFY(first_id.has_value());
    QVERIFY(second_id.has_value());

    QCOMPARE(first_id.value(), first.id());
    QCOMPARE(second_id.value(), second.id());

    QVERIFY(first_id.value() != second_id.value());
}

void AccountListModelTest::account_id_at_invalid_index_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    QVERIFY(!model.account_id_at(QModelIndex{}).has_value());
    QVERIFY(!model.account_id_at(model.index(1, 0)).has_value());
    QVERIFY(!model.account_id_at(model.index(0, 1)).has_value());
}

// INDEX VALIDATION
void AccountListModelTest::foreign_model_index_test() {
    ui::AccountListModel model{};

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    QStringListModel other_model{QStringList{"GitHub"}};

    const auto foreign_index = other_model.index(0, 0);

    QVERIFY(foreign_index.isValid());
    QVERIFY(foreign_index.model() != &model);

    // Indices belonging to another model must be rejected.
    QVERIFY(!model.data(foreign_index, Qt::DisplayRole).isValid());
    QVERIFY(!model.account_id_at(foreign_index).has_value());
}

// QT MODEL BEHAVIOUR
void AccountListModelTest::model_reset_signal_test() {
    ui::AccountListModel model{};

    QSignalSpy about_to_reset_spy{&model, &QAbstractItemModel::modelAboutToBeReset};

    QSignalSpy reset_spy{&model, &QAbstractItemModel::modelReset};

    QVERIFY(about_to_reset_spy.isValid());
    QVERIFY(reset_spy.isValid());

    const core::Account gmail{"Gmail"};

    model.set_accounts({
        core::to_account_summary(gmail),
    });

    QCOMPARE(about_to_reset_spy.count(), 1);
    QCOMPARE(reset_spy.count(), 1);
}

void AccountListModelTest::model_consistency_test() {
    ui::AccountListModel model{};

    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::QtTest};

    const core::Account gmail{"Gmail"};
    const core::Account github{"GitHub"};

    model.set_accounts({
        core::to_account_summary(gmail),
        core::to_account_summary(github),
    });

    QCOMPARE(model.rowCount(), 2);

    model.set_accounts({
        core::to_account_summary(github),
    });

    QCOMPARE(model.rowCount(), 1);

    model.set_accounts({});

    QCOMPARE(model.rowCount(), 0);
}

QTEST_GUILESS_MAIN(AccountListModelTest)

#include "account_list_model_test.moc"
