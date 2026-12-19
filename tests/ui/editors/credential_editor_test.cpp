#include "CredentialEditor.h"

#include "Credential.h"
#include "CredentialType.h"
#include "SecretEdit.h"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalSpy>
#include <QWidget>
#include <QtTest>

#include <stdexcept>
#include <vector>

namespace {

QComboBox* type_combo(const ui::CredentialEditor& editor) { return editor.findChild<QComboBox*>("typeComboBox"); }

ui::SecretEdit* value_field(const ui::CredentialEditor& editor) {
    return editor.findChild<ui::SecretEdit*>("valueLineEdit");
}

ui::SecretEdit* answer_field(const ui::CredentialEditor& editor) {
    return editor.findChild<ui::SecretEdit*>("answerLineEdit");
}

QLabel* error_label(const ui::CredentialEditor& editor) { return editor.findChild<QLabel*>("errorLabel"); }

QPushButton* remove_button(const ui::CredentialEditor& editor) {
    return editor.findChild<QPushButton*>("removeButton");
}

QWidget* drag_handle(const ui::CredentialEditor& editor) { return editor.findChild<QWidget*>("dragHandle"); }

} // namespace

class CredentialEditorTest : public QObject {
    Q_OBJECT

private slots:
    // Credential information.
    void initial_state_test();

    void set_credential_test_data();
    void set_credential_test();

    void unsupported_credential_test();

    // Input configuration.
    void change_type_test();

    // Validation.
    void validation_test_data();
    void validation_test();

    void validation_error_lifecycle_test();

    // Signals.
    void changed_signal_test();
    void remove_requested_test();

    // Keyboard interaction.
    void remove_keyboard_shortcut_test_data();
    void remove_keyboard_shortcut_test();

    void move_keyboard_shortcut_test_data();
    void move_keyboard_shortcut_test();

    void tab_widgets_test();

    // Drag and drop.
    void drag_requested_test();
};

// INITIAL STATE
void CredentialEditorTest::initial_state_test() {
    ui::CredentialEditor editor;

    const auto credential = editor.credential();

    QVERIFY(credential.id.is_valid());

    QCOMPARE(credential.type, core::CredentialType::Email);
    QVERIFY(std::holds_alternative<QString>(credential.value));
    QVERIFY(std::get<QString>(credential.value).isEmpty());

    auto* value = value_field(editor);
    auto* answer = answer_field(editor);
    auto* error = error_label(editor);

    QVERIFY(value);
    QVERIFY(answer);
    QVERIFY(error);

    QVERIFY(!value->is_secret());
    QVERIFY(answer->isHidden());
    QVERIFY(error->isHidden());
}

// CREDENTIAL INFORMATION
void CredentialEditorTest::set_credential_test_data() {
    using core::CredentialType;

    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("value");
    QTest::addColumn<QString>("answer");
    QTest::addColumn<bool>("secret");

    QTest::newRow("email") << static_cast<int>(CredentialType::Email) << QString{"user@example.com"} << QString{}
                           << false;

    QTest::newRow("username") << static_cast<int>(CredentialType::Username) << QString{"example_user"} << QString{}
                              << false;

    QTest::newRow("password") << static_cast<int>(CredentialType::Password) << QString{"examplePassword"} << QString{}
                              << true;

    QTest::newRow("secret-qa") << static_cast<int>(CredentialType::SecretQA) << QString{"Favourite colour?"}
                               << QString{"Blue"} << false;

    QTest::newRow("recovery-phrase") << static_cast<int>(CredentialType::RecoveryPhrase)
                                     << QString{"example recovery phrase"} << QString{} << true;

    QTest::newRow("pin") << static_cast<int>(CredentialType::Pin) << QString{"1234"} << QString{} << true;

    QTest::newRow("expiry-date") << static_cast<int>(CredentialType::ExpiryDate) << QString{"12/30"} << QString{}
                                 << false;

    QTest::newRow("phone-number") << static_cast<int>(CredentialType::PhoneNumber) << QString{"0400123456"} << QString{}
                                  << false;
}

void CredentialEditorTest::set_credential_test() {
    QFETCH(int, type);
    QFETCH(QString, value);
    QFETCH(QString, answer);
    QFETCH(bool, secret);

    const auto credential_type = static_cast<core::CredentialType>(type);

    const bool is_qa = credential_type == core::CredentialType::SecretQA;

    const core::CredentialValue credential_value =
        is_qa ? core::CredentialValue{core::SecretQA{value, answer}} : core::CredentialValue{value};

    const core::Credential original{credential_type, credential_value};

    ui::CredentialEditor editor;

    QSignalSpy changed_spy{&editor, &ui::CredentialEditor::changed};

    QSignalSpy expanded_spy{&editor, &ui::CredentialEditor::expanded};

    QVERIFY(changed_spy.isValid());
    QVERIFY(expanded_spy.isValid());

    editor.set_credential(original);

    // Restoration must preserve the entire credential, including its ID.
    QVERIFY(editor.credential() == original);

    auto* primary = value_field(editor);
    auto* secondary = answer_field(editor);

    QVERIFY(primary);
    QVERIFY(secondary);

    QCOMPARE(primary->text(), value);
    QCOMPARE(primary->is_secret(), secret);
    QVERIFY(!primary->is_revealed());

    QCOMPARE(secondary->isHidden(), !is_qa);

    if (is_qa) {
        QCOMPARE(secondary->text(), answer);
        QVERIFY(secondary->is_secret());
        QVERIFY(!secondary->is_revealed());
    }

    QVERIFY(editor.validate(false) == nullptr);

    // Loading existing data must not behave like a user edit.
    QVERIFY(changed_spy.isEmpty());
    QVERIFY(expanded_spy.isEmpty());
}

void CredentialEditorTest::unsupported_credential_test() {
    ui::CredentialEditor editor;

    const core::Credential original{core::CredentialType::Username, "example_user"};

    editor.set_credential(original);

    const core::Credential unsupported{core::CredentialType::None, QString{"unsupported"}};

    QVERIFY_EXCEPTION_THROWN(editor.set_credential(unsupported), std::runtime_error);

    // An unsupported type must not replace the current credential.
    QVERIFY(editor.credential() == original);
}

// INPUT CONFIGURATION
void CredentialEditorTest::change_type_test() {
    using core::CredentialType;

    ui::CredentialEditor editor;

    const core::Credential original{CredentialType::Password, "examplePassword"};

    editor.set_credential(original);

    auto* combo = type_combo(editor);
    auto* value = value_field(editor);
    auto* answer = answer_field(editor);
    auto* error = error_label(editor);

    QVERIFY(combo);
    QVERIFY(value);
    QVERIFY(answer);
    QVERIFY(error);

    value->set_revealed(true);

    QVERIFY(value->is_revealed());

    QSignalSpy changed_spy{&editor, &ui::CredentialEditor::changed};

    QSignalSpy expanded_spy{&editor, &ui::CredentialEditor::expanded};

    const int qa_index = combo->findData(static_cast<int>(CredentialType::SecretQA));

    QVERIFY(qa_index >= 0);

    combo->setCurrentIndex(qa_index);

    // Changing types must not carry an old password into the new field.
    QVERIFY(value->text().isEmpty());
    QVERIFY(answer->text().isEmpty());

    QVERIFY(!value->is_secret());
    QVERIFY(!value->is_revealed());

    QVERIFY(!answer->isHidden());
    QVERIFY(answer->is_secret());
    QVERIFY(!answer->is_revealed());

    QCOMPARE(changed_spy.size(), 1);
    QCOMPARE(expanded_spy.size(), 1);

    value->setText("Favourite colour?");
    answer->setText("Blue");

    const auto qa = editor.credential();

    QCOMPARE(qa.id, original.id);
    QCOMPARE(qa.type, CredentialType::SecretQA);

    QVERIFY((std::get<core::SecretQA>(qa.value) == core::SecretQA{"Favourite colour?", "Blue"}));

    // Introduce an error before changing types again.
    answer->clear();
    QCOMPARE(editor.validate(true), static_cast<QWidget*>(answer));
    QVERIFY(!error->isHidden());

    changed_spy.clear();
    expanded_spy.clear();

    const int username_index = combo->findData(static_cast<int>(CredentialType::Username));

    QVERIFY(username_index >= 0);

    combo->setCurrentIndex(username_index);

    QVERIFY(value->text().isEmpty());
    QVERIFY(answer->text().isEmpty());
    QVERIFY(answer->isHidden());
    QVERIFY(error->isHidden());

    QCOMPARE(editor.credential().id, original.id);
    QCOMPARE(changed_spy.size(), 1);

    QVERIFY(expanded_spy.isEmpty());
}

// VALIDATION
void CredentialEditorTest::validation_test_data() {
    using core::CredentialType;

    QTest::addColumn<int>("type");
    QTest::addColumn<QString>("value");
    QTest::addColumn<QString>("answer");
    QTest::addColumn<int>("invalid_field");

    // Invalid field:
    // -1 = valid
    //  0 = primary input
    //  1 = answer input

    QTest::newRow("valid-email") << static_cast<int>(CredentialType::Email) << QString{"user@example.com"} << QString{}
                                 << -1;

    QTest::newRow("empty-email") << static_cast<int>(CredentialType::Email) << QString{} << QString{} << 0;

    QTest::newRow("empty-password") << static_cast<int>(CredentialType::Password) << QString{} << QString{} << 0;

    QTest::newRow("valid-secret-qa") << static_cast<int>(CredentialType::SecretQA) << QString{"Favourite colour?"}
                                     << QString{"Blue"} << -1;

    QTest::newRow("empty-secret-qa") << static_cast<int>(CredentialType::SecretQA) << QString{} << QString{} << 0;

    QTest::newRow("missing-question") << static_cast<int>(CredentialType::SecretQA) << QString{"   "} << QString{"Blue"}
                                      << 0;

    QTest::newRow("missing-answer") << static_cast<int>(CredentialType::SecretQA) << QString{"Favourite colour?"}
                                    << QString{"   "} << 1;
}

void CredentialEditorTest::validation_test() {
    QFETCH(int, type);
    QFETCH(QString, value);
    QFETCH(QString, answer);
    QFETCH(int, invalid_field);

    const auto credential_type = static_cast<core::CredentialType>(type);

    const core::CredentialValue credential_value = credential_type == core::CredentialType::SecretQA
                                                       ? core::CredentialValue{core::SecretQA{value, answer}}
                                                       : core::CredentialValue{value};

    ui::CredentialEditor editor;

    editor.set_credential(core::Credential{credential_type, credential_value});

    auto* primary = value_field(editor);
    auto* secondary = answer_field(editor);
    auto* error = error_label(editor);

    QVERIFY(primary);
    QVERIFY(secondary);
    QVERIFY(error);

    QWidget* expected = nullptr;

    if (invalid_field == 0) {
        expected = primary;
    } else if (invalid_field == 1) {
        expected = secondary;
    }

    // Silent validation must identify errors without displaying them.
    QCOMPARE(editor.validate(false), expected);

    QVERIFY(error->isHidden());

    // Explicit validation must display an error for invalid input.
    QCOMPARE(editor.validate(true), expected);

    QCOMPARE(error->isHidden(), expected == nullptr);

    if (expected) {
        QVERIFY(!error->text().isEmpty());
    }
}

void CredentialEditorTest::validation_error_lifecycle_test() {
    ui::CredentialEditor editor;

    auto* value = value_field(editor);
    auto* error = error_label(editor);

    QVERIFY(value);
    QVERIFY(error);

    // Invalid input should not introduce errors before submission.
    value->setText("   ");

    QVERIFY(error->isHidden());

    QCOMPARE(editor.validate(true), static_cast<QWidget*>(value));

    QVERIFY(!error->isHidden());
    QVERIFY(!error->text().isEmpty());

    // Correcting the input should automatically dismiss the error.
    value->setText("user@example.com");

    QVERIFY(error->isHidden());
    QVERIFY(error->text().isEmpty());

    // New errors should remain hidden until explicit validation.
    value->clear();

    QVERIFY(error->isHidden());

    QCOMPARE(editor.validate(true), static_cast<QWidget*>(value));

    QVERIFY(!error->isHidden());
}

// SIGNALS
void CredentialEditorTest::changed_signal_test() {
    ui::CredentialEditor editor;

    const core::Credential original{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    editor.set_credential(original);

    auto* value = value_field(editor);
    auto* answer = answer_field(editor);

    QVERIFY(value);
    QVERIFY(answer);

    QSignalSpy spy{&editor, &ui::CredentialEditor::changed};

    QVERIFY(spy.isValid());

    value->setText("Favourite animal?");

    QCOMPARE(spy.size(), 1);

    answer->setText("Cat");

    QCOMPARE(spy.size(), 2);

    const auto updated = editor.credential();

    QCOMPARE(updated.id, original.id);

    QVERIFY((std::get<core::SecretQA>(updated.value) == core::SecretQA{"Favourite animal?", "Cat"}));

    // Revealing a secret does not modify the credential.
    spy.clear();

    answer->set_revealed(true);

    QVERIFY(spy.isEmpty());
    QVERIFY(editor.credential() == updated);
}

void CredentialEditorTest::remove_requested_test() {
    ui::CredentialEditor editor;

    auto* button = remove_button(editor);
    QVERIFY(button);

    QSignalSpy spy{&editor, &ui::CredentialEditor::remove_requested};

    QVERIFY(spy.isValid());

    button->click();

    QCOMPARE(spy.size(), 1);
}

// KEYBOARD INTERACTION
void CredentialEditorTest::remove_keyboard_shortcut_test_data() {
    QTest::addColumn<int>("key");

    QTest::newRow("return") << static_cast<int>(Qt::Key_Return);

    QTest::newRow("enter") << static_cast<int>(Qt::Key_Enter);
}

void CredentialEditorTest::remove_keyboard_shortcut_test() {
    QFETCH(int, key);

    ui::CredentialEditor editor;

    auto* button = remove_button(editor);
    QVERIFY(button);

    QSignalSpy spy{&editor, &ui::CredentialEditor::remove_requested};

    QVERIFY(spy.isValid());

    editor.show();
    editor.activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(&editor));

    button->setFocus();

    QTRY_VERIFY(button->hasFocus());

    QTest::keyClick(button, static_cast<Qt::Key>(key));

    QTRY_COMPARE(spy.size(), 1);
}

void CredentialEditorTest::move_keyboard_shortcut_test_data() {
    QTest::addColumn<int>("key");
    QTest::addColumn<int>("offset");

    QTest::newRow("move-up") << static_cast<int>(Qt::Key_Up) << -1;

    QTest::newRow("move-down") << static_cast<int>(Qt::Key_Down) << 1;
}

void CredentialEditorTest::move_keyboard_shortcut_test() {
    QFETCH(int, key);
    QFETCH(int, offset);

    ui::CredentialEditor editor;

    auto* value = value_field(editor);
    QVERIFY(value);

    QSignalSpy spy{&editor, &ui::CredentialEditor::move_requested};

    QVERIFY(spy.isValid());

    editor.show();
    editor.activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(&editor));

    value->setFocus();

    QTRY_VERIFY(value->hasFocus());

    QTest::keyClick(value, static_cast<Qt::Key>(key), Qt::AltModifier);

    QTRY_COMPARE(spy.size(), 1);

    QCOMPARE(spy.takeFirst().at(0).toInt(), offset);
}

void CredentialEditorTest::tab_widgets_test() {
    ui::CredentialEditor editor;

    editor.set_credential(
        core::Credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}});

    const std::vector<QWidget*> expected{drag_handle(editor), type_combo(editor), value_field(editor),
                                         answer_field(editor), remove_button(editor)};

    for (const auto* widget : expected) {
        QVERIFY(widget);
    }

    QVERIFY(editor.tab_widgets() == expected);
}

// DRAG AND DROP
void CredentialEditorTest::drag_requested_test() {
    ui::CredentialEditor editor;

    auto* handle = drag_handle(editor);
    QVERIFY(handle);

    QSignalSpy spy{&editor, &ui::CredentialEditor::drag_requested};

    QVERIFY(spy.isValid());

    const QPoint origin{2, 2};

    const QPoint destination{origin.x() + QApplication::startDragDistance() + 1, origin.y()};

    const auto send_mouse_event = [handle](QEvent::Type type, const QPoint& position, Qt::MouseButton button,
                                           Qt::MouseButtons buttons) {
        QMouseEvent event{type,   QPointF{position}, QPointF{handle->mapToGlobal(position)},
                          button, buttons,           Qt::NoModifier};

        QApplication::sendEvent(handle, &event);
    };

    // An ordinary click must not initiate dragging.
    send_mouse_event(QEvent::MouseButtonPress, origin, Qt::LeftButton, Qt::LeftButton);

    send_mouse_event(QEvent::MouseButtonRelease, origin, Qt::LeftButton, Qt::NoButton);

    QVERIFY(spy.isEmpty());

    // Moving without pressing the handle must not initiate dragging.
    send_mouse_event(QEvent::MouseMove, destination, Qt::NoButton, Qt::NoButton);

    QVERIFY(spy.isEmpty());

    // Press the handle and begin moving.
    send_mouse_event(QEvent::MouseButtonPress, origin, Qt::LeftButton, Qt::LeftButton);

    // Movement below the threshold must not initiate dragging.
    if (QApplication::startDragDistance() > 0) {
        send_mouse_event(QEvent::MouseMove, origin, Qt::NoButton, Qt::LeftButton);

        QVERIFY(spy.isEmpty());
    }

    // Crossing the threshold must request a drag.
    send_mouse_event(QEvent::MouseMove, destination, Qt::NoButton, Qt::LeftButton);

    QCOMPARE(spy.size(), 1);

    // Continuing the same movement must not request another drag.
    send_mouse_event(QEvent::MouseMove, destination + QPoint{10, 0}, Qt::NoButton, Qt::LeftButton);

    QCOMPARE(spy.size(), 1);

    send_mouse_event(QEvent::MouseButtonRelease, destination, Qt::LeftButton, Qt::NoButton);
}

QTEST_MAIN(CredentialEditorTest)

#include "credential_editor_test.moc"
