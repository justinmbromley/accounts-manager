#include "SecretEdit.h"

#include <QAction>
#include <QLineEdit>
#include <QSignalSpy>
#include <QtTest>

class SecretEditTest : public QObject {
    Q_OBJECT

private slots:
    void initial_state_test();
    void reveal_and_hide_test();
    void non_secret_mode_test();
    void secret_mode_resets_visibility_test();
    void visibility_changed_signal_test();
    void visibility_action_test();
    void visibility_shortcut_test();
};

// INITIAL STATE
void SecretEditTest::initial_state_test() {
    ui::SecretEdit edit;

    QVERIFY(edit.is_secret());
    QVERIFY(!edit.is_revealed());

    QCOMPARE(edit.echoMode(), QLineEdit::Password);
}

// VISIBILITY
void SecretEditTest::reveal_and_hide_test() {
    ui::SecretEdit edit;

    const QString password = "examplePassword";
    edit.setText(password);

    edit.set_revealed(true);

    QVERIFY(edit.is_revealed());
    QCOMPARE(edit.echoMode(), QLineEdit::Normal);
    QCOMPARE(edit.text(), password);

    edit.hide_secret();

    QVERIFY(!edit.is_revealed());
    QCOMPARE(edit.echoMode(), QLineEdit::Password);
    QCOMPARE(edit.text(), password);
}

// SECRET MODE
void SecretEditTest::non_secret_mode_test() {
    ui::SecretEdit edit;

    auto* action = edit.findChild<QAction*>("visibilityAction");
    QVERIFY(action);

    edit.set_secret_mode(false);

    QVERIFY(!edit.is_secret());
    QVERIFY(!edit.is_revealed());

    QCOMPARE(edit.echoMode(), QLineEdit::Normal);

    QVERIFY(!action->isVisible());
    QVERIFY(!action->isEnabled());

    // Ordinary inputs must not enter a revealed state.
    edit.set_revealed(true);

    QVERIFY(!edit.is_revealed());
    QCOMPARE(edit.echoMode(), QLineEdit::Normal);
}

void SecretEditTest::secret_mode_resets_visibility_test() {
    ui::SecretEdit edit;

    auto* action = edit.findChild<QAction*>("visibilityAction");
    QVERIFY(action);

    edit.set_revealed(true);
    QVERIFY(edit.is_revealed());

    edit.set_secret_mode(false);

    QVERIFY(!edit.is_revealed());
    QCOMPARE(edit.echoMode(), QLineEdit::Normal);

    edit.set_secret_mode(true);

    QVERIFY(edit.is_secret());
    QVERIFY(!edit.is_revealed());

    QCOMPARE(edit.echoMode(), QLineEdit::Password);

    QVERIFY(action->isVisible());
    QVERIFY(action->isEnabled());
    QVERIFY(!action->isChecked());
}

// SIGNALS
void SecretEditTest::visibility_changed_signal_test() {
    ui::SecretEdit edit;

    QSignalSpy spy{&edit, &ui::SecretEdit::visibility_changed};
    QVERIFY(spy.isValid());

    edit.set_revealed(true);

    QCOMPARE(spy.size(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), true);

    // Reapplying the current state must not emit another signal.
    edit.set_revealed(true);

    QVERIFY(spy.isEmpty());

    edit.hide_secret();

    QCOMPARE(spy.size(), 1);
    QCOMPARE(spy.takeFirst().at(0).toBool(), false);

    edit.hide_secret();

    QVERIFY(spy.isEmpty());

    // Ordinary inputs cannot emit a successful reveal.
    edit.set_secret_mode(false);
    edit.set_revealed(true);

    QVERIFY(spy.isEmpty());
}

// VISIBILITY ACTION
void SecretEditTest::visibility_action_test() {
    ui::SecretEdit edit;

    auto* action = edit.findChild<QAction*>("visibilityAction");
    QVERIFY(action);

    QVERIFY(action->isEnabled());
    QVERIFY(!action->isChecked());

    action->trigger();

    QVERIFY(edit.is_revealed());
    QVERIFY(action->isChecked());
    QCOMPARE(edit.echoMode(), QLineEdit::Normal);

    action->trigger();

    QVERIFY(!edit.is_revealed());
    QVERIFY(!action->isChecked());
    QCOMPARE(edit.echoMode(), QLineEdit::Password);

    // Programmatic visibility changes must synchronise the action.
    edit.set_revealed(true);

    QVERIFY(action->isChecked());

    edit.hide_secret();

    QVERIFY(!action->isChecked());
}

// KEYBOARD INTERACTION
void SecretEditTest::visibility_shortcut_test() {
    ui::SecretEdit edit;

    edit.show();
    edit.activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(&edit));

    edit.setFocus();

    QTRY_VERIFY(edit.hasFocus());

    const auto modifiers = Qt::ControlModifier | Qt::ShiftModifier;

    QTest::keyClick(&edit, Qt::Key_V, modifiers);

    QTRY_VERIFY(edit.is_revealed());

    QTest::keyClick(&edit, Qt::Key_V, modifiers);

    QTRY_VERIFY(!edit.is_revealed());

    // The shortcut must not reveal an ordinary input.
    edit.set_secret_mode(false);

    QTest::keyClick(&edit, Qt::Key_V, modifiers);

    QVERIFY(!edit.is_revealed());
    QCOMPARE(edit.echoMode(), QLineEdit::Normal);
}

QTEST_MAIN(SecretEditTest)

#include "secret_edit_test.moc"
