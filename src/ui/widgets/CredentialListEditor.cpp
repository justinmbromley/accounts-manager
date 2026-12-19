#include "CredentialListEditor.h"

#include "CredentialEditor.h"
#include "ui_CredentialListEditor.h"

#include <QDrag>
#include <QDropEvent>
#include <QEvent>
#include <QKeySequence>
#include <QMimeData>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const QString CREDENTIAL_ROW_MIME_TYPE = QStringLiteral("application/x-accounts-manager-credential-row");

} // namespace

namespace ui {

// CONSTRUCTOR AND DESTRUCTOR
CredentialListEditor::CredentialListEditor(QWidget* parent) :
    QWidget(parent),
    ui_(std::make_unique<Ui::CredentialListEditor>()) {
    ui_->setupUi(this);

    // Allow credential rows to be dropped within the list.
    ui_->credentialsContainer->setAcceptDrops(true);
    ui_->credentialsContainer->installEventFilter(this);

    // Display the intended insertion position during dragging.
    drop_indicator_ = new QWidget(ui_->credentialsContainer);

    drop_indicator_->setAttribute(Qt::WA_TransparentForMouseEvents);

    drop_indicator_->setStyleSheet("background-color: palette(highlight);"
                                   "border-radius: 1px;");

    drop_indicator_->hide();

    // Make Enter activate the add button without accepting a dialog.
    auto* shortcut = new QShortcut(ui_->addCredentialButton);

    shortcut->setKeys({QKeySequence(Qt::Key_Return), QKeySequence(Qt::Key_Enter)});

    shortcut->setContext(Qt::WidgetShortcut);
    shortcut->setAutoRepeat(false);

    connect(shortcut, &QShortcut::activated, ui_->addCredentialButton, &QPushButton::click);

    connect(ui_->addCredentialButton, &QPushButton::clicked, this, &CredentialListEditor::add_row);
}

CredentialListEditor::~CredentialListEditor() = default;

// CREDENTIAL COLLECTION
void CredentialListEditor::set_credentials(const std::vector<core::Credential>& credentials) {

    clear();

    try {
        for (const auto& credential : credentials) {
            append_row(&credential);
        }
    } catch (...) {
        // Do not leave a partially populated credential list.
        clear();
        throw;
    }

    ui_->credentialsLayout->activate();
    ui_->credentialsScrollArea->verticalScrollBar()->setValue(0);
}

std::vector<core::Credential> CredentialListEditor::credentials() const {
    std::vector<core::Credential> credentials;
    credentials.reserve(rows_.size());

    for (const auto* row : rows_) {
        credentials.push_back(row->credential());
    }

    return credentials;
}

void CredentialListEditor::clear() {
    // Reset any active drag-and-drop state.
    dragged_row_.clear();
    drop_indicator_->hide();

    // Immediately destroy all active credential editors.
    while (!rows_.empty()) {
        auto* row = rows_.back();
        rows_.pop_back();

        ui_->credentialsLayout->removeWidget(row);
        delete row;
    }

    update_tab_order();

    ui_->credentialsScrollArea->verticalScrollBar()->setValue(0);
}

// CREDENTIAL ROW MANAGEMENT
void CredentialListEditor::add_row() { append_row(nullptr); }

void CredentialListEditor::append_row(const core::Credential* existing) {
    // Retain local ownership until the row has been populated.
    auto owner = std::make_unique<CredentialEditor>(ui_->credentialsContainer);

    auto* row = owner.get();

    if (existing) {
        row->set_credential(*existing);
    }

    // Connect row-level actions to collection management.
    connect(row, &CredentialEditor::remove_requested, this, [this, row]() { remove_row(row); });

    connect(row, &CredentialEditor::move_requested, this, [this, row](int offset) { move_row(row, offset); });

    connect(row, &CredentialEditor::drag_requested, this, [this, row]() { start_drag(row); });

    connect(row, &CredentialEditor::expanded, this, [this, row]() { scroll_to_row_later(row); });

    // Insert the new credential before the add button.
    const int index = ui_->credentialsLayout->indexOf(ui_->addCredentialButton);

    rows_.push_back(row);
    ui_->credentialsLayout->insertWidget(index, row);

    // Relinquish temporary ownership to Qt's parent-child system.
    static_cast<void>(owner.release());

    update_tab_order();

    row->show();

    // Loading existing credentials must not move focus or scroll.
    if (!existing) {
        ui_->credentialsLayout->activate();

        row->focus_type();
        scroll_to_row_later(row);
    }
}

void CredentialListEditor::remove_row(CredentialEditor* row) {
    const auto it = std::ranges::find(rows_, row);

    if (it == rows_.end()) {
        return;
    }

    // Cancel the active drag if its row has been removed.
    if (dragged_row_.data() == row) {
        dragged_row_.clear();
        drop_indicator_->hide();
    }

    const auto next = rows_.erase(it);

    ui_->credentialsLayout->removeWidget(row);

    // Prevent further interactions while awaiting destruction.
    row->hide();
    row->setEnabled(false);
    row->deleteLater();

    update_tab_order();

    // Move focus to the following credential or the add button.
    if (next != rows_.end()) {
        (*next)->focus_type();
    } else {
        ui_->addCredentialButton->setFocus(Qt::OtherFocusReason);
    }
}

// VALIDATION
QWidget* CredentialListEditor::validate() {
    QWidget* first_invalid = nullptr;

    // Validate every row, even after finding an invalid credential.
    for (auto* row : rows_) {
        auto* invalid = row->validate(true);

        if (!first_invalid && invalid) {
            first_invalid = invalid;
        }
    }

    return first_invalid;
}

// CREDENTIAL REORDERING
int CredentialListEditor::row_index(const CredentialEditor* row) const {
    const auto it = std::ranges::find(rows_, row);

    if (it == rows_.end()) {
        return -1;
    }

    return static_cast<int>(it - rows_.begin());
}

void CredentialListEditor::move_row(CredentialEditor* row, int offset) {
    const int source = row_index(row);

    if (source < 0) {
        return;
    }

    const int destination = source + offset;
    const int count = static_cast<int>(rows_.size());

    // Reject movements outside the credential list.
    if (destination < 0 || destination >= count || destination == source) {
        return;
    }

    // Reorder the underlying credential collection.
    auto begin = rows_.begin();

    if (source < destination) {
        std::rotate(begin + source, begin + source + 1, begin + destination + 1);
    } else {
        std::rotate(begin + destination, begin + source, begin + source + 1);
    }

    // Move the existing widget without reconstructing its inputs.
    ui_->credentialsLayout->removeWidget(row);
    ui_->credentialsLayout->insertWidget(destination, row);

    update_tab_order();

    ensure_visible(row);
}

// KEYBOARD NAVIGATION
void CredentialListEditor::set_tab_order_predecessor(QWidget* widget) {
    tab_order_predecessor_ = widget;

    update_tab_order();
}

void CredentialListEditor::update_tab_order() {
    QWidget* previous = tab_order_predecessor_.data();

    // Rebuild the complete keyboard navigation order.
    for (const auto* row : rows_) {
        for (auto* widget : row->tab_widgets()) {
            if (previous) {
                QWidget::setTabOrder(previous, widget);
            }

            previous = widget;
        }
    }

    if (previous) {
        QWidget::setTabOrder(previous, ui_->addCredentialButton);
    }
}

// SCROLLING
void CredentialListEditor::ensure_visible(QWidget* widget) {
    if (!widget) {
        return;
    }

    ui_->credentialsLayout->activate();
    ui_->credentialsScrollArea->ensureWidgetVisible(widget);
}

void CredentialListEditor::scroll_to_row_later(CredentialEditor* row) {
    // Wait until the row's updated geometry has been calculated.
    QTimer::singleShot(0, row, [this, row]() {
        if (row->isHidden() || row_index(row) < 0) {
            return;
        }

        ui_->credentialsLayout->activate();

        // Scroll to the bottom when the final credential expands.
        if (!rows_.empty() && rows_.back() == row) {
            auto* scroll_bar = ui_->credentialsScrollArea->verticalScrollBar();

            scroll_bar->setValue(scroll_bar->maximum());
        } else {
            ui_->credentialsScrollArea->ensureWidgetVisible(row);
        }
    });
}

// DRAG AND DROP
void CredentialListEditor::start_drag(CredentialEditor* row) {
    if (rows_.size() < 2 || row_index(row) < 0) {
        return;
    }

    dragged_row_ = row;

    auto* mime_data = new QMimeData;

    // Identify the operation without exposing credential values.
    mime_data->setData(CREDENTIAL_ROW_MIME_TYPE, QByteArray("reorder"));

    auto* drag = new QDrag(this);
    drag->setMimeData(mime_data);

    // Display only the drag handle.
    drag->setPixmap(row->drag_pixmap());

    const QPointer<CredentialListEditor> guard{this};

    // Execute the native drag-and-drop operation.
    drag->exec(Qt::MoveAction);

    // The editor may have been destroyed during the operation.
    if (!guard) {
        return;
    }

    dragged_row_.clear();
    drop_indicator_->hide();
}

int CredentialListEditor::insertion_index_at(int y) const {
    for (std::size_t i = 0; i < rows_.size(); ++i) {
        const auto geometry = rows_[i]->geometry();

        if (y < geometry.center().y()) {
            return static_cast<int>(i);
        }
    }

    // Insert after the final credential.
    return static_cast<int>(rows_.size());
}

void CredentialListEditor::show_drop_indicator(int index) {
    QWidget* next_widget = ui_->addCredentialButton;

    if (index < static_cast<int>(rows_.size())) {
        next_widget = rows_[index];
    }

    const int spacing = ui_->credentialsLayout->spacing();

    const int y = std::max(0, next_widget->geometry().top() - spacing / 2);

    drop_indicator_->setGeometry(0, y, ui_->credentialsContainer->width(), 3);

    drop_indicator_->raise();
    drop_indicator_->show();
}

bool CredentialListEditor::handle_drop_event(QEvent* event) {
    switch (event->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove:
    case QEvent::Drop: {
        auto* drop_event = static_cast<QDropEvent*>(event);

        // Only accept credential drags originating from this list.
        if (!dragged_row_ || drop_event->source() != this ||
            !drop_event->mimeData()->hasFormat(CREDENTIAL_ROW_MIME_TYPE)) {

            drop_event->ignore();
            drop_indicator_->hide();

            return true;
        }

        const int insertion_index = insertion_index_at(drop_event->position().toPoint().y());

        if (event->type() == QEvent::Drop) {
            const int source = row_index(dragged_row_.data());

            if (source < 0) {
                drop_event->ignore();
                drop_indicator_->hide();

                return true;
            }

            // Removing the original row shifts later positions.
            const int destination = insertion_index > source ? insertion_index - 1 : insertion_index;

            move_row(dragged_row_.data(), destination - source);

            drop_indicator_->hide();
        } else {
            show_drop_indicator(insertion_index);
        }

        drop_event->setDropAction(Qt::MoveAction);
        drop_event->accept();

        return true;
    }

    case QEvent::DragLeave:
        drop_indicator_->hide();
        event->accept();

        return true;

    default:
        return false;
    }
}

// EVENT FILTER
bool CredentialListEditor::eventFilter(QObject* watched, QEvent* event) {
    if (watched == ui_->credentialsContainer && handle_drop_event(event)) {

        return true;
    }

    return QWidget::eventFilter(watched, event);
}

} // namespace ui
