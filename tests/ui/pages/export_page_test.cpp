#include "AccountService.h"
#include "Credential.h"
#include "CredentialType.h"
#include "ExportPage.h"
#include "InMemoryAccountRepository.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <initializer_list>
#include <memory>

namespace {

// MODAL DIALOG HELPERS
struct DialogStep {
    QString title;
    QMessageBox::StandardButton button;
};

// Clicks the export button and handles the expected message boxes.
// NoButton represents the custom export confirmation button.
bool run_export(QPushButton* export_button, std::initializer_list<DialogStep> steps) {

    auto next = steps.begin();
    bool success = true;

    QTimer timer;

    QObject::connect(&timer, &QTimer::timeout, [&]() {
        auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());

        if (!dialog) {
            return;
        }

        // Reject unexpected dialogs.
        if (next == steps.end() || dialog->windowTitle() != next->title) {

            success = false;
            dialog->reject();

            return;
        }

        QAbstractButton* button = nullptr;

        if (next->button == QMessageBox::NoButton) {
            // Locate the custom confirmation button.
            for (auto* candidate : dialog->buttons()) {
                if (dialog->buttonRole(candidate) == QMessageBox::AcceptRole) {

                    button = candidate;
                    break;
                }
            }
        } else {
            button = dialog->button(next->button);
        }

        if (!button) {
            success = false;
            dialog->reject();

            return;
        }

        ++next;

        button->click();
    });

    timer.start(10);

    export_button->click();

    timer.stop();

    return success && next == steps.end();
}

} // namespace

class ExportPageTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // UI STATE
    void initial_state_test();
    void format_selection_test();
    void destination_selected_test();
    void format_changed_test();

    // EXPORT WORKFLOW
    void cancel_export_test();
    void json_export_test();
    void csv_export_test();

    // ERROR HANDLING
    void unsupported_csv_export_test();
    void existing_destination_test();

    // SECURITY
    void export_file_permissions_test();

private:
    // HELPERS
    [[nodiscard]] bool create_test_account();
    [[nodiscard]] bool confirm_export();

    // TEST DEPENDENCIES
    std::unique_ptr<QTemporaryDir> directory_;
    std::unique_ptr<data::InMemoryAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::ExportPage> page_;

    // UI WIDGETS
    QRadioButton* json_radio_button_ = nullptr;
    QRadioButton* csv_radio_button_ = nullptr;
    QLineEdit* destination_line_edit_ = nullptr;
    QPushButton* export_button_ = nullptr;
    QLabel* csv_warning_label_ = nullptr;
};

// TEST LIFECYCLE
void ExportPageTest::init() {
    directory_ = std::make_unique<QTemporaryDir>();

    QVERIFY(directory_->isValid());

    repository_ = std::make_unique<data::InMemoryAccountRepository>();

    service_ = std::make_unique<core::AccountService>(*repository_);

    page_ = std::make_unique<ui::ExportPage>(*service_);

    // Retrieve the relevant widgets.
    json_radio_button_ = page_->findChild<QRadioButton*>("jsonRadioButton");

    csv_radio_button_ = page_->findChild<QRadioButton*>("csvRadioButton");

    destination_line_edit_ = page_->findChild<QLineEdit*>("destinationLineEdit");

    export_button_ = page_->findChild<QPushButton*>("exportAccountsButton");

    csv_warning_label_ = page_->findChild<QLabel*>("csvWarningLabel");

    QVERIFY(json_radio_button_);
    QVERIFY(csv_radio_button_);
    QVERIFY(destination_line_edit_);
    QVERIFY(export_button_);
    QVERIFY(csv_warning_label_);

    // Required for widget visibility checks.
    page_->show();
}

void ExportPageTest::cleanup() {
    page_.reset();
    service_.reset();
    repository_.reset();
    directory_.reset();
}

// HELPERS
bool ExportPageTest::create_test_account() {
    const auto result = service_->create_account(
        "GitHub", {core::Credential{core::CredentialType::Username, QString{"example"}},
                   core::Credential{core::CredentialType::Email, QString{"example@example.com"}},
                   core::Credential{core::CredentialType::Password, QString{"example-password"}}});

    return result.has_value();
}

bool ExportPageTest::confirm_export() {
    return run_export(export_button_, {{"Export unencrypted credentials?", QMessageBox::NoButton},
                                       {"Export successful", QMessageBox::Ok}});
}

// UI STATE
void ExportPageTest::initial_state_test() {
    QVERIFY(json_radio_button_->isChecked());
    QVERIFY(!csv_radio_button_->isChecked());

    QVERIFY(!csv_warning_label_->isVisible());

    QVERIFY(destination_line_edit_->isReadOnly());
    QVERIFY(destination_line_edit_->text().isEmpty());

    QVERIFY(!export_button_->isEnabled());
}

void ExportPageTest::format_selection_test() {
    // Select CSV.
    csv_radio_button_->click();

    QVERIFY(csv_radio_button_->isChecked());
    QVERIFY(!json_radio_button_->isChecked());
    QVERIFY(csv_warning_label_->isVisible());

    // Return to JSON.
    json_radio_button_->click();

    QVERIFY(json_radio_button_->isChecked());
    QVERIFY(!csv_radio_button_->isChecked());
    QVERIFY(!csv_warning_label_->isVisible());
}

void ExportPageTest::destination_selected_test() {
    const QString path = directory_->filePath("accounts.json");

    // Simulate a destination being selected.
    destination_line_edit_->setText(path);

    QVERIFY(export_button_->isEnabled());

    // Clearing the destination disables export.
    destination_line_edit_->clear();

    QVERIFY(!export_button_->isEnabled());
}

void ExportPageTest::format_changed_test() {
    destination_line_edit_->setText(directory_->filePath("accounts.json"));

    QVERIFY(export_button_->isEnabled());

    // Switching to CSV invalidates the JSON destination.
    csv_radio_button_->click();

    QVERIFY(destination_line_edit_->text().isEmpty());
    QVERIFY(!export_button_->isEnabled());

    destination_line_edit_->setText(directory_->filePath("accounts.csv"));

    QVERIFY(export_button_->isEnabled());

    // Switching back to JSON also clears the destination.
    json_radio_button_->click();

    QVERIFY(destination_line_edit_->text().isEmpty());
    QVERIFY(!export_button_->isEnabled());
}

// EXPORT WORKFLOW
void ExportPageTest::cancel_export_test() {
    QVERIFY(create_test_account());

    const QString path = directory_->filePath("accounts.json");

    destination_line_edit_->setText(path);

    QVERIFY(run_export(export_button_, {{"Export unencrypted credentials?", QMessageBox::Cancel}}));

    // Cancelling must not create an export file.
    QVERIFY(!QFileInfo::exists(path));

    // No temporary export files should remain.
    QVERIFY(QDir{directory_->path()}.entryList(QDir::Files | QDir::Hidden).isEmpty());

    // Preserve the destination for another attempt.
    QCOMPARE(destination_line_edit_->text(), path);

    QVERIFY(export_button_->isEnabled());
}

void ExportPageTest::json_export_test() {
    QVERIFY(create_test_account());

    const QString path = directory_->filePath("accounts.json");

    destination_line_edit_->setText(path);

    QVERIFY(confirm_export());

    // Read the completed export.
    QFile file{path};

    QVERIFY(file.open(QIODevice::ReadOnly));

    const auto document = QJsonDocument::fromJson(file.readAll());

    QVERIFY(document.isObject());

    const auto root = document.object();

    QCOMPARE(root.value("format").toString(), QString{"accounts-manager"});

    QCOMPARE(root.value("version").toInt(), 1);

    const auto accounts = root.value("accounts").toArray();

    QCOMPARE(accounts.size(), 1);

    const auto account = accounts.at(0).toObject();

    QCOMPARE(account.value("name").toString(), QString{"GitHub"});

    QCOMPARE(account.value("credentials").toArray().size(), 3);

    // Successful export resets the destination.
    QVERIFY(destination_line_edit_->text().isEmpty());
    QVERIFY(!export_button_->isEnabled());
    QVERIFY(json_radio_button_->isChecked());
}

void ExportPageTest::csv_export_test() {
    QVERIFY(create_test_account());

    csv_radio_button_->click();

    const QString path = directory_->filePath("accounts.csv");

    destination_line_edit_->setText(path);

    QVERIFY(confirm_export());

    QFile file{path};

    QVERIFY(file.open(QIODevice::ReadOnly));

    QCOMPARE(file.readAll(), QByteArray{"name,username,email,password\r\n"
                                        "GitHub,example,example@example.com,"
                                        "example-password\r\n"});

    // Successful export resets the destination.
    QVERIFY(destination_line_edit_->text().isEmpty());
    QVERIFY(!export_button_->isEnabled());
    QVERIFY(csv_radio_button_->isChecked());
}

// ERROR HANDLING
void ExportPageTest::unsupported_csv_export_test() {
    // Create an account containing a credential
    // that cannot be represented in CSV.
    const auto result = service_->create_account(
        "GitHub", {core::Credential{core::CredentialType::SecretQA,
                                    core::SecretQA{"What was your first pet's name?", "Example"}}});

    QVERIFY(result.has_value());

    csv_radio_button_->click();

    const QString path = directory_->filePath("accounts.csv");

    destination_line_edit_->setText(path);

    QVERIFY(run_export(export_button_, {{"Export unencrypted credentials?", QMessageBox::NoButton},
                                        {"CSV export failed", QMessageBox::Ok}}));

    // The entire export must be rejected.
    QVERIFY(!QFileInfo::exists(path));

    QVERIFY(QDir{directory_->path()}.entryList(QDir::Files | QDir::Hidden).isEmpty());

    // Preserve the destination following failure.
    QCOMPARE(destination_line_edit_->text(), path);

    QVERIFY(export_button_->isEnabled());
}

void ExportPageTest::existing_destination_test() {
    QVERIFY(create_test_account());

    const QString path = directory_->filePath("accounts.json");

    destination_line_edit_->setText(path);

    const QByteArray original_data{"original contents"};

    // Simulate the destination being created after selection.
    {
        QFile file{path};

        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::NewOnly));

        QCOMPARE(file.write(original_data), original_data.size());
    }

    QVERIFY(run_export(export_button_, {{"Destination already exists", QMessageBox::Ok}}));

    // Verify that the original file has not been overwritten.
    QFile file{path};

    QVERIFY(file.open(QIODevice::ReadOnly));

    QCOMPARE(file.readAll(), original_data);
}

// SECURITY
void ExportPageTest::export_file_permissions_test() {
#ifdef Q_OS_UNIX
    QVERIFY(create_test_account());

    const QString path = directory_->filePath("accounts.json");

    destination_line_edit_->setText(path);

    QVERIFY(confirm_export());

    const QFileInfo file_info{path};

    QVERIFY(file_info.exists());

    // Check owner, group and other permission bits.
    const auto permission_mask = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
                                 QFileDevice::ReadGroup | QFileDevice::WriteGroup | QFileDevice::ExeGroup |
                                 QFileDevice::ReadOther | QFileDevice::WriteOther | QFileDevice::ExeOther;

    const auto expected_permissions = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

    // Expect owner read/write permissions only (0600).
    QCOMPARE(file_info.permissions() & permission_mask, expected_permissions);
#else
    QSKIP("Unix file permissions are required.");
#endif
}

QTEST_MAIN(ExportPageTest)

#include "export_page_test.moc"
