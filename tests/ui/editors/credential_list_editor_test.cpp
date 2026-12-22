#include "CredentialListEditor.h"

#include "Credential.h"
#include "CredentialEditor.h"
#include "CredentialType.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QWidget>
#include <QtTest>

#include <cstddef>
#include <vector>

namespace {

std::vector<core::Credential> sample_credentials() {
    using core::Credential;
    using core::CredentialType;

    return {Credential{CredentialType::Email, "user@example.com"},
            Credential{CredentialType::Password, "examplePassword"},
            Credential{CredentialType::SecretQA, core::SecretQA{"Favourite colour?", "Blue"}}};
}

QPushButton* add_button(const ui::CredentialListEditor& editor) {
    return editor.findChild<QPushButton*>("addCredentialButton");
}

QList<ui::CredentialEditor*> credential_rows(const ui::CredentialListEditor& editor) {

    return editor.findChildren<ui::CredentialEditor*>();
}

ui::CredentialEditor* find_row(const ui::CredentialListEditor& editor, const core::CredentialId& id) {

    for (auto* row : credential_rows(editor)) {
        if (row->credential().id == id) {
            return row;
        }
    }

    return nullptr;
}

} // namespace

class CredentialListEditorTest : public QObject {
    Q_OBJECT

private slots:
    // Credential collection.
    void initial_state_test();
    void set_credentials_test();
    void replace_credentials_test();
    void clear_credentials_test();

    // Row management.
    void add_credential_test();

    void remove_credential_test_data();
    void remove_credential_test();

    // Reordering.
    void move_credential_test();
    void invalid_movement_test();

    // Validation.
    void validate_credentials_test();

    // Keyboard interaction.
    void add_credential_keyboard_shortcut_test_data();
    void add_credential_keyboard_shortcut_test();

    // Drag and drop.
    void external_drag_rejected_test();
};

// CREDENTIAL COLLECTION
void CredentialListEditorTest::initial_state_test() {
    ui::CredentialListEditor editor;

    QVERIFY(editor.credentials().empty());
    QVERIFY(credential_rows(editor).isEmpty());

    const auto* button = add_button(editor);

    QVERIFY(button);
    QVERIFY(button->isEnabled());

    QVERIFY(editor.validate() == nullptr);
}

void CredentialListEditorTest::set_credentials_test() {
    ui::CredentialListEditor editor;

    const auto credentials = sample_credentials();

    editor.set_credentials(credentials);

    // Loading must preserve values, identities and ordering.
    QVERIFY(editor.credentials() == credentials);
    QCOMPARE(credential_rows(editor).size(), 3);
}

void CredentialListEditorTest::replace_credentials_test() {
    ui::CredentialListEditor editor;

    editor.set_credentials(sample_credentials());

    const std::vector<core::Credential> replacement{
        core::Credential{core::CredentialType::Username, "replacement_user"}};

    editor.set_credentials(replacement);

    QVERIFY(editor.credentials() == replacement);
    QCOMPARE(credential_rows(editor).size(), 1);
}

void CredentialListEditorTest::clear_credentials_test() {
    ui::CredentialListEditor editor;

    editor.set_credentials(sample_credentials());

    const auto rows = credential_rows(editor);

    QVERIFY(!rows.isEmpty());

    // Clearing should immediately destroy the credential inputs.
    const QPointer<ui::CredentialEditor> previous_row{rows.front()};

    editor.clear();

    QVERIFY(editor.credentials().empty());
    QVERIFY(credential_rows(editor).isEmpty());
    QVERIFY(previous_row.isNull());

    QVERIFY(editor.validate() == nullptr);

    // The collection must remain usable after clearing.
    const auto replacement = sample_credentials();

    editor.set_credentials(replacement);

    QVERIFY(editor.credentials() == replacement);
}

// CREDENTIAL ROW MANAGEMENT
void CredentialListEditorTest::add_credential_test() {
    ui::CredentialListEditor editor;

    const auto original = sample_credentials();

    editor.set_credentials(original);

    auto* button = add_button(editor);
    QVERIFY(button);

    button->click();

    const auto rows = credential_rows(editor);

    QCOMPARE(rows.size(), 4);

    // Existing credentials must not be replaced by adding a row.
    for (const auto& credential : original) {
        QVERIFY(find_row(editor, credential.id));
    }

    // Populate the new row through CredentialEditor's public API.
    const core::Credential added{core::CredentialType::Username, "new_user"};

    ui::CredentialEditor* added_row = nullptr;

    for (auto* row : rows) {
        bool existing = false;

        for (const auto& credential : original) {
            if (row->credential().id == credential.id) {
                existing = true;
                break;
            }
        }

        if (!existing) {
            added_row = row;
            break;
        }
    }

    QVERIFY(added_row);

    added_row->set_credential(added);

    auto expected = original;
    expected.push_back(added);

    QVERIFY(editor.credentials() == expected);
}

void CredentialListEditorTest::remove_credential_test_data() {
    QTest::addColumn<int>("index");

    QTest::newRow("first") << 0;
    QTest::newRow("middle") << 1;
    QTest::newRow("last") << 2;
}

void CredentialListEditorTest::remove_credential_test() {
    QFETCH(int, index);

    ui::CredentialListEditor editor;

    auto expected = sample_credentials();

    editor.set_credentials(expected);

    const auto removed_id = expected.at(index).id;

    auto* row = find_row(editor, removed_id);
    QVERIFY(row);

    const QPointer<ui::CredentialEditor> removed_row{row};

    // Row-level button interactions are tested by CredentialEditorTest.
    row->remove_requested();

    expected.erase(expected.begin() + index);

    // The credential must immediately leave the active collection.
    QVERIFY(editor.credentials() == expected);

    // Removed rows are destroyed through deleteLater().
    QTRY_VERIFY(removed_row.isNull());

    QCOMPARE(credential_rows(editor).size(), 2);
}

// CREDENTIAL REORDERING
void CredentialListEditorTest::move_credential_test() {
    ui::CredentialListEditor editor;

    const auto original = sample_credentials();

    editor.set_credentials(original);

    auto* first = find_row(editor, original.at(0).id);
    QVERIFY(first);

    // Move the first credential down.
    first->move_requested(1);

    const std::vector<core::Credential> expected{original.at(1), original.at(0), original.at(2)};

    QVERIFY(editor.credentials() == expected);

    // Reordering should not reconstruct the credential editor.
    QCOMPARE(find_row(editor, original.at(0).id), first);

    // Move the credential back up.
    first->move_requested(-1);

    QVERIFY(editor.credentials() == original);
}

void CredentialListEditorTest::invalid_movement_test() {
    ui::CredentialListEditor editor;

    const auto original = sample_credentials();

    editor.set_credentials(original);

    auto* first = find_row(editor, original.front().id);
    auto* last = find_row(editor, original.back().id);

    QVERIFY(first);
    QVERIFY(last);

    // Moving outside the collection must have no effect.
    first->move_requested(-1);

    QVERIFY(editor.credentials() == original);

    last->move_requested(1);

    QVERIFY(editor.credentials() == original);

    // A zero-offset movement must also have no effect.
    first->move_requested(0);

    QVERIFY(editor.credentials() == original);
}

// VALIDATION
void CredentialListEditorTest::validate_credentials_test() {
    ui::CredentialListEditor editor;

    editor.set_credentials(sample_credentials());

    QVERIFY(editor.validate() == nullptr);

    auto* button = add_button(editor);
    QVERIFY(button);

    // A newly added, incomplete credential should be invalid.
    button->click();

    auto* first_invalid = editor.validate();

    QVERIFY(first_invalid);
    QVERIFY(editor.isAncestorOf(first_invalid));

    // Adding another invalid credential must not change which
    // invalid input should receive focus first.
    button->click();

    QCOMPARE(editor.validate(), first_invalid);

    // Removing incomplete credentials restores validity.
    editor.set_credentials(sample_credentials());

    QVERIFY(editor.validate() == nullptr);
}

// KEYBOARD INTERACTION
void CredentialListEditorTest::add_credential_keyboard_shortcut_test_data() {
    QTest::addColumn<int>("key");

    QTest::newRow("return") << static_cast<int>(Qt::Key_Return);

    QTest::newRow("enter") << static_cast<int>(Qt::Key_Enter);
}

void CredentialListEditorTest::add_credential_keyboard_shortcut_test() {
    QFETCH(int, key);

    ui::CredentialListEditor editor;

    auto* button = add_button(editor);
    QVERIFY(button);

    editor.show();
    editor.activateWindow();

    QVERIFY(QTest::qWaitForWindowActive(&editor));

    button->setFocus();

    QTRY_VERIFY(button->hasFocus());

    QTest::keyClick(button, static_cast<Qt::Key>(key));

    QTRY_COMPARE(credential_rows(editor).size(), 1);
}

// DRAG AND DROP
void CredentialListEditorTest::external_drag_rejected_test() {
    ui::CredentialListEditor editor;

    const auto original = sample_credentials();

    editor.set_credentials(original);

    auto* container = editor.findChild<QWidget*>("credentialsContainer");

    QVERIFY(container);

    QMimeData mime_data;

    // Even a matching MIME type must not permit an external drag.
    mime_data.setData(QStringLiteral("application/x-accounts-manager-credential-row"), QByteArray{"reorder"});

    QDragEnterEvent event{QPoint{0, 0}, Qt::MoveAction, &mime_data, Qt::LeftButton, Qt::NoModifier};

    QApplication::sendEvent(container, &event);

    QVERIFY(!event.isAccepted());
    QVERIFY(editor.credentials() == original);
}

QTEST_MAIN(CredentialListEditorTest)

#include "credential_list_editor_test.moc"
