#include "Credential.h"
#include "CredentialType.h"
#include "CredentialWidget.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QLabel>
#include <QLineEdit>
#include <QSignalSpy>
#include <QToolButton>
#include <QtTest>

class CredentialWidgetTest : public QObject {
    Q_OBJECT

private slots:
    // Ordinary credential display
    void displays_string_credential_test();
    void credential_field_is_read_only_test();

    // Sensitive credential masking
    void password_is_masked_test();
    void pin_is_masked_test();
    void recovery_phrase_is_masked_test();

    // Security question and answer
    void displays_secret_qa_test();
    void secret_qa_answer_is_masked_test();

    // Invalid credentials
    void invalid_credential_test();

    // Credential visibility
    void sensitive_credential_has_visibility_action_test();
    void non_sensitive_credential_has_no_visibility_action_test();
    void visibility_toggle_reveals_credential_test();
    void visibility_toggle_hides_credential_test();

    // Clipboard functionality
    void copy_visible_credential_test();
    void copy_masked_credential_test();

    // Security question and answer controls
    void secret_qa_visibility_test();
    void secret_qa_copy_question_test();
    void secret_qa_copy_answer_test();

    // Account-wide credential visibility
    void set_secrets_visible_test();
    void non_sensitive_visibility_unchanged_test();

    // Keyboard navigation
    void string_credential_tab_widgets_test();
    void secret_qa_tab_widgets_test();
};

// ORDINARY CREDENTIAL DISPLAY
void CredentialWidgetTest::displays_string_credential_test() {
    // Create an ordinary credential.
    const core::Credential credential{core::CredentialType::Email, QString{"user@example.com"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the field displaying the credential value.
    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify that the correct value is displayed without masking.
    QCOMPARE(field->text(), QString{"user@example.com"});
    QCOMPARE(field->echoMode(), QLineEdit::Normal);
}

void CredentialWidgetTest::credential_field_is_read_only_test() {
    const core::Credential credential{core::CredentialType::Username, QString{"github_user"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Credential values cannot be edited through the details panel.
    QVERIFY(field->isReadOnly());
}

// SENSITIVE CREDENTIAL MASKING
void CredentialWidgetTest::password_is_masked_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify that the field contains the correct password.
    QCOMPARE(field->text(), QString{"examplePassword"});

    // Passwords should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    // Verify that the displayed text does not expose the password.
    QVERIFY(field->displayText() != field->text());
}

void CredentialWidgetTest::pin_is_masked_test() {
    const core::Credential credential{core::CredentialType::Pin, QString{"1234"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify the underlying PIN value.
    QCOMPARE(field->text(), QString{"1234"});

    // PINs should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
}

void CredentialWidgetTest::recovery_phrase_is_masked_test() {
    const core::Credential credential{core::CredentialType::RecoveryPhrase, QString{"example recovery phrase"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Verify the underlying recovery phrase.
    QCOMPARE(field->text(), QString{"example recovery phrase"});

    // Recovery phrases should be read-only and masked by default.
    QVERIFY(field->isReadOnly());
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
}

// SECURITY QUESTION AND ANSWER
void CredentialWidgetTest::displays_secret_qa_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the separate question and answer fields.
    const auto* question_field = widget.findChild<QLineEdit*>("credentialQuestionLineEdit");

    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_field);
    QVERIFY(answer_field);

    // Verify that both components of the credential are displayed.
    QCOMPARE(question_field->text(), QString{"Favourite colour?"});
    QCOMPARE(answer_field->text(), QString{"Blue"});

    // Neither field should allow editing.
    QVERIFY(question_field->isReadOnly());
    QVERIFY(answer_field->isReadOnly());

    // The question itself should remain visible.
    QCOMPARE(question_field->echoMode(), QLineEdit::Normal);

    // Both fields should belong to the same security Q&A group.
    const auto* group = widget.findChild<QWidget*>("secretQAGroup");

    QVERIFY(group);

    QVERIFY(group->isAncestorOf(question_field));
    QVERIFY(group->isAncestorOf(answer_field));
}

void CredentialWidgetTest::secret_qa_answer_is_masked_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the security answer field.
    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_field);

    // Verify the underlying answer.
    QCOMPARE(answer_field->text(), QString{"Blue"});

    // Security answers should be masked by default.
    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);

    QVERIFY(answer_field->displayText() != answer_field->text());
}

// INVALID CREDENTIALS
void CredentialWidgetTest::invalid_credential_test() {
    // Supply a value that does not match the credential type.
    const core::Credential credential{core::CredentialType::SecretQA, "invalid credential value"};

    ui::CredentialWidget widget{credential};

    // Invalid credentials should not produce credential fields.
    QVERIFY(widget.findChildren<QLineEdit*>().isEmpty());

    // Retrieve the invalid credential message.
    const auto* label = widget.findChild<QLabel*>("invalidCredentialLabel");

    QVERIFY(label);

    // Verify that an appropriate fallback message is displayed.
    QCOMPARE(label->text(), QString{"Invalid credential"});

    QVERIFY(widget.tab_widgets().empty());
    QVERIFY(!widget.has_secrets());
    QVERIFY(!widget.has_visible_secrets());
}

// CREDENTIAL VISIBILITY
void CredentialWidgetTest::sensitive_credential_has_visibility_action_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the sensitive credential field.
    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Retrieve the visibility action belonging to the field.
    auto* action = field->findChild<QAction*>("credentialVisibilityAction");

    QVERIFY(action);

    // Verify that the action is attached to the credential field.
    QVERIFY(field->actions().contains(action));

    // Sensitive credentials must provide an enabled visibility action.
    QVERIFY(action->isEnabled());
    QVERIFY(action->isVisible());

    // The action should represent a toggleable visibility state.
    QVERIFY(action->isCheckable());

    // Sensitive credentials should not initially be revealed.
    QVERIFY(!action->isChecked());
}

void CredentialWidgetTest::non_sensitive_credential_has_no_visibility_action_test() {
    const core::Credential credential{core::CredentialType::Email, QString{"user@example.com"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the ordinary credential field.
    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    // Retrieve the visibility action, if one exists.
    const auto* action = field->findChild<QAction*>("credentialVisibilityAction");

    // Non-sensitive credentials should not expose a visibility action.
    QVERIFY(!action || !action->isVisible());
}

void CredentialWidgetTest::visibility_toggle_reveals_credential_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    auto* action = field->findChild<QAction*>("credentialVisibilityAction");

    QVERIFY(action);

    // Verify that the password is initially masked.
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    // Activate the visibility action.
    action->trigger();

    // Verify that the underlying password is now displayed.
    QCOMPARE(field->echoMode(), QLineEdit::Normal);
    QCOMPARE(field->displayText(), QString{"examplePassword"});

    // The action should reflect the revealed state.
    QVERIFY(action->isChecked());

    // Revealing a credential must not make it editable.
    QVERIFY(field->isReadOnly());
}

void CredentialWidgetTest::visibility_toggle_hides_credential_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    auto* action = field->findChild<QAction*>("credentialVisibilityAction");

    QVERIFY(action);

    // Reveal the password.
    action->trigger();

    QCOMPARE(field->echoMode(), QLineEdit::Normal);

    // Hide the password again.
    action->trigger();

    // Verify that masking has been restored.
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
    QVERIFY(!action->isChecked());

    // The underlying credential must remain unchanged.
    QCOMPARE(field->text(), QString{"examplePassword"});
}

// CLIPBOARD FUNCTIONALITY

void CredentialWidgetTest::copy_visible_credential_test() {
    const core::Credential credential{core::CredentialType::Email, QString{"user@example.com"}};

    ui::CredentialWidget widget{credential};

    auto* copy_button = widget.findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(copy_button);
    QVERIFY(copy_button->isEnabled());
    QVERIFY(!copy_button->isHidden());

    // Retrieve the application clipboard.
    auto* clipboard = QApplication::clipboard();

    // Set an unrelated value to ensure the clipboard actually changes.
    clipboard->setText("previous clipboard contents");

    // Copy the credential.
    copy_button->click();

    // Verify that the correct credential value was copied.
    QCOMPARE(clipboard->text(), QString{"user@example.com"});
}

void CredentialWidgetTest::copy_masked_credential_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    auto* copy_button = widget.findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(field);
    QVERIFY(copy_button);

    // Verify that the password is initially masked.
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    auto* clipboard = QApplication::clipboard();

    clipboard->setText("previous clipboard contents");

    // Copy the password without revealing it.
    copy_button->click();

    // Verify that the underlying password was copied.
    QCOMPARE(clipboard->text(), QString{"examplePassword"});

    // Ensure copying the password does not reveal it.
    QCOMPARE(field->echoMode(), QLineEdit::Password);

    QVERIFY(field->displayText() != field->text());
}

// SECURITY QUESTION AND ANSWER CONTROLS
void CredentialWidgetTest::secret_qa_visibility_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    // Retrieve the question and answer fields.
    const auto* question_field = widget.findChild<QLineEdit*>("credentialQuestionLineEdit");

    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_field);
    QVERIFY(answer_field);

    // Retrieve the visibility action associated with each field.
    const auto* question_action = question_field->findChild<QAction*>("credentialVisibilityAction");

    auto* answer_action = answer_field->findChild<QAction*>("credentialVisibilityAction");

    // The question should not expose a visibility action.
    QVERIFY(!question_action || !question_action->isVisible());

    // The sensitive answer must provide a visibility action.
    QVERIFY(answer_action);
    QVERIFY(answer_action->isEnabled());
    QVERIFY(answer_action->isVisible());

    // Verify that the action belongs to the answer field.
    QVERIFY(answer_field->actions().contains(answer_action));

    // Verify the initial visibility of both fields.
    QCOMPARE(question_field->echoMode(), QLineEdit::Normal);
    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);

    // Reveal the answer.
    answer_action->trigger();

    QCOMPARE(answer_field->echoMode(), QLineEdit::Normal);
    QCOMPARE(answer_field->displayText(), QString{"Blue"});

    // The question should remain unaffected.
    QCOMPARE(question_field->echoMode(), QLineEdit::Normal);
    QCOMPARE(question_field->text(), QString{"Favourite colour?"});

    // Hide the answer again.
    answer_action->trigger();

    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);
    QCOMPARE(question_field->echoMode(), QLineEdit::Normal);
}

void CredentialWidgetTest::secret_qa_copy_question_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    const auto* question_field = widget.findChild<QLineEdit*>("credentialQuestionLineEdit");

    QVERIFY(question_field);

    // Retrieve the copy button belonging specifically to the question.
    auto* copy_button = question_field->parentWidget()->findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(copy_button);

    auto* clipboard = QApplication::clipboard();

    clipboard->setText("previous clipboard contents");

    // Copy the security question.
    copy_button->click();

    QCOMPARE(clipboard->text(), QString{"Favourite colour?"});
}

void CredentialWidgetTest::secret_qa_copy_answer_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    const auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_field);

    // Retrieve the copy button belonging specifically to the answer.
    auto* copy_button = answer_field->parentWidget()->findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(copy_button);

    // Verify that the answer is initially masked.
    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);

    auto* clipboard = QApplication::clipboard();

    clipboard->setText("previous clipboard contents");

    // Copy the underlying answer without revealing it.
    copy_button->click();

    QCOMPARE(clipboard->text(), QString{"Blue"});

    // Copying should not affect answer visibility.
    QCOMPARE(answer_field->echoMode(), QLineEdit::Password);
}

void CredentialWidgetTest::set_secrets_visible_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    QSignalSpy spy(&widget, &ui::CredentialWidget::visibility_changed);

    QVERIFY(spy.isValid());

    // Sensitive credentials should initially be masked.
    QVERIFY(widget.has_secrets());
    QVERIFY(!widget.has_visible_secrets());

    QCOMPARE(field->echoMode(), QLineEdit::Password);

    // Reveal the sensitive credential programmatically.
    widget.set_secrets_visible(true);

    QVERIFY(widget.has_visible_secrets());
    QCOMPARE(field->echoMode(), QLineEdit::Normal);
    QCOMPARE(field->displayText(), QString{"examplePassword"});
    QCOMPARE(spy.count(), 1);

    // Setting the same visibility should not emit another signal.
    widget.set_secrets_visible(true);

    QCOMPARE(spy.count(), 1);

    // Restore masking.
    widget.set_secrets_visible(false);

    QVERIFY(!widget.has_visible_secrets());
    QCOMPARE(field->echoMode(), QLineEdit::Password);
    QCOMPARE(spy.count(), 2);

    // The underlying credential must remain unchanged.
    QCOMPARE(field->text(), QString{"examplePassword"});
    QVERIFY(field->isReadOnly());
}

void CredentialWidgetTest::non_sensitive_visibility_unchanged_test() {
    const core::Credential credential{core::CredentialType::Email, QString{"user@example.com"}};

    ui::CredentialWidget widget{credential};

    const auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(field);

    QSignalSpy spy(&widget, &ui::CredentialWidget::visibility_changed);

    QVERIFY(spy.isValid());

    // Ordinary credentials do not contain sensitive values.
    QVERIFY(!widget.has_secrets());
    QVERIFY(!widget.has_visible_secrets());

    // Visibility requests should have no effect.
    widget.set_secrets_visible(true);
    widget.set_secrets_visible(false);

    QCOMPARE(field->echoMode(), QLineEdit::Normal);
    QCOMPARE(field->displayText(), QString{"user@example.com"});

    QVERIFY(!widget.has_visible_secrets());

    // No visibility changes should have been reported.
    QCOMPARE(spy.count(), 0);
}

void CredentialWidgetTest::string_credential_tab_widgets_test() {
    const core::Credential credential{core::CredentialType::Password, QString{"examplePassword"}};

    ui::CredentialWidget widget{credential};

    auto* field = widget.findChild<QLineEdit*>("credentialValueLineEdit");

    auto* copy_button = widget.findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(field);
    QVERIFY(copy_button);

    const std::vector<QWidget*> expected{field, copy_button};

    // Verify the intended keyboard navigation order.
    QCOMPARE(widget.tab_widgets(), expected);

    // Both controls must support keyboard focus.
    QCOMPARE(field->focusPolicy(), Qt::StrongFocus);
    QCOMPARE(copy_button->focusPolicy(), Qt::StrongFocus);
}

void CredentialWidgetTest::secret_qa_tab_widgets_test() {
    const core::Credential credential{core::CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}};

    ui::CredentialWidget widget{credential};

    auto* question_field = widget.findChild<QLineEdit*>("credentialQuestionLineEdit");

    auto* answer_field = widget.findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_field);
    QVERIFY(answer_field);

    auto* question_copy_button = question_field->parentWidget()->findChild<QToolButton*>("credentialCopyButton");

    auto* answer_copy_button = answer_field->parentWidget()->findChild<QToolButton*>("credentialCopyButton");

    QVERIFY(question_copy_button);
    QVERIFY(answer_copy_button);

    // Verify that the related fields are navigated in order.
    std::vector<QWidget*> expected{question_field, question_copy_button, answer_field, answer_copy_button};

    QCOMPARE(widget.tab_widgets(), expected);

    for (const auto* tab_widget : widget.tab_widgets()) {
        QCOMPARE(tab_widget->focusPolicy(), Qt::StrongFocus);
    }
}

QTEST_MAIN(CredentialWidgetTest)

#include "credential_widget_test.moc"
