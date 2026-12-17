#include "AccountDialog.h"
#include "Credential.h"
#include "CredentialType.h"

#include <QAction>
#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QDialogButtonBox>
#include <QEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QtTest>

#include <memory>
#include <variant>

class AccountDialogTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // INITIAL STATE
    void initial_state_test();

    // ACCOUNT NAME
    void account_name_test();
    void account_name_trimmed_test();

    // CREDENTIAL ROW MANAGEMENT
    void credentials_initially_empty_test();
    void add_credential_row_test();
    void add_multiple_credential_rows_test();
    void remove_credential_row_test();

    // CREDENTIAL SCROLLING
    void add_credential_scrolls_to_bottom_test();
    void last_secret_qa_scrolls_to_bottom_test();
    void earlier_secret_qa_remains_visible_test();

    // CREDENTIAL RETRIEVAL
    void credentials_string_value_test();
    void credentials_secret_qa_test();
    void credentials_multiple_test();
    void credentials_preserve_whitespace_test();

    // CREDENTIAL INPUT CONFIGURATION
    void password_input_masked_test();
    void secret_qa_answer_field_visible_test();
    void credential_type_change_clears_input_test();

    // CREDENTIAL VISIBILITY
    void password_visibility_toggle_test();
    void secret_qa_answer_visibility_toggle_test();
    void visibility_action_hidden_for_email_test();
    void visibility_reset_when_type_changes_test();
    void visibility_toggle_preserves_value_test();

    // CONFIRMATION BUTTON
    void accept_button_always_enabled_test();

    // VALIDATION FEEDBACK
    void validation_errors_initially_hidden_test();

    void account_name_error_on_submission_test();
    void account_name_error_clears_when_corrected_test();

    void credential_error_on_submission_test();
    void credential_error_clears_when_corrected_test();
    void credential_error_clears_on_type_change_test();
    void credential_error_removed_with_row_test();

    void multiple_validation_errors_test();
    void new_credential_does_not_display_error_test();

    void secret_qa_question_error_test();
    void secret_qa_answer_error_test();

    // VALIDATION FOCUS
    void invalid_account_name_receives_focus_test();
    void first_invalid_credential_receives_focus_test();
    void invalid_secret_qa_answer_receives_focus_test();

    // DIALOG ACCEPTANCE
    void accept_valid_name_test();
    void accept_empty_name_test();
    void accept_whitespace_name_test();
    void accept_valid_credentials_test();
    void accept_invalid_credential_test();

    // BUTTON INTERACTIONS
    void confirmation_button_test();
    void cancel_button_test();

private:
    // Simulates adding a credential and retrieves the new row.
    QWidget* add_credential_row();

    // Selects a credential type within the specified row.
    bool select_credential_type(QWidget* row, core::CredentialType type);

    std::unique_ptr<ui::AccountDialog> dialog_;

    // Checks whether a widget is fully visible within a scroll area.
    bool is_fully_visible(const QScrollArea* scroll_area, const QWidget* widget) const;

    // Non-owning pointers to widgets managed by the dialog.
    QLineEdit* name_line_edit_ = nullptr;
    QPushButton* accept_button_ = nullptr;
    QPushButton* cancel_button_ = nullptr;
    QPushButton* add_credential_button_ = nullptr;
};

// TEST SETUP
void AccountDialogTest::init() {
    // Create a fresh dialog before each test.
    dialog_ = std::make_unique<ui::AccountDialog>();

    // Retrieve the account name input.
    name_line_edit_ = dialog_->findChild<QLineEdit*>("accountNameLineEdit");

    QVERIFY(name_line_edit_);

    // Retrieve the dialog's button box.
    const auto* button_box = dialog_->findChild<QDialogButtonBox*>("buttonBox");

    QVERIFY(button_box);

    // Retrieve the confirmation and cancellation buttons.
    accept_button_ = button_box->button(QDialogButtonBox::Ok);
    cancel_button_ = button_box->button(QDialogButtonBox::Cancel);

    QVERIFY(accept_button_);
    QVERIFY(cancel_button_);

    // Retrieve the button responsible for adding credential rows.
    add_credential_button_ = dialog_->findChild<QPushButton*>("addCredentialButton");

    QVERIFY(add_credential_button_);
}

void AccountDialogTest::cleanup() {
    // Clear non-owning pointers before destroying the dialog.
    name_line_edit_ = nullptr;
    accept_button_ = nullptr;
    cancel_button_ = nullptr;
    add_credential_button_ = nullptr;

    dialog_.reset();
}

// TEST HELPERS
QWidget* AccountDialogTest::add_credential_row() {
    // Record the number of credential rows before adding another.
    const auto previous_count = dialog_->findChildren<QComboBox*>("credentialTypeComboBox").size();

    // Simulate the user clicking the add credential button.
    add_credential_button_->click();

    // Retrieve the credential type selectors after the interaction.
    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    // Exactly one credential row should have been added.
    if (combo_boxes.size() != previous_count + 1) {
        return nullptr;
    }

    // The combo box's parent widget contains the credential row.
    return combo_boxes.back()->parentWidget();
}

bool AccountDialogTest::select_credential_type(QWidget* row, core::CredentialType type) {
    // Retrieve the credential type selector belonging to this row.
    auto* combo_box = row->findChild<QComboBox*>("credentialTypeComboBox");

    if (!combo_box) {
        return false;
    }

    // Find the item associated with the requested credential type.
    const int index = combo_box->findData(static_cast<int>(type));

    if (index == -1) {
        return false;
    }

    combo_box->setCurrentIndex(index);

    return true;
}

// bool AccountDialogTest::is_fully_visible(const QScrollArea* scroll_area, const QWidget* widget) const {
//
//     if (!widget->isVisible()) {
//         return false;
//     }
//
//     const auto* viewport = scroll_area->viewport();
//
//     // Translate the widget's geometry into viewport coordinates.
//     const QRect widget_rect{widget->mapTo(viewport, QPoint{0, 0}), widget->size()};
//
//     // The entire widget must fit within the visible viewport.
//     return viewport->rect().contains(widget_rect);
// }

bool AccountDialogTest::is_fully_visible(const QScrollArea* scroll_area, const QWidget* widget) const {

    if (!widget->isVisible()) {
        return false;
    }

    const auto* viewport = scroll_area->viewport();

    // Translate the widget's geometry into viewport coordinates.
    const QRect widget_rect{widget->mapTo(viewport, QPoint{0, 0}), widget->size()};

    // Allow minor platform-dependent geometry differences.
    constexpr int tolerance = 1;

    const QRect visible_rect = viewport->rect().adjusted(-tolerance, -tolerance, tolerance, tolerance);

    // The widget must be visible within the viewport.
    return visible_rect.contains(widget_rect);
}

// INITIAL STATE
void AccountDialogTest::initial_state_test() {
    // The dialog should initially contain no account information.
    QVERIFY(name_line_edit_->text().isEmpty());
    QVERIFY(dialog_->account_name().isEmpty());
    QVERIFY(dialog_->credentials().empty());

    // Confirmation should remain available so users can
    // request validation even when the input is incomplete.
    QVERIFY(accept_button_->isEnabled());

    // Cancellation and credential creation should remain available.
    QVERIFY(cancel_button_->isEnabled());
    QVERIFY(add_credential_button_->isEnabled());
}

// ACCOUNT NAME
void AccountDialogTest::account_name_test() {
    const QString name = "Gmail";

    name_line_edit_->setText(name);

    QCOMPARE(dialog_->account_name(), name);
}

void AccountDialogTest::account_name_trimmed_test() {
    name_line_edit_->setText("   Personal Gmail   ");

    // Leading and trailing whitespace should be removed,
    // while spaces within the account name should be preserved.
    QCOMPARE(dialog_->account_name(), QString{"Personal Gmail"});
}

// CREDENTIAL ROW MANAGEMENT
void AccountDialogTest::credentials_initially_empty_test() {
    // Credentials are optional and no rows should exist initially.
    QVERIFY(dialog_->credentials().empty());

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QVERIFY(combo_boxes.empty());
}

void AccountDialogTest::add_credential_row_test() {
    // Simulate adding a credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    // Verify that the row contains the required input widgets.
    QVERIFY(row->findChild<QComboBox*>("credentialTypeComboBox"));
    QVERIFY(row->findChild<QLineEdit*>("credentialValueLineEdit"));
    QVERIFY(row->findChild<QPushButton*>("removeCredentialButton"));

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 1);
}

void AccountDialogTest::add_multiple_credential_rows_test() {
    // Add three independent credential rows.
    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    auto* third = add_credential_row();
    QVERIFY(third);

    // Each credential must have its own container widget.
    QVERIFY(first != second);
    QVERIFY(first != third);
    QVERIFY(second != third);

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 3);
}

void AccountDialogTest::remove_credential_row_test() {
    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    // Configure the second credential so its contents can be verified.
    QVERIFY(select_credential_type(second, core::CredentialType::Email));

    auto* value_line_edit = second->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    // Retrieve the remove button belonging to the first row.
    auto* remove_button = first->findChild<QPushButton*>("removeCredentialButton");

    QVERIFY(remove_button);

    // Remove only the first credential.
    remove_button->click();

    // Process widgets scheduled for destruction using deleteLater().
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    const auto combo_boxes = dialog_->findChildren<QComboBox*>("credentialTypeComboBox");

    QCOMPARE(combo_boxes.size(), 1);

    // Verify that the remaining credential was not modified.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});
    QCOMPARE(credentials.front().type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(credentials.front().value));

    QCOMPARE(std::get<QString>(credentials.front().value), QString{"user@example.com"});
}

// CREDENTIAL SCROLLING
void AccountDialogTest::add_credential_scrolls_to_bottom_test() {
    dialog_->resize(640, 400);
    dialog_->show();

    auto* scroll_area = dialog_->findChild<QScrollArea*>("credentialsScrollArea");

    QVERIFY(scroll_area);

    auto* scroll_bar = scroll_area->verticalScrollBar();

    // Add enough credentials to exceed the viewport height.
    for (int i = 0; i < 12; ++i) {
        QVERIFY(add_credential_row());

        QCoreApplication::processEvents();
    }

    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > 0, 1000);

    QTRY_COMPARE_WITH_TIMEOUT(scroll_bar->value(), scroll_bar->maximum(), 1000);

    const int previous_maximum = scroll_bar->maximum();

    // Add another credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    auto* type_combo_box = row->findChild<QComboBox*>("credentialTypeComboBox");

    QVERIFY(type_combo_box);

    // Adding a credential must increase the scrollable area.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > previous_maximum, 1000);

    // Report geometry and scrolling information if verification fails.
    const auto diagnostics = [&]() {
        QString message;

        const auto* viewport = scroll_area->viewport();

        const QRect row_rect{row->mapTo(viewport, QPoint{0, 0}), row->size()};

        const QRect button_rect{add_credential_button_->mapTo(viewport, QPoint{0, 0}), add_credential_button_->size()};

        {
            QDebug debug(&message);

            debug << "\nScrollbar value:" << scroll_bar->value() << "\nScrollbar maximum:" << scroll_bar->maximum()
                  << "\nViewport:" << viewport->rect() << "\nCredential row:" << row_rect
                  << "\nAdd button:" << button_rect << "\nRow visible:" << is_fully_visible(scroll_area, row)
                  << "\nButton visible:" << is_fully_visible(scroll_area, add_credential_button_);
        }

        return message;
    };

    // The new credential and add button must both be visible
    // at the bottom of the scroll area.
    QTRY_VERIFY2_WITH_TIMEOUT(scroll_bar->value() == scroll_bar->maximum() && is_fully_visible(scroll_area, row) &&
                                  is_fully_visible(scroll_area, add_credential_button_),
                              qPrintable(diagnostics()), 1000);

    // Keyboard focus should move to the new credential type selector.
    QTRY_COMPARE_WITH_TIMEOUT(dialog_->focusWidget(), static_cast<QWidget*>(type_combo_box), 1000);
}

void AccountDialogTest::last_secret_qa_scrolls_to_bottom_test() {
    dialog_->resize(640, 400);
    dialog_->show();

    auto* scroll_area = dialog_->findChild<QScrollArea*>("credentialsScrollArea");

    QVERIFY(scroll_area);

    auto* scroll_bar = scroll_area->verticalScrollBar();

    QWidget* last_row = nullptr;

    // Add enough credentials to exceed the viewport height.
    for (int i = 0; i < 12; ++i) {
        last_row = add_credential_row();

        QVERIFY(last_row);

        // Allow pending layout and scrolling operations to complete.
        QCoreApplication::processEvents();
    }

    // Verify that the credentials require vertical scrolling.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > 0, 1000);

    // Confirm that the scroll area is initially at the bottom.
    QTRY_COMPARE_WITH_TIMEOUT(scroll_bar->value(), scroll_bar->maximum(), 1000);

    const int previous_maximum = scroll_bar->maximum();

    auto* answer_line_edit = last_row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_line_edit);

    // Ordinary credentials should not display an answer field.
    QVERIFY(answer_line_edit->isHidden());

    // Expand the final credential into a security question.
    QVERIFY(select_credential_type(last_row, core::CredentialType::SecretQA));

    // Expanding the credential must increase the scrollable area.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > previous_maximum, 1000);

    // The scroll area must move to its new bottom, keeping
    // the expanded credential, answer field and add button visible.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->value() == scroll_bar->maximum() && is_fully_visible(scroll_area, last_row) &&
                                 is_fully_visible(scroll_area, answer_line_edit) &&
                                 is_fully_visible(scroll_area, add_credential_button_),
                             1000);
}

void AccountDialogTest::earlier_secret_qa_remains_visible_test() {
    dialog_->resize(640, 400);
    dialog_->show();

    auto* scroll_area = dialog_->findChild<QScrollArea*>("credentialsScrollArea");

    QVERIFY(scroll_area);

    auto* scroll_bar = scroll_area->verticalScrollBar();

    QWidget* target_row = nullptr;

    // Create enough credentials to allow scrolling in both directions
    // from the target credential.
    for (int i = 0; i < 16; ++i) {
        auto* row = add_credential_row();

        QVERIFY(row);

        // Retain a credential near the middle of the list.
        if (i == 7) {
            target_row = row;
        }

        // Allow pending layout and scrolling operations to complete.
        QCoreApplication::processEvents();
    }

    QVERIFY(target_row);

    // Verify that the credentials require vertical scrolling.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > 0, 1000);

    QTRY_COMPARE_WITH_TIMEOUT(scroll_bar->value(), scroll_bar->maximum(), 1000);

    auto* type_combo_box = target_row->findChild<QComboBox*>("credentialTypeComboBox");

    auto* answer_line_edit = target_row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(type_combo_box);
    QVERIFY(answer_line_edit);
    QVERIFY(answer_line_edit->isHidden());

    // Simulate the user navigating to an earlier credential.
    type_combo_box->setFocus(Qt::TabFocusReason);

    QCoreApplication::processEvents();

    // Position the target credential at the bottom of the viewport
    // so expanding it requires additional scrolling.
    const int row_bottom = target_row->mapTo(scroll_area->viewport(), QPoint{0, 0}).y() + target_row->height();

    scroll_bar->setValue(scroll_bar->value() + row_bottom - scroll_area->viewport()->height());

    // The target credential must initially be visible without
    // the scroll area being at its maximum position.
    QVERIFY(is_fully_visible(scroll_area, target_row));
    QVERIFY(scroll_bar->value() < scroll_bar->maximum());

    const int previous_maximum = scroll_bar->maximum();

    // Expand the earlier credential into a security question.
    QVERIFY(select_credential_type(target_row, core::CredentialType::SecretQA));

    // Expanding the credential must increase the scrollable area.
    QTRY_VERIFY_WITH_TIMEOUT(scroll_bar->maximum() > previous_maximum, 1000);

    // The expanded credential and its answer must be visible
    // without jumping to the bottom of the credential list.
    QTRY_VERIFY_WITH_TIMEOUT(is_fully_visible(scroll_area, target_row) &&
                                 is_fully_visible(scroll_area, answer_line_edit) &&
                                 scroll_bar->value() < scroll_bar->maximum(),
                             1000);

    // Process any remaining deferred scrolling operations.
    QCoreApplication::processEvents();

    // Ensure that no subsequent scrolling operation hides the row.
    QVERIFY(is_fully_visible(scroll_area, target_row));
    QVERIFY(is_fully_visible(scroll_area, answer_line_edit));
    QVERIFY(scroll_bar->value() < scroll_bar->maximum());
}

// CREDENTIAL RETRIEVAL
void AccountDialogTest::credentials_string_value_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    // Retrieve the credential constructed from the dialog input.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    const auto& credential = credentials.front();

    QCOMPARE(credential.type, core::CredentialType::Email);

    QVERIFY(std::holds_alternative<QString>(credential.value));

    QCOMPARE(std::get<QString>(credential.value), QString{"user@example.com"});
}

void AccountDialogTest::credentials_secret_qa_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* question_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_line_edit);
    QVERIFY(answer_line_edit);

    question_line_edit->setText("What is your favourite colour?");
    answer_line_edit->setText("Blue");

    // Retrieve the structured security question credential.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    const auto& credential = credentials.front();

    QCOMPARE(credential.type, core::CredentialType::SecretQA);

    QVERIFY(std::holds_alternative<core::SecretQA>(credential.value));

    const auto& secret_qa = std::get<core::SecretQA>(credential.value);

    QCOMPARE(secret_qa.question, QString{"What is your favourite colour?"});

    QCOMPARE(secret_qa.answer, QString{"Blue"});
}

void AccountDialogTest::credentials_multiple_test() {
    // Create the email credential.
    auto* email_row = add_credential_row();

    QVERIFY(email_row);
    QVERIFY(select_credential_type(email_row, core::CredentialType::Email));

    auto* email_line_edit = email_row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(email_line_edit);

    email_line_edit->setText("user@example.com");

    // Create the password credential.
    auto* password_row = add_credential_row();

    QVERIFY(password_row);
    QVERIFY(select_credential_type(password_row, core::CredentialType::Password));

    auto* password_line_edit = password_row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(password_line_edit);

    password_line_edit->setText("examplePassword");

    // Verify that both credentials are retrieved in insertion order.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{2});

    QCOMPARE(credentials[0].type, core::CredentialType::Email);
    QCOMPARE(credentials[1].type, core::CredentialType::Password);

    QVERIFY(std::holds_alternative<QString>(credentials[0].value));
    QVERIFY(std::holds_alternative<QString>(credentials[1].value));

    QCOMPARE(std::get<QString>(credentials[0].value), QString{"user@example.com"});

    QCOMPARE(std::get<QString>(credentials[1].value), QString{"examplePassword"});
}

void AccountDialogTest::credentials_preserve_whitespace_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    const QString password = "  examplePassword  ";

    value_line_edit->setText(password);

    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    QVERIFY(std::holds_alternative<QString>(credentials.front().value));

    // Unlike account names, credential values must not be trimmed.
    QCOMPARE(std::get<QString>(credentials.front().value), password);
}

// CREDENTIAL INPUT CONFIGURATION
void AccountDialogTest::password_input_masked_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    // Passwords must not be displayed as ordinary text.
    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Password);
}

void AccountDialogTest::secret_qa_answer_field_visible_test() {
    auto* row = add_credential_row();

    QVERIFY(row);

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(answer_line_edit);

    // Ordinary credentials should not display an answer field.
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    QVERIFY(answer_line_edit->isHidden());

    // Security questions require a second input field.
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    QVERIFY(!answer_line_edit->isHidden());

    // Security question answers should be masked.
    QCOMPARE(answer_line_edit->echoMode(), QLineEdit::Password);

    // Changing back to an ordinary credential hides the answer.
    QVERIFY(select_credential_type(row, core::CredentialType::Username));

    QVERIFY(answer_line_edit->isHidden());
}

void AccountDialogTest::credential_type_change_clears_input_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("examplePassword");

    // Changing the type must not expose the previous password.
    QVERIFY(select_credential_type(row, core::CredentialType::Username));

    QVERIFY(value_line_edit->text().isEmpty());

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Normal);
}

// CREDENTIAL VISIBILITY
void AccountDialogTest::password_visibility_toggle_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* visibility_action = row->findChild<QAction*>("credentialVisibilityAction");

    QVERIFY(value_line_edit);
    QVERIFY(visibility_action);

    value_line_edit->setText("examplePassword");

    // Passwords must initially be masked.
    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Password);
    QVERIFY(visibility_action->isVisible());
    QVERIFY(!visibility_action->isChecked());

    // Reveal the password.
    visibility_action->trigger();

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Normal);
    QVERIFY(visibility_action->isChecked());

    // Mask the password again.
    visibility_action->trigger();

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Password);
    QVERIFY(!visibility_action->isChecked());
}

void AccountDialogTest::secret_qa_answer_visibility_toggle_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    auto* visibility_action = row->findChild<QAction*>("credentialAnswerVisibilityAction");

    QVERIFY(answer_line_edit);
    QVERIFY(visibility_action);

    answer_line_edit->setText("Blue");

    // The answer must initially be masked.
    QCOMPARE(answer_line_edit->echoMode(), QLineEdit::Password);
    QVERIFY(visibility_action->isVisible());
    QVERIFY(!visibility_action->isChecked());

    // Reveal the security answer.
    visibility_action->trigger();

    QCOMPARE(answer_line_edit->echoMode(), QLineEdit::Normal);
    QCOMPARE(answer_line_edit->text(), QString{"Blue"});

    // Mask the security answer again.
    visibility_action->trigger();

    QCOMPARE(answer_line_edit->echoMode(), QLineEdit::Password);
    QCOMPARE(answer_line_edit->text(), QString{"Blue"});
}

void AccountDialogTest::visibility_action_hidden_for_email_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* visibility_action = row->findChild<QAction*>("credentialVisibilityAction");

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(visibility_action);
    QVERIFY(value_line_edit);

    // Email addresses do not require a visibility action.
    QVERIFY(!visibility_action->isVisible());

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Normal);
}

void AccountDialogTest::visibility_reset_when_type_changes_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* visibility_action = row->findChild<QAction*>("credentialVisibilityAction");

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(visibility_action);
    QVERIFY(value_line_edit);

    // Reveal the original password.
    value_line_edit->setText("examplePassword");
    visibility_action->trigger();

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Normal);
    QVERIFY(visibility_action->isChecked());

    // Switch to a non-sensitive credential.
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    QVERIFY(!visibility_action->isVisible());
    QVERIFY(!visibility_action->isChecked());
    QVERIFY(value_line_edit->text().isEmpty());

    // Switch back to a password credential.
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    // The new password must be masked by default.
    QVERIFY(visibility_action->isVisible());
    QVERIFY(!visibility_action->isChecked());

    QCOMPARE(value_line_edit->echoMode(), QLineEdit::Password);
}

void AccountDialogTest::visibility_toggle_preserves_value_test() {
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    auto* visibility_action = row->findChild<QAction*>("credentialVisibilityAction");

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(visibility_action);
    QVERIFY(value_line_edit);

    const QString password = "  examplePassword  ";

    value_line_edit->setText(password);

    // Revealing the password must preserve its value.
    visibility_action->trigger();

    QCOMPARE(value_line_edit->text(), password);

    // Masking the password must also preserve its value.
    visibility_action->trigger();

    QCOMPARE(value_line_edit->text(), password);

    // Verify that the retrieved credential remains unchanged.
    const auto credentials = dialog_->credentials();

    QCOMPARE(credentials.size(), std::size_t{1});

    QVERIFY(std::holds_alternative<QString>(credentials.front().value));

    QCOMPARE(std::get<QString>(credentials.front().value), password);
}

// CONFIRMATION BUTTON
void AccountDialogTest::accept_button_always_enabled_test() {
    // Confirmation should remain available with an empty name.
    QVERIFY(accept_button_->isEnabled());

    // Enter a valid account name.
    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    // Whitespace-only names should not disable confirmation.
    name_line_edit_->setText("   ");

    QVERIFY(accept_button_->isEnabled());

    // Restore a valid account name.
    name_line_edit_->setText("Gmail");

    // Add an incomplete credential.
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(accept_button_->isEnabled());

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    // Complete the credential.
    value_line_edit->setText("user@example.com");

    QVERIFY(accept_button_->isEnabled());

    // Make the credential invalid again.
    value_line_edit->clear();

    QVERIFY(accept_button_->isEnabled());

    // Removing an invalid credential should not affect
    // whether confirmation is available.
    auto* remove_button = row->findChild<QPushButton*>("removeCredentialButton");

    QVERIFY(remove_button);

    remove_button->click();

    QVERIFY(dialog_->credentials().empty());
    QVERIFY(accept_button_->isEnabled());
}

// VALIDATION FEEDBACK
void AccountDialogTest::validation_errors_initially_hidden_test() {
    // Retrieve the account name validation label.
    auto* name_error = dialog_->findChild<QLabel*>("accountNameErrorLabel");

    QVERIFY(name_error);

    // An empty account name should not immediately display an error.
    QVERIFY(name_error->isHidden());
    QVERIFY(name_error->text().isEmpty());

    // Add an incomplete credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    auto* credential_error = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(credential_error);

    // Newly created credentials should not immediately display errors.
    QVERIFY(credential_error->isHidden());
    QVERIFY(credential_error->text().isEmpty());
}

void AccountDialogTest::account_name_error_on_submission_test() {
    dialog_->show();

    auto* error_label = dialog_->findChild<QLabel*>("accountNameErrorLabel");

    QVERIFY(error_label);
    QVERIFY(error_label->isHidden());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to submit without an account name.
    accept_button_->click();

    // Explain why the submission failed.
    QVERIFY(!error_label->isHidden());

    QCOMPARE(error_label->text(), QString{"Enter an account name."});

    // Invalid input must not close the dialog.
    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
}

void AccountDialogTest::account_name_error_clears_when_corrected_test() {
    auto* error_label = dialog_->findChild<QLabel*>("accountNameErrorLabel");

    QVERIFY(error_label);

    // Trigger validation with an empty account name.
    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    // Whitespace alone should not resolve the error.
    name_line_edit_->setText("   ");

    QVERIFY(!error_label->isHidden());

    // Correct the invalid account name.
    name_line_edit_->setText("Gmail");

    // Validation feedback should disappear immediately.
    QVERIFY(error_label->isHidden());
    QVERIFY(error_label->text().isEmpty());
}

void AccountDialogTest::credential_error_on_submission_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    // Add an incomplete email credential.
    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(error_label);
    QVERIFY(error_label->isHidden());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to submit the incomplete account.
    accept_button_->click();

    // Explain why the credential is invalid.
    QVERIFY(!error_label->isHidden());

    QCOMPARE(error_label->text(), QString{"Enter an email address or remove this credential."});

    // The invalid credential must prevent acceptance.
    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
}

void AccountDialogTest::credential_error_clears_when_corrected_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(value_line_edit);
    QVERIFY(error_label);

    // Trigger validation.
    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    // Whitespace alone should not resolve the error.
    value_line_edit->setText("   ");

    QVERIFY(!error_label->isHidden());

    // Complete the credential.
    value_line_edit->setText("user@example.com");

    // The error should disappear without another submission.
    QVERIFY(error_label->isHidden());
    QVERIFY(error_label->text().isEmpty());

    // A corrected account should now be accepted.
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    dialog_->accept();

    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::credential_error_clears_on_type_change_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(error_label);

    // Trigger an error for the incomplete email credential.
    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    // Change to a different credential type.
    QVERIFY(select_credential_type(row, core::CredentialType::Password));

    // Previous validation feedback should be cleared.
    QVERIFY(error_label->isHidden());
    QVERIFY(error_label->text().isEmpty());

    // The new credential must still be validated on submission.
    dialog_->accept();

    QVERIFY(!error_label->isHidden());
}

void AccountDialogTest::credential_error_removed_with_row_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    auto* remove_button = row->findChild<QPushButton*>("removeCredentialButton");

    QVERIFY(error_label);
    QVERIFY(remove_button);

    // Display the error for the incomplete credential.
    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    // Remove the invalid credential.
    remove_button->click();

    // Process widgets scheduled for destruction.
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    // Neither the credential nor its error label should remain.
    QVERIFY(dialog_->credentials().empty());

    QVERIFY(dialog_->findChildren<QLabel*>("credentialErrorLabel").empty());

    // Credentials are optional, so the account can now be accepted.
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    dialog_->accept();

    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::multiple_validation_errors_test() {
    // Leave the account name empty.

    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    auto* name_error = dialog_->findChild<QLabel*>("accountNameErrorLabel");

    auto* first_error = first->findChild<QLabel*>("credentialErrorLabel");

    auto* second_error = second->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(name_error);
    QVERIFY(first_error);
    QVERIFY(second_error);

    // Submit with multiple invalid inputs.
    dialog_->accept();

    // Every invalid input should receive validation feedback.
    QVERIFY(!name_error->isHidden());
    QVERIFY(!first_error->isHidden());
    QVERIFY(!second_error->isHidden());

    // Correct the account name.
    name_line_edit_->setText("Gmail");

    // Only the corrected error should disappear.
    QVERIFY(name_error->isHidden());
    QVERIFY(!first_error->isHidden());
    QVERIFY(!second_error->isHidden());
}

void AccountDialogTest::new_credential_does_not_display_error_test() {
    name_line_edit_->setText("Gmail");

    auto* first = add_credential_row();

    QVERIFY(first);

    auto* first_error = first->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(first_error);

    // Trigger validation for the existing credential.
    dialog_->accept();

    QVERIFY(!first_error->isHidden());

    // Add another credential after the failed submission.
    auto* second = add_credential_row();

    QVERIFY(second);

    auto* second_error = second->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(second_error);

    // Existing errors remain, but fresh input is not yet validated
    // visibly.
    QVERIFY(!first_error->isHidden());
    QVERIFY(second_error->isHidden());
    QVERIFY(second_error->text().isEmpty());
}

void AccountDialogTest::secret_qa_question_error_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(answer_line_edit);
    QVERIFY(error_label);

    // Supply an answer without a corresponding question.
    answer_line_edit->setText("Blue");

    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    QCOMPARE(error_label->text(), QString{"Enter a security question."});

    QVERIFY(dialog_->result() != QDialog::Accepted);
}

void AccountDialogTest::secret_qa_answer_error_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* question_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    auto* error_label = row->findChild<QLabel*>("credentialErrorLabel");

    QVERIFY(question_line_edit);
    QVERIFY(answer_line_edit);
    QVERIFY(error_label);

    // Supply a question without an answer.
    question_line_edit->setText("Favourite colour?");

    dialog_->accept();

    QVERIFY(!error_label->isHidden());

    QCOMPARE(error_label->text(), QString{"Enter an answer to the security question."});

    QVERIFY(dialog_->result() != QDialog::Accepted);

    // Complete the security question credential.
    answer_line_edit->setText("Blue");

    QVERIFY(error_label->isHidden());
    QVERIFY(error_label->text().isEmpty());
}

// VALIDATION FOCUS
void AccountDialogTest::invalid_account_name_receives_focus_test() {
    dialog_->show();

    // Move focus away from the account name.
    add_credential_button_->setFocus();

    // Submit without a valid account name.
    dialog_->accept();

    // Focus should return to the invalid input.
    QCOMPARE(dialog_->focusWidget(), static_cast<QWidget*>(name_line_edit_));
}

void AccountDialogTest::first_invalid_credential_receives_focus_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    auto* first = add_credential_row();
    QVERIFY(first);

    auto* second = add_credential_row();
    QVERIFY(second);

    auto* first_value = first->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(first_value);

    // Both credentials are incomplete.
    dialog_->accept();

    // Focus should move to the first invalid credential.
    QCOMPARE(dialog_->focusWidget(), static_cast<QWidget*>(first_value));
}

void AccountDialogTest::invalid_secret_qa_answer_receives_focus_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::SecretQA));

    auto* question_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    auto* answer_line_edit = row->findChild<QLineEdit*>("credentialAnswerLineEdit");

    QVERIFY(question_line_edit);
    QVERIFY(answer_line_edit);

    // Only the security answer is missing.
    question_line_edit->setText("Favourite colour?");

    dialog_->accept();

    // Focus should move directly to the missing answer.
    QCOMPARE(dialog_->focusWidget(), static_cast<QWidget*>(answer_line_edit));
}

// DIALOG ACCEPTANCE
void AccountDialogTest::accept_valid_name_test() {
    name_line_edit_->setText("Gmail");

    // An account should be accepted without any credentials.
    QVERIFY(dialog_->credentials().empty());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    dialog_->accept();

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::accept_empty_name_test() {
    dialog_->show();

    QVERIFY(dialog_->isVisible());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to accept the dialog without entering a name.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

void AccountDialogTest::accept_whitespace_name_test() {
    dialog_->show();

    name_line_edit_->setText("   ");

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Attempt to accept a whitespace-only account name.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

void AccountDialogTest::accept_valid_credentials_test() {
    name_line_edit_->setText("Gmail");

    auto* row = add_credential_row();

    QVERIFY(row);
    QVERIFY(select_credential_type(row, core::CredentialType::Email));

    auto* value_line_edit = row->findChild<QLineEdit*>("credentialValueLineEdit");

    QVERIFY(value_line_edit);

    value_line_edit->setText("user@example.com");

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Accept an account containing valid credentials.
    dialog_->accept();

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
}

void AccountDialogTest::accept_invalid_credential_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    // Add an incomplete credential.
    auto* row = add_credential_row();

    QVERIFY(row);

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Calling accept() directly must not bypass validation.
    dialog_->accept();

    QVERIFY(dialog_->isVisible());
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(dialog_->result() != QDialog::Accepted);
}

// BUTTON INTERACTIONS
void AccountDialogTest::confirmation_button_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    QVERIFY(accept_button_->isEnabled());

    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(accepted_spy.isValid());

    // Simulate the user clicking the confirmation button.
    QTest::mouseClick(accept_button_, Qt::LeftButton);

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Accepted));
    QCOMPARE(accepted_spy.count(), 1);
    QVERIFY(!dialog_->isVisible());
}

void AccountDialogTest::cancel_button_test() {
    dialog_->show();

    name_line_edit_->setText("Gmail");

    QSignalSpy rejected_spy{dialog_.get(), &QDialog::rejected};
    QSignalSpy accepted_spy{dialog_.get(), &QDialog::accepted};

    QVERIFY(rejected_spy.isValid());
    QVERIFY(accepted_spy.isValid());

    // Simulate the user cancelling account creation.
    QTest::mouseClick(cancel_button_, Qt::LeftButton);

    QCOMPARE(dialog_->result(), static_cast<int>(QDialog::Rejected));
    QCOMPARE(rejected_spy.count(), 1);
    QCOMPARE(accepted_spy.count(), 0);
    QVERIFY(!dialog_->isVisible());
}

QTEST_MAIN(AccountDialogTest)

#include "account_dialog_test.moc"
