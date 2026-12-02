#include "SqliteAccountRepository.h"
#include "CredentialType.h"
#include "ids/EntityIds.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>

#include <stdexcept>
#include <utility>

#include <QJsonDocument>
#include <QJsonObject>
#include <variant>

namespace data {

/**
 * @brief Serialises a credential value for storage in SQLite.
 *
 * String values are returned unchanged, while security questions
 * and answers are serialised as compact JSON.
 *
 * @param value The credential value to serialise.
 * @return The serialised credential as a QString.
 */
QString serialise_credential_value(const core::CredentialValue& value) {
    // Checks whether the variant is a QString
    if (std::holds_alternative<QString>(value)) {
        return std::get<QString>(value);
    }

    // Convert the Question and Answer to a string
    const auto& qa = std::get<core::SecretQA>(value);

    QJsonObject object{{"question", qa.question}, {"answer", qa.answer}};

    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

/**
 * @brief Deserialises a credential value retrieved from SQLite.
 *
 * Ordinary string values are returned unchanged, while JSON-formatted
 * security questions and answers are reconstructed as SecretQA objects.
 *
 * @param type The credential type.
 * @param value The serialised credential value.
 * @return The deserialised credential value.
 * @throws std::runtime_error If the security question JSON is invalid.
 */
core::CredentialValue deserialise_credential_value(core::CredentialType type, const QString& value) {

    // Ordinary credentials are stored as plain strings.
    if (type != core::CredentialType::SecretQA) {
        return value;
    }

    // Parse the JSON string.
    QJsonDocument document = QJsonDocument::fromJson(value.toUtf8());

    if (!document.isObject()) {
        throw std::runtime_error("Invalid SecretQA JSON");
    }

    QJsonObject object = document.object();

    // Validate the question and answer fields.
    if (!object.value("question").isString() || !object.value("answer").isString()) {
        throw std::runtime_error("Invalid SecretQA fields");
    }

    // Reconstruct the security question and answer.
    return core::SecretQA{object.value("question").toString(), object.value("answer").toString()};
}

SqliteAccountRepository::SqliteAccountRepository(QSqlDatabase db) :
    db_(std::move(db)) {}

std::expected<void, core::CreateAccountError> SqliteAccountRepository::add(const core::Account& account) {
    // Ensure account and credential insertion is atomic
    if (!db_.transaction()) {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }

    try {
        QSqlQuery query(db_);

        // Insert account
        if (!query.prepare(R"(
            INSERT INTO accounts (
                id,
                name,
                created_at,
                updated_at
            )
            VALUES (
                :id,
                :name,
                :created_at,
                :updated_at
            )
            ON CONFLICT(id) DO NOTHING
        )")) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        query.bindValue(":id", account.id().value.toString());
        query.bindValue(":name", account.name());
        query.bindValue(":created_at", account.created_at().toString(Qt::ISODateWithMs));
        query.bindValue(":updated_at", account.updated_at().toString(Qt::ISODateWithMs));

        if (!query.exec()) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // No account was inserted because the ID already exists.
        if (query.numRowsAffected() == 0) {
            if (!db_.rollback()) {
                throw std::runtime_error(db_.lastError().text().toStdString());
            }

            return std::unexpected(core::CreateAccountError::AlreadyExists);
        }

        // Prepare credential insertion.
        if (!query.prepare(R"(
            INSERT INTO credentials (
                id,
                account_id,
                type,
                value
            )
            VALUES (
                :id,
                :account_id,
                :type,
                :value
            )
        )")) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // Insert every credential belonging to the account.
        for (const auto& credential : account.credentials()) {
            query.bindValue(":id", credential.id.value.toString());
            query.bindValue(":account_id", account.id().value.toString());
            query.bindValue(":type", core::credential_type_to_string(credential.type));
            query.bindValue(":value", serialise_credential_value(credential.value));

            if (!query.exec()) {
                throw std::runtime_error(query.lastError().text().toStdString());
            }
        }

        // Commit all changes.
        if (!db_.commit()) {
            throw std::runtime_error(db_.lastError().text().toStdString());
        }

        return {};

    } catch (...) {
        if (!db_.rollback()) {
            qWarning() << "Rollback failed:" << db_.lastError().text();
        }

        throw;
    }
}
std::optional<core::Account> SqliteAccountRepository::find_by_id(const core::AccountId& id) const {
    Q_UNUSED(id);

    return std::nullopt;
}

std::vector<core::AccountSummary> SqliteAccountRepository::find_accounts_by_name(const QString& query) const {
    Q_UNUSED(query);

    return {};
}

std::vector<core::Account> SqliteAccountRepository::list() const { return {}; }

std::expected<void, core::UpdateAccountError> SqliteAccountRepository::update(const core::Account& account) {
    Q_UNUSED(account);

    return {};
}

std::expected<void, core::DeleteAccountError> SqliteAccountRepository::remove(const core::AccountId& id) {
    Q_UNUSED(id);

    return {};
}

} // namespace data
