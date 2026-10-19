#include "Database.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTest>

class DatabaseTest : public QObject {
    Q_OBJECT

private slots:
    void open_database_test();
    void initialise_database_test();
};

void DatabaseTest::open_database_test() {
    // Method under test
    auto db = data::open_database(":memory:");

    QVERIFY(db.isValid());
    QVERIFY(db.isOpen());

    QCOMPARE(db.driverName(), QString("QSQLITE"));
    QCOMPARE(db.databaseName(), QString(":memory:"));
}

void DatabaseTest::initialise_database_test() {
    auto db = data::open_database(":memory:");

    // Method under test
    const auto result = data::initialise_schema(db);

    QVERIFY(result);

    // Check tables were created
    QVERIFY(db.tables().contains("accounts"));
    QVERIFY(db.tables().contains("credentials"));

    // Check accounts table structure
    const auto accounts = db.record("accounts");

    QVERIFY(accounts.contains("id"));
    QVERIFY(accounts.contains("name"));
    QVERIFY(accounts.contains("created_at"));
    QVERIFY(accounts.contains("updated_at"));

    // Check credentials table structure
    const auto credentials = db.record("credentials");

    QVERIFY(credentials.contains("id"));
    QVERIFY(credentials.contains("account_id"));
    QVERIFY(credentials.contains("type"));
    QVERIFY(credentials.contains("value"));
}

QTEST_GUILESS_MAIN(DatabaseTest)

#include "database_test.moc"
