#include "AccountService.h"
#include "ImportPage.h"
#include "InMemoryAccountRepository.h"

#include <QLineEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QtTest>

#include <memory>

class ImportPageTest : public QObject {
    Q_OBJECT

private slots:
    // TEST LIFECYCLE
    void init();
    void cleanup();

    // INITIAL STATE
    void import_button_initially_disabled();
    void json_format_initially_selected();

    // SOURCE SELECTION
    void selecting_source_enables_import_button();
    void clearing_source_disables_import_button();

    // FORMAT SELECTION
    void changing_format_clears_source();
    void changing_format_disables_import_button();

private:
    std::unique_ptr<data::InMemoryAccountRepository> repository_;
    std::unique_ptr<core::AccountService> service_;
    std::unique_ptr<ui::ImportPage> page_;

    QLineEdit* source_line_edit_ = nullptr;
    QPushButton* import_button_ = nullptr;
    QRadioButton* json_radio_button_ = nullptr;
    QRadioButton* csv_radio_button_ = nullptr;
};

// TEST LIFECYCLE
void ImportPageTest::init() {
    // Construct an independent repository and service for each test.
    repository_ = std::make_unique<data::InMemoryAccountRepository>();
    service_ = std::make_unique<core::AccountService>(*repository_);

    // Construct the widget under test.
    page_ = std::make_unique<ui::ImportPage>(*service_);

    // Retrieve the relevant UI controls.
    source_line_edit_ = page_->findChild<QLineEdit*>("sourceLineEdit");

    import_button_ = page_->findChild<QPushButton*>("importAccountsButton");

    json_radio_button_ = page_->findChild<QRadioButton*>("jsonRadioButton");

    csv_radio_button_ = page_->findChild<QRadioButton*>("csvRadioButton");

    // Ensure all required controls exist.
    QVERIFY(source_line_edit_);
    QVERIFY(import_button_);
    QVERIFY(json_radio_button_);
    QVERIFY(csv_radio_button_);
}

void ImportPageTest::cleanup() {
    // Release dependencies in reverse construction order.
    page_.reset();
    service_.reset();
    repository_.reset();

    source_line_edit_ = nullptr;
    import_button_ = nullptr;
    json_radio_button_ = nullptr;
    csv_radio_button_ = nullptr;
}

// INITIAL STATE
void ImportPageTest::import_button_initially_disabled() {
    QVERIFY(source_line_edit_->text().isEmpty());
    QVERIFY(!import_button_->isEnabled());
}

void ImportPageTest::json_format_initially_selected() {
    QVERIFY(json_radio_button_->isChecked());
    QVERIFY(!csv_radio_button_->isChecked());
}

// SOURCE SELECTION
void ImportPageTest::selecting_source_enables_import_button() {
    QVERIFY(!import_button_->isEnabled());

    // Simulate successful source file selection.
    source_line_edit_->setText("/tmp/accounts.json");

    QVERIFY(import_button_->isEnabled());
}

void ImportPageTest::clearing_source_disables_import_button() {
    // Establish an existing source selection.
    source_line_edit_->setText("/tmp/accounts.json");

    QVERIFY(import_button_->isEnabled());

    // Remove the selected source.
    source_line_edit_->clear();

    QVERIFY(!import_button_->isEnabled());
}

// FORMAT SELECTION
void ImportPageTest::changing_format_clears_source() {
    // Establish a source for the initial JSON format.
    source_line_edit_->setText("/tmp/accounts.json");

    QVERIFY(!source_line_edit_->text().isEmpty());

    // Switch to CSV.
    csv_radio_button_->click();

    QVERIFY(csv_radio_button_->isChecked());
    QVERIFY(source_line_edit_->text().isEmpty());

    // Establish a source for the CSV format.
    source_line_edit_->setText("/tmp/accounts.csv");

    // Switch back to JSON.
    json_radio_button_->click();

    QVERIFY(json_radio_button_->isChecked());
    QVERIFY(source_line_edit_->text().isEmpty());
}

void ImportPageTest::changing_format_disables_import_button() {
    // Establish a source for the initial JSON format.
    source_line_edit_->setText("/tmp/accounts.json");

    QVERIFY(import_button_->isEnabled());

    // Switch to CSV.
    csv_radio_button_->click();

    QVERIFY(!import_button_->isEnabled());

    // Establish a source for the CSV format.
    source_line_edit_->setText("/tmp/accounts.csv");

    QVERIFY(import_button_->isEnabled());

    // Switch back to JSON.
    json_radio_button_->click();

    QVERIFY(!import_button_->isEnabled());
}

QTEST_MAIN(ImportPageTest)

#include "import_page_test.moc"
