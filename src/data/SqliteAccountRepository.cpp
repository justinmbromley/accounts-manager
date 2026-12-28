#include "SqliteAccountRepository.h"
#include "CredentialType.h"
#include "ids/EntityIds.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>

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
    // Reuse bulk insertion for a single account.
    return add_many(std::span<const core::Account>{&account, 1});
}

std::expected<void, core::CreateAccountError>
SqliteAccountRepository::add_many(std::span<const core::Account> accounts) {
    // An empty collection requires no database changes.
    if (accounts.empty()) {
        return {};
    }

    // Ensure all account and credential insertions are atomic.
    if (!db_.transaction()) {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }

    try {
        // Insert every account within the same transaction.
        for (const auto& account : accounts) {
            const auto result = insert_account(account);

            // Roll back all insertions if any account cannot be added.
            if (!result) {
                if (!db_.rollback()) {
                    throw std::runtime_error(db_.lastError().text().toStdString());
                }

                return std::unexpected(result.error());
            }
        }

        // Commit only after every account has been inserted successfully.
        if (!db_.commit()) {
            throw std::runtime_error(db_.lastError().text().toStdString());
        }

        return {};

    } catch (...) {
        // Roll back all insertions following an unexpected failure.
        if (!db_.rollback()) {
            qWarning() << "Rollback failed:" << db_.lastError().text();
        }

        throw;
    }
}

std::optional<core::Account> SqliteAccountRepository::find_by_id(const core::AccountId& id) const {
    QSqlQuery query(db_);

    // Retrieve the account and its associated credentials.
    if (!query.prepare(R"(
        SELECT
            accounts.id,
            accounts.name,
            accounts.created_at,
            accounts.updated_at,
            credentials.id AS credential_id,
            credentials.type,
            credentials.value
        FROM accounts
        LEFT JOIN credentials
            ON accounts.id = credentials.account_id
        WHERE accounts.id = :id
        ORDER BY credentials.position
    )")) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    query.bindValue(":id", id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    // No matching account exists.
    if (!query.next()) {
        if (query.lastError().isValid()) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        return std::nullopt;
    }

    // Retrieve the account fields.
    const auto account_id = core::AccountId{QUuid::fromString(query.value("id").toString())};
    const auto name = query.value("name").toString();
    const auto created_at = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODateWithMs);
    const auto updated_at = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODateWithMs);

    std::vector<core::Credential> credentials;

    // Retrieve every credential belonging to the account.
    do {
        // An account may not have any credentials.
        if (query.value("credential_id").isNull()) {
            continue;
        }

        core::Credential credential;

        credential.id = core::CredentialId{QUuid::fromString(query.value("credential_id").toString())};
        credential.type = core::credential_type_from_string(query.value("type").toString());
        credential.value = deserialise_credential_value(credential.type, query.value("value").toString());
        credentials.push_back(std::move(credential));

    } while (query.next());

    if (query.lastError().isValid()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    // Reconstruct the original account.
    return core::Account::restore(account_id, name, std::move(credentials), created_at, updated_at);
}

std::vector<core::AccountSummary> SqliteAccountRepository::find_accounts_by_name(const QString& query) const {
    QSqlQuery sql_query(db_);

    // Retrieve matching accounts and their preferred identifiers.
    if (!sql_query.prepare(R"(
        SELECT
            accounts.id,
            accounts.name,
            accounts.updated_at,
            COALESCE(
                (
                    SELECT credentials.value
                    FROM credentials
                    WHERE credentials.account_id = accounts.id
                        AND credentials.type IN ('EMAIL', 'USERNAME')
                    ORDER BY
                        CASE credentials.type
                            WHEN 'EMAIL' THEN 0
                            ELSE 1
                        END,
                        credentials.position
                    LIMIT 1
                ),
                ''
            ) AS identifier
        FROM accounts
        WHERE accounts.name LIKE :name ESCAPE '!'
        ORDER BY accounts.name COLLATE NOCASE, accounts.id
    )")) {
        throw std::runtime_error(sql_query.lastError().text().toStdString());
    }

    // Escape special LIKE characters so user input is treated literally.
    QString escaped_query = query;

    escaped_query.replace("!", "!!");
    escaped_query.replace("%", "!%");
    escaped_query.replace("_", "!_");

    sql_query.bindValue(":name", "%" + escaped_query + "%");

    if (!sql_query.exec()) {
        throw std::runtime_error(sql_query.lastError().text().toStdString());
    }

    std::vector<core::AccountSummary> accounts;

    // Reconstruct each account summary.
    while (sql_query.next()) {
        accounts.push_back(core::AccountSummary{
            .id = core::AccountId{QUuid::fromString(sql_query.value("id").toString())},
            .name = sql_query.value("name").toString(),
            .identifier = sql_query.value("identifier").toString(),
            .updated_at = QDateTime::fromString(sql_query.value("updated_at").toString(), Qt::ISODateWithMs)});
    }

    // Check whether an error occurred during retrieval.
    if (sql_query.lastError().isValid()) {
        throw std::runtime_error(sql_query.lastError().text().toStdString());
    }

    return accounts;
}

std::vector<core::Account> SqliteAccountRepository::list() const {
    QSqlQuery query(db_);

    // Retrieve all accounts and their associated credentials.
    if (!query.prepare(R"(
        SELECT
            accounts.id,
            accounts.name,
            accounts.created_at,
            accounts.updated_at,
            credentials.id AS credential_id,
            credentials.type,
            credentials.value
        FROM accounts
        LEFT JOIN credentials
            ON accounts.id = credentials.account_id
        ORDER BY accounts.name COLLATE NOCASE, accounts.id, credentials.position
    )")) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    if (!query.exec()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    std::vector<core::Account> accounts;

    bool has_row = query.next();

    // Retrieve every account.
    while (has_row) {
        const auto id = query.value("id").toString();
        const auto account_id = core::AccountId{QUuid::fromString(id)};
        const auto name = query.value("name").toString();
        const auto created_at = QDateTime::fromString(query.value("created_at").toString(), Qt::ISODateWithMs);
        const auto updated_at = QDateTime::fromString(query.value("updated_at").toString(), Qt::ISODateWithMs);

        std::vector<core::Credential> credentials;

        // Retrieve every credential belonging to the current account.
        do {
            if (!query.value("credential_id").isNull()) {
                core::Credential credential;

                credential.id = core::CredentialId{QUuid::fromString(query.value("credential_id").toString())};
                credential.type = core::credential_type_from_string(query.value("type").toString());
                credential.value = deserialise_credential_value(credential.type, query.value("value").toString());

                credentials.push_back(std::move(credential));
            }

            has_row = query.next();

        } while (has_row && query.value("id").toString() == id);

        // Reconstruct the account.
        accounts.push_back(core::Account::restore(account_id, name, std::move(credentials), created_at, updated_at));
    }

    // Check whether an error occurred while retrieving the results.
    if (query.lastError().isValid()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    return accounts;
}

std::expected<void, core::UpdateAccountError> SqliteAccountRepository::update(const core::Account& account) {
    // Ensure account and credential updates are atomic.
    if (!db_.transaction()) {
        throw std::runtime_error(db_.lastError().text().toStdString());
    }

    try {
        QSqlQuery query(db_);

        // Update the account.
        if (!query.prepare(R"(
            UPDATE accounts
            SET
                name = :name,
                updated_at = :updated_at
            WHERE id = :id
        )")) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        query.bindValue(":id", account.id().value.toString());
        query.bindValue(":name", account.name());
        query.bindValue(":updated_at", account.updated_at().toString(Qt::ISODateWithMs));

        // Execute the update and check for errors
        if (!query.exec()) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // No matching account exists.
        if (query.numRowsAffected() == 0) {
            if (!db_.rollback()) {
                throw std::runtime_error(db_.lastError().text().toStdString());
            }

            return std::unexpected(core::UpdateAccountError::NotFound);
        }

        // Remove the account's existing credentials.
        if (!query.prepare(R"(
            DELETE FROM credentials
            WHERE account_id = :account_id
        )")) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        query.bindValue(":account_id", account.id().value.toString());

        if (!query.exec()) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // Prepare credential insertion.
        if (!query.prepare(R"(
            INSERT INTO credentials (
                id,
                account_id,
                type,
                value,
                position
            )
            VALUES (
                :id,
                :account_id,
                :type,
                :value,
                :position
            )
        )")) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // Track each credential's updated position within the account.
        int position = 0;

        // Insert every credential in its current order.
        for (const auto& credential : account.credentials()) {
            query.bindValue(":id", credential.id.value.toString());
            query.bindValue(":account_id", account.id().value.toString());
            query.bindValue(":type", core::credential_type_to_string(credential.type));
            query.bindValue(":value", serialise_credential_value(credential.value));

            // Persist the credential's updated position.
            query.bindValue(":position", position);

            if (!query.exec()) {
                throw std::runtime_error(query.lastError().text().toStdString());
            }

            // Advance to the next credential position.
            ++position;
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

std::expected<void, core::DeleteAccountError> SqliteAccountRepository::remove(const core::AccountId& id) {
    QSqlQuery query(db_);

    // Delete the account and its associated credentials.
    if (!query.prepare(R"(
        DELETE FROM accounts
        WHERE id = :id
    )")) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    query.bindValue(":id", id.value.toString());

    if (!query.exec()) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    // No matching account exists.
    if (query.numRowsAffected() == 0) {
        return std::unexpected(core::DeleteAccountError::NotFound);
    }

    return {};
}

// PRIVATE
std::expected<void, core::CreateAccountError> SqliteAccountRepository::insert_account(const core::Account& account) {
    QSqlQuery query(db_);

    // Insert the account.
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
        return std::unexpected(core::CreateAccountError::AlreadyExists);
    }

    // Prepare credential insertion.
    if (!query.prepare(R"(
        INSERT INTO credentials (
            id,
            account_id,
            type,
            value,
            position
        )
        VALUES (
            :id,
            :account_id,
            :type,
            :value,
            :position
        )
    )")) {
        throw std::runtime_error(query.lastError().text().toStdString());
    }

    // Track each credential's position within the account.
    int position = 0;

    // Insert every credential in its original order.
    for (const auto& credential : account.credentials()) {
        query.bindValue(":id", credential.id.value.toString());
        query.bindValue(":account_id", account.id().value.toString());
        query.bindValue(":type", core::credential_type_to_string(credential.type));
        query.bindValue(":value", serialise_credential_value(credential.value));

        // Persist the credential's position within the account.
        query.bindValue(":position", position);

        if (!query.exec()) {
            throw std::runtime_error(query.lastError().text().toStdString());
        }

        // Advance to the next credential position.
        ++position;
    }

    return {};
}

} // namespace data
