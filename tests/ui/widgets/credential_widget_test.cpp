#include "CredentialWidget.h"

#include "Credential.h"
#include "CredentialType.h"
#include "SecretEdit.h"

#include <QApplication>
#include <QClipboard>
#include <QLabel>
#include <QSignalSpy>
#include <QToolButton>
#include <QtTest>

#include <cstddef>

namespace {

ui::SecretEdit* find_field(const ui::CredentialWidget& widget, const QString& accessible_name) {
    for (auto* field : widget.findChildren<ui::SecretEdit*>()) {
        if (field->accessibleName() == accessible_name) {
            return field;
        }
    }

    return nullptr;
}

QToolButton* find_copy_button(const ui::CredentialWidget& widget, const QString& accessible_name) {
    for (auto* button : widget.findChildren<QToolButton*>()) {
        if (button->accessibleName() == accessible_name) {
            return button;
        }
    }

    return nullptr;
}

} // namespace

class CredentialWidgetTest : public QObject {
    Q_OBJECT

private slots:
    void single_value_credential_test_data();
    void single_value_credential_test();

    void secret_qa_test();

    void invalid_credential_test_data();
    void invalid_credential_test();

    void secrets_visibility_test();
    void visibility_changed_signal_test();

    void copy_credential_test();
    void tab_widgets_test();
};

// SINGLE-VALUE CREDENTIALS
void CredentialWidgetTest::single_value_credential_test_data() {
    using core::CredentialType;

    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("label");
    QTest::addColumn<QString>("value");
    QTest::addColumn<bool>("secret");

    QTest::newRow("email") << static_cast<int>(CredentialType::Email) << QString{"Email"} << QString{"user@example.com"}
                           << false;

    QTest::newRow("username") << static_cast<int>(CredentialType::Username) << QString{"Username"}
                              << QString{"example_user"} << false;

    QTest::newRow("password") << static_cast<int>(CredentialType::Password) << QString{"Password"}
                              << QString{"examplePassword"} << true;

    QTest::newRow("recovery-phrase") << static_cast<int>(CredentialType::RecoveryPhrase) << QString{"Recovery phrase"}
                                     << QString{"example recovery phrase"} << true;

    QTest::newRow("pin") << static_cast<int>(CredentialType::Pin) << QString{"PIN"} << QString{"1234"} << true;

    QTest::newRow("expiry-date") << static_cast<int>(CredentialType::ExpiryDate) << QString{"Expiry date"}
                                 << QString{"12/30"} << false;

    QTest::newRow("phone-number") << static_cast<int>(CredentialType::PhoneNumber) << QString{"Phone number"}
                                  << QString{"0400123456"} << false;
}

void CredentialWidgetTest::single_value_credential_test() {
    QFETCH(int, type);
    QFETCH(QString, label);
    QFETCH(QString, value);
    QFETCH(bool, secret);

    const core::Credential credential{static_cast<core::CredentialType>(type), value};

    ui::CredentialWidget widget{credential};

    const auto fields = widget.findChildren<ui::SecretEdit*>();

    QCOMPARE(fields.size(), 1);

    const auto* field = fields.front();

    QCOMPARE(field->accessibleName(), label);
    QCOMPARE(field->text(), value);
    QVERIFY(field->isReadOnly());

    QCOMPARE(field->is_secret(), secret);
    QCOMPARE(widget.has_secrets(), secret);
    QVERIFY(!widget.has_visible_secrets());
}

// SECRET Q&A
void CredentialWidgetTest::secret_qa_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    QCOMPARE(widget.findChildren<ui::SecretEdit*>().size(), 2);

    const auto* question = find_field(widget, "Security question");
    const auto* answer = find_field(widget, "Security question answer");

    QVERIFY(question);
    QVERIFY(answer);

    QCOMPARE(question->text(), QString{"Favourite colour?"});
    QCOMPARE(answer->text(), QString{"Blue"});

    QVERIFY(question->isReadOnly());
    QVERIFY(answer->isReadOnly());

    QVERIFY(!question->is_secret());
    QVERIFY(answer->is_secret());

    QVERIFY(widget.has_secrets());
    QVERIFY(!widget.has_visible_secrets());
}

// INVALID CREDENTIALS
void CredentialWidgetTest::invalid_credential_test_data() {
    using core::CredentialType;

    QTest::addColumn<int>("type");
    QTest::addColumn<bool>("compound");

    QTest::newRow("unassigned-type") << static_cast<int>(CredentialType::None) << false;

    QTest::newRow("secret-qa-with-string") << static_cast<int>(CredentialType::SecretQA) << false;

    QTest::newRow("password-with-secret-qa") << static_cast<int>(CredentialType::Password) << true;
}

void CredentialWidgetTest::invalid_credential_test() {
    QFETCH(int, type);
    QFETCH(bool, compound);

    const core::CredentialValue value = compound ? core::CredentialValue{core::SecretQA{"Question", "Sensitive answer"}}
                                                 : core::CredentialValue{QString{"Sensitive value"}};

    const core::Credential credential{static_cast<core::CredentialType>(type), value};

    ui::CredentialWidget widget{credential};

    QVERIFY(widget.findChild<QLabel*>("invalidCredentialLabel"));

    // Malformed credentials must not expose their values.
    QVERIFY(widget.findChildren<ui::SecretEdit*>().isEmpty());
    QVERIFY(widget.findChildren<QToolButton*>().isEmpty());

    QVERIFY(widget.tab_widgets().empty());
    QVERIFY(!widget.has_secrets());
    QVERIFY(!widget.has_visible_secrets());
}

// CREDENTIAL VISIBILITY
void CredentialWidgetTest::secrets_visibility_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    const auto* question = find_field(widget, "Security question");
    const auto* answer = find_field(widget, "Security question answer");

    QVERIFY(question);
    QVERIFY(answer);

    QVERIFY(!widget.has_visible_secrets());

    widget.set_secrets_visible(true);

    QVERIFY(widget.has_visible_secrets());
    QVERIFY(answer->is_revealed());
    QVERIFY(!question->is_revealed());

    widget.set_secrets_visible(false);

    QVERIFY(!widget.has_visible_secrets());
    QVERIFY(!answer->is_revealed());
    QVERIFY(!question->is_revealed());
}

void CredentialWidgetTest::visibility_changed_signal_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    auto* field = find_field(widget, "Password");
    QVERIFY(field);

    QSignalSpy spy{&widget, &ui::CredentialWidget::visibility_changed};

    QVERIFY(spy.isValid());

    // Individual field changes must propagate to the parent.
    field->set_revealed(true);

    QCOMPARE(spy.size(), 1);
    QVERIFY(widget.has_visible_secrets());

    spy.clear();

    widget.set_secrets_visible(false);

    QCOMPARE(spy.size(), 1);
    QVERIFY(!widget.has_visible_secrets());
}

// CLIPBOARD
void CredentialWidgetTest::copy_credential_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    auto* copy_question = find_copy_button(widget, "Copy Security question");

    auto* copy_answer = find_copy_button(widget, "Copy Security question answer");

    const auto* answer = find_field(widget, "Security question answer");

    QVERIFY(copy_question);
    QVERIFY(copy_answer);
    QVERIFY(answer);

    auto* clipboard = QApplication::clipboard();

    clipboard->setText("Placeholder");

    copy_question->click();

    QCOMPARE(clipboard->text(), QString{"Favourite colour?"});

    // Copying a masked credential must copy its original value.
    QVERIFY(!answer->is_revealed());

    copy_answer->click();

    QCOMPARE(clipboard->text(), QString{"Blue"});
    QVERIFY(!answer->is_revealed());

    // Copying a revealed credential must behave identically.
    widget.set_secrets_visible(true);

    clipboard->setText("Placeholder");

    copy_answer->click();

    QCOMPARE(clipboard->text(), QString{"Blue"});
}

// KEYBOARD NAVIGATION
void CredentialWidgetTest::tab_widgets_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    auto* question = find_field(widget, "Security question");
    auto* answer = find_field(widget, "Security question answer");

    auto* copy_question = find_copy_button(widget, "Copy Security question");

    auto* copy_answer = find_copy_button(widget, "Copy Security question answer");

    QVERIFY(question);
    QVERIFY(answer);
    QVERIFY(copy_question);
    QVERIFY(copy_answer);

    const auto widgets = widget.tab_widgets();

    QCOMPARE(widgets.size(), std::size_t{4});

    QCOMPARE(widgets.at(0), static_cast<QWidget*>(question));
    QCOMPARE(widgets.at(1), static_cast<QWidget*>(copy_question));
    QCOMPARE(widgets.at(2), static_cast<QWidget*>(answer));
    QCOMPARE(widgets.at(3), static_cast<QWidget*>(copy_answer));
}

QTEST_MAIN(CredentialWidgetTest)

#include "credential_widget_test.moc"
