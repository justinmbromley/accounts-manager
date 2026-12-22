#include "ApplicationController.h"
#include "VaultSession.h"

#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QSqlDatabase>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class ApplicationControllerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    // APPLICATION STARTUP
    void startup_test_data();
    void startup_test();
};

// TEST INITIALISATION
void ApplicationControllerTest::initTestCase() {
    // Prevent temporary dialog and window closures from
    // terminating the application during testing.
    QApplication::setQuitOnLastWindowClosed(false);
}

// APPLICATION STARTUP
void ApplicationControllerTest::startup_test_data() {
    QTest::addColumn<bool>("existing_vault");
    QTest::addColumn<bool>("cancel");
    QTest::addColumn<QString>("expected_dialog");

    QTest::newRow("create vault") << false << false << QStringLiteral("CreateVaultDialog");

    QTest::newRow("cancel creation") << false << true << QStringLiteral("CreateVaultDialog");

    QTest::newRow("unlock vault") << true << false << QStringLiteral("UnlockVaultDialog");

    QTest::newRow("cancel unlock") << true << true << QStringLiteral("UnlockVaultDialog");
}

void ApplicationControllerTest::startup_test() {
    QFETCH(bool, existing_vault);
    QFETCH(bool, cancel);
    QFETCH(QString, expected_dialog);

    // Create an isolated directory for the test vault.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString path = directory.filePath("vault.db");
    const QString password = QStringLiteral("test-master-password");

    // Prepare an existing encrypted vault when required.
    if (existing_vault) {
        data::VaultSession vault{path};

        QVERIFY(vault.create(password).has_value());

        vault.lock();
    }

    // Record the database connections before startup.
    auto original_connections = QSqlDatabase::connectionNames();
    original_connections.sort();

    bool dialog_seen = false;
    bool dialog_interacted = false;
    bool main_window_visible = false;
    bool started = false;

    {
        app::ApplicationController controller{path};

        // Schedule interaction with the startup dialog.
        QTimer timer;
        timer.setSingleShot(true);

        connect(&timer, &QTimer::timeout, this, [&] {
            auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());

            if (!dialog) {
                return;
            }

            // Verify that the appropriate dialog was displayed.
            dialog_seen = dialog->objectName() == expected_dialog;

            if (!dialog_seen) {
                dialog->reject();
                return;
            }

            // Simulate the user cancelling the dialog.
            if (cancel) {
                dialog_interacted = true;
                dialog->reject();
                return;
            }

            // Locate the master password input.
            auto* password_edit = dialog->findChild<QLineEdit*>("passwordLineEdit");

            auto* button_box = dialog->findChild<QDialogButtonBox*>("buttonBox");

            if (!password_edit || !button_box) {
                dialog->reject();
                return;
            }

            password_edit->setText(password);

            // New vaults require password confirmation.
            if (!existing_vault) {
                auto* confirmation_edit = dialog->findChild<QLineEdit*>("confirmationLineEdit");

                if (!confirmation_edit) {
                    dialog->reject();
                    return;
                }

                confirmation_edit->setText(password);
            }

            auto* submit_button = button_box->button(QDialogButtonBox::Ok);

            if (!submit_button || !submit_button->isEnabled()) {
                dialog->reject();
                return;
            }

            // Submit the completed dialog.
            dialog_interacted = true;
            submit_button->click();
        });

        timer.start(0);

        // Start the application.
        started = controller.start();

        timer.stop();

        // Check whether the authenticated main window is visible.
        for (auto* widget : QApplication::topLevelWidgets()) {
            if (qobject_cast<QMainWindow*>(widget) && widget->objectName() == "MainWindow" && widget->isVisible()) {
                main_window_visible = true;
                break;
            }
        }
    }

    // Verify the application lifecycle behaviour.
    QVERIFY2(dialog_seen, "Expected startup dialog was not displayed");
    QVERIFY2(dialog_interacted, "Could not interact with startup dialog");

    QCOMPARE(started, !cancel);
    QCOMPARE(main_window_visible, !cancel);

    // Existing vaults must remain present even when startup is cancelled.
    QCOMPARE(QFile::exists(path), existing_vault || !cancel);

    // Verify that controller destruction released its database connection.
    auto remaining_connections = QSqlDatabase::connectionNames();
    remaining_connections.sort();

    QCOMPARE(remaining_connections, original_connections);
}

QTEST_MAIN(ApplicationControllerTest)

#include "application_controller_test.moc"
