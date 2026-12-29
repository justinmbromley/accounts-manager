
#include "ApplicationController.h"
#include "VaultSession.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QPushButton>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <functional>
#include <utility>

namespace {

// TEST CONFIGURATION
constexpr int MODAL_POLL_INTERVAL = 10;
constexpr int MODAL_TIMEOUT = 5000;

const QString MASTER_PASSWORD = QStringLiteral("test-master-password");
const QString INCORRECT_PASSWORD = QStringLiteral("incorrect-password");

// DATABASE HELPERS
QStringList database_connections() {
    auto connections = QSqlDatabase::connectionNames();
    connections.sort();

    return connections;
}

// WINDOW HELPERS
QMainWindow* find_main_window() {
    for (auto* widget : QApplication::topLevelWidgets()) {
        auto* window = qobject_cast<QMainWindow*>(widget);

        if (window && window->objectName() == "MainWindow" && window->isVisible()) {
            return window;
        }
    }

    return nullptr;
}

// AUTHENTICATION HELPERS
struct AuthenticationAttempt {
    QString password;
    bool cancel = false;
};

struct AuthenticationResult {
    qsizetype dialogs_handled = 0;
    QString error;
};

// Allow additional checks before each authentication attempt.
using DialogInspection = std::function<QString(QDialog&, qsizetype)>;

// Interact with synchronous authentication dialogs through
// the nested event loop created by QDialog::exec().
template <typename Action>
AuthenticationResult run_authentication_action(Action&& action, const QString& expected_dialog,
                                               const QList<AuthenticationAttempt>& attempts,
                                               const DialogInspection& inspect_dialog = {}) {

    AuthenticationResult result;

    QTimer timer;

    QTimer watchdog;
    watchdog.setSingleShot(true);

    // Preserve the first failure and dismiss the active modal.
    const auto fail_dialog = [&](const QString& message) {
        if (result.error.isEmpty()) {
            result.error = message;
        }

        auto* modal = QApplication::activeModalWidget();

        if (auto* dialog = qobject_cast<QDialog*>(modal)) {
            dialog->reject();

        } else if (modal) {
            modal->close();
        }
    };

    QObject::connect(&timer, &QTimer::timeout, &timer, [&] {
        auto* modal = QApplication::activeModalWidget();

        if (!modal) {
            return;
        }

        // Dismiss any subsequent dialogs following a failure.
        if (!result.error.isEmpty()) {
            fail_dialog(result.error);
            return;
        }

        auto* dialog = qobject_cast<QDialog*>(modal);

        // Ensure the expected authentication dialog was displayed.
        if (!dialog || dialog->objectName() != expected_dialog) {
            fail_dialog("Unexpected modal widget.");
            return;
        }

        // Prevent unexpected authentication retries from hanging the test.
        if (result.dialogs_handled >= attempts.size()) {
            fail_dialog("Unexpected authentication retry.");
            return;
        }

        // Inspect the application state before interacting with the dialog.
        if (inspect_dialog) {
            const auto error = inspect_dialog(*dialog, result.dialogs_handled);

            if (!error.isEmpty()) {
                fail_dialog(error);
                return;
            }
        }

        const auto& attempt = attempts.at(result.dialogs_handled);

        // Locate the dialog confirmation and cancellation buttons.
        auto* button_box = dialog->findChild<QDialogButtonBox*>("buttonBox");

        if (!button_box) {
            fail_dialog("Authentication button box not found.");
            return;
        }

        // Simulate cancelling authentication.
        if (attempt.cancel) {
            auto* cancel_button = button_box->button(QDialogButtonBox::Cancel);

            if (!cancel_button || !cancel_button->isEnabled()) {
                fail_dialog("Authentication cancel button unavailable.");
                return;
            }

            ++result.dialogs_handled;

            cancel_button->click();

            if (dialog->isVisible()) {
                fail_dialog("Authentication dialog did not close.");
            }

            return;
        }

        // Locate the master password input.
        auto* password_edit = dialog->findChild<QLineEdit*>("passwordLineEdit");

        if (!password_edit) {
            fail_dialog("Master password input not found.");
            return;
        }

        password_edit->setText(attempt.password);

        // Vault creation also requires password confirmation.
        if (expected_dialog == "CreateVaultDialog") {
            auto* confirmation_edit = dialog->findChild<QLineEdit*>("confirmationLineEdit");

            if (!confirmation_edit) {
                fail_dialog("Password confirmation input not found.");
                return;
            }

            confirmation_edit->setText(attempt.password);
        }

        auto* submit_button = button_box->button(QDialogButtonBox::Ok);

        if (!submit_button || !submit_button->isEnabled()) {
            fail_dialog("Authentication submit button unavailable.");
            return;
        }

        // Submit the completed authentication dialog.
        ++result.dialogs_handled;

        submit_button->click();

        // Valid dialog input should close the dialog regardless of
        // whether the subsequent database authentication succeeds.
        if (dialog->isVisible()) {
            fail_dialog("Authentication dialog did not close.");
        }
    });

    // Prevent an unhandled modal dialog from blocking the test.
    QObject::connect(&watchdog, &QTimer::timeout, &watchdog, [&] { fail_dialog("Authentication action timed out."); });

    timer.start(MODAL_POLL_INTERVAL);
    watchdog.start(MODAL_TIMEOUT);

    // Execute the operation while modal interaction is scheduled.
    std::forward<Action>(action)();

    timer.stop();
    watchdog.stop();

    // Ensure every expected authentication attempt occurred.
    if (result.error.isEmpty() && result.dialogs_handled != attempts.size()) {

        result.error = QString{"Expected %1 authentication dialogs, but handled %2."}
                           .arg(attempts.size())
                           .arg(result.dialogs_handled);
    }

    return result;
}

} // namespace

class ApplicationControllerTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    // APPLICATION STARTUP
    void startup_test_data();
    void startup_test();

    // VAULT LOCKING
    void lock_vault_test_data();
    void lock_vault_test();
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

    // Prepare an existing encrypted vault when required.
    if (existing_vault) {
        data::VaultSession vault{path};

        QVERIFY(vault.create(MASTER_PASSWORD).has_value());

        vault.lock();
    }

    // Record the database connections before startup.
    const auto original_connections = database_connections();

    {
        app::ApplicationController controller{path};

        bool started = false;

        // Interact with the appropriate startup dialog.
        const auto result = run_authentication_action([&]() { started = controller.start(); }, expected_dialog,
                                                      {{.password = MASTER_PASSWORD, .cancel = cancel}});

        QVERIFY2(result.error.isEmpty(), qPrintable(result.error));

        QCOMPARE(result.dialogs_handled, 1);

        // Verify the application lifecycle behaviour.
        QCOMPARE(started, !cancel);

        QCOMPARE(find_main_window() != nullptr, !cancel);

        // Existing vaults must remain present even when
        // authentication is cancelled.
        QCOMPARE(QFile::exists(path), existing_vault || !cancel);

        if (cancel) {
            // Cancelled startup must not leave an open connection.
            QCOMPARE(database_connections(), original_connections);

        } else {
            // Successful startup must establish one vault connection.
            QCOMPARE(database_connections().size(), original_connections.size() + 1);
        }
    }

    // Controller destruction must release the database connection.
    QCOMPARE(database_connections(), original_connections);

    // Controller destruction must remove the authenticated window.
    QVERIFY(!find_main_window());
}

// VAULT LOCKING
void ApplicationControllerTest::lock_vault_test_data() {
    QTest::addColumn<bool>("cancel");
    QTest::addColumn<bool>("incorrect_password_first");

    QTest::newRow("unlock again") << false << false;

    QTest::newRow("cancel unlock") << true << false;

    QTest::newRow("incorrect password then unlock") << false << true;

    QTest::newRow("incorrect password then cancel") << true << true;
}

void ApplicationControllerTest::lock_vault_test() {
    QFETCH(bool, cancel);
    QFETCH(bool, incorrect_password_first);

    // Create an isolated directory for the test vault.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());

    const QString path = directory.filePath("vault.db");

    // Prepare an existing encrypted vault.
    {
        data::VaultSession vault{path};

        QVERIFY(vault.create(MASTER_PASSWORD).has_value());

        vault.lock();
    }

    // Record the database connections before authentication.
    const auto original_connections = database_connections();

    {
        app::ApplicationController controller{path};

        bool started = false;

        // Start the authenticated application.
        const auto startup_result = run_authentication_action([&]() { started = controller.start(); },
                                                              "UnlockVaultDialog", {{.password = MASTER_PASSWORD}});

        QVERIFY2(startup_result.error.isEmpty(), qPrintable(startup_result.error));

        QCOMPARE(startup_result.dialogs_handled, 1);

        QVERIFY(started);

        // Track the original window so its destruction can be verified.
        QPointer<QMainWindow> original_window{find_main_window()};

        QVERIFY(!original_window.isNull());

        const auto unlocked_connections = database_connections();

        QCOMPARE(unlocked_connections.size(), original_connections.size() + 1);

        // Locate the vault locking action.
        auto* lock_button = original_window->findChild<QPushButton*>("lockVaultButton");

        QVERIFY(lock_button);
        QVERIFY(lock_button->isEnabled());

        // Exercise the normal application quit policy.
        const bool original_quit_policy = QApplication::quitOnLastWindowClosed();

        const auto restore_quit_policy =
            qScopeGuard([original_quit_policy] { QApplication::setQuitOnLastWindowClosed(original_quit_policy); });

        QApplication::setQuitOnLastWindowClosed(true);

        // Construct the expected reauthentication attempts.
        QList<AuthenticationAttempt> attempts;

        if (incorrect_password_first) {
            attempts.push_back({.password = INCORRECT_PASSWORD});
        }

        attempts.push_back({.password = MASTER_PASSWORD, .cancel = cancel});

        qsizetype locked_states_observed = 0;

        // Verify that the application is locked before every
        // authentication attempt, including retries.
        const auto inspect_locked_state = [&](QDialog& dialog, qsizetype attempt_index) -> QString {
            // The previous authenticated window must be destroyed.
            if (!original_window.isNull()) {
                return "Original main window was not destroyed.";
            }

            // No authenticated window may be visible while locked.
            if (find_main_window()) {
                return "Authenticated window visible while vault is locked.";
            }

            // All vault database connections must be released.
            if (database_connections() != original_connections) {
                return "Database connection remained open while locked.";
            }

            // Temporary window closures must not terminate the application.
            if (QApplication::quitOnLastWindowClosed()) {
                return "Application quit policy was not disabled.";
            }

            // Failed authentication must display error feedback.
            if (attempt_index > 0) {
                auto* error_label = dialog.findChild<QLabel*>("unlockErrorLabel");

                if (!error_label || !error_label->isVisible() || error_label->text().isEmpty()) {

                    return "Authentication failure feedback was not displayed.";
                }
            }

            ++locked_states_observed;

            return {};
        };

        // Request locking and interact with the reauthentication dialogs.
        const auto lock_result = run_authentication_action(
            [&]() {
                lock_button->click();

                // Deliver the queued lock request to the controller.
                // The authentication timers remain active while
                // lock_vault() executes its modal dialog.
                QCoreApplication::sendPostedEvents(&controller, QEvent::MetaCall);
            },
            "UnlockVaultDialog", attempts, inspect_locked_state);

        QVERIFY2(lock_result.error.isEmpty(), qPrintable(lock_result.error));

        QCOMPARE(lock_result.dialogs_handled, attempts.size());

        // The vault must remain locked before every authentication attempt.
        QCOMPARE(locked_states_observed, attempts.size());

        // The original authenticated window must have been destroyed.
        QVERIFY(original_window.isNull());

        // The normal application quit policy must be restored.
        QVERIFY(QApplication::quitOnLastWindowClosed());

        if (cancel) {
            // Cancelled reauthentication must leave no active session.
            QVERIFY(!find_main_window());

            QCOMPARE(database_connections(), original_connections);

        } else {
            // Successful reauthentication must create a new session.
            auto* reopened_window = find_main_window();

            QVERIFY(reopened_window);

            const auto reopened_connections = database_connections();

            QCOMPARE(reopened_connections.size(), original_connections.size() + 1);

            // Identify the newly established vault connection.
            auto new_connections = reopened_connections;

            for (const auto& connection : original_connections) {
                QVERIFY(new_connections.removeOne(connection));
            }

            QCOMPARE(new_connections.size(), 1);

            // The previous database connection must not be reused.
            QVERIFY(!unlocked_connections.contains(new_connections.front()));

            // The reconstructed window must support another lock request.
            auto* reopened_lock_button = reopened_window->findChild<QPushButton*>("lockVaultButton");

            QVERIFY(reopened_lock_button);
            QVERIFY(reopened_lock_button->isEnabled());
        }

        // Locking must not delete the persistent vault.
        QVERIFY(QFile::exists(path));
    }

    // Controller destruction must release all owned connections.
    QCOMPARE(database_connections(), original_connections);

    // No authenticated windows may remain after destruction.
    QVERIFY(!find_main_window());
}

QTEST_MAIN(ApplicationControllerTest)

#include "application_controller_test.moc"
