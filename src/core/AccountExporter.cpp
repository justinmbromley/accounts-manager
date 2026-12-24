#include "AccountExporter.h"

#include "Credential.h"
#include "CredentialType.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <expected>
#include <stdexcept>
#include <variant>

namespace core {

namespace {

// CREDENTIAL TYPE SERIALISATION
QString credential_type_key(CredentialType type) {
    switch (type) {
    case CredentialType::Email:
        return "email";

    case CredentialType::Username:
        return "username";

    case CredentialType::Password:
        return "password";

    case CredentialType::SecretQA:
        return "secret_qa";

    case CredentialType::RecoveryPhrase:
        return "recovery_phrase";

    case CredentialType::Pin:
        return "pin";

    case CredentialType::ExpiryDate:
        return "expiry_date";

    case CredentialType::PhoneNumber:
        return "phone_number";

    case CredentialType::None:
        break;
    }

    throw std::invalid_argument("Unsupported credential type");
}

// CREDENTIAL VALUE SERIALISATION
QJsonValue serialise_credential_value(const CredentialValue& value) {
    // Ordinary string credentials.
    if (const auto* text = std::get_if<QString>(&value)) {
        return QJsonValue{*text};
    }

    // Structured security questions and answers.
    const auto& secret_qa = std::get<SecretQA>(value);

    return QJsonObject{{"question", secret_qa.question}, {"answer", secret_qa.answer}};
}

// CREDENTIAL SERIALISATION
QJsonObject serialise_credential(const Credential& credential) {
    return QJsonObject{{"type", credential_type_key(credential.type)},
                       {"value", serialise_credential_value(credential.value)}};
}

// ACCOUNT SERIALISATION
QJsonObject serialise_account(const Account& account) {
    QJsonArray credentials;

    for (const auto& credential : account.credentials()) {
        credentials.append(serialise_credential(credential));
    }

    return QJsonObject{{"name", account.name()},
                       {"created_at", account.created_at().toUTC().toString(Qt::ISODateWithMs)},
                       {"updated_at", account.updated_at().toUTC().toString(Qt::ISODateWithMs)},
                       {"credentials", credentials}};
}

// CSV FIELD ESCAPING
QString escape_csv_field(QString value) {
    // Fields containing delimiters, quotes or line breaks
    // must be enclosed in quotation marks.
    const bool requires_quotes =
        value.contains(',') || value.contains('"') || value.contains('\r') || value.contains('\n');

    if (!requires_quotes) {
        return value;
    }

    // Escape embedded quotation marks by doubling them.
    value.replace("\"", "\"\"");

    return QString{"\""} + value + "\"";
}

// CSV ACCOUNT SERIALISATION
std::expected<QString, CsvExportError> serialise_account_to_csv(const Account& account) {
    // Credential columns:
    // 0 = username
    // 1 = email
    // 2 = password
    std::array<std::optional<QString>, 3> fields{};

    for (const auto& credential : account.credentials()) {
        std::size_t column;

        // Determine the destination column.
        switch (credential.type) {
        case CredentialType::Username:
            column = 0;
            break;

        case CredentialType::Email:
            column = 1;
            break;

        case CredentialType::Password:
            column = 2;
            break;

        default:
            return std::unexpected(CsvExportError::UnsupportedCredentialType);
        }

        // Reject credential types that have already been encountered.
        if (fields[column].has_value()) {
            return std::unexpected(CsvExportError::DuplicateCredentialType);
        }

        // CSV supports only string credential values.
        const auto* value = std::get_if<QString>(&credential.value);

        if (!value) {
            return std::unexpected(CsvExportError::InvalidCredentialValue);
        }

        fields[column] = *value;
    }

    // Begin the row with the account name.
    QString row = escape_csv_field(account.name());

    // Append the credential columns in their defined order.
    for (const auto& field : fields) {
        row += ',';

        if (field.has_value()) {
            row += escape_csv_field(*field);
        }
    }

    // Terminate the record using CRLF.
    row += "\r\n";

    return row;
}

} // namespace

// JSON EXPORT
QByteArray export_accounts_to_json(std::span<const Account> accounts) {
    QJsonArray exported_accounts;

    for (const auto& account : accounts) {
        exported_accounts.append(serialise_account(account));
    }

    const QJsonObject root{{"format", "accounts-manager"}, {"version", 1}, {"accounts", exported_accounts}};

    return QJsonDocument{root}.toJson(QJsonDocument::Indented);
}

// CSV EXPORT
std::expected<QByteArray, CsvExportError> export_accounts_to_csv(std::span<const Account> accounts) {
    // Every CSV document begins with the column headers.
    QString csv = "name,username,email,password\r\n";

    for (const auto& account : accounts) {
        const auto row = serialise_account_to_csv(account);

        // Abort the entire export if an account cannot be represented.
        if (!row.has_value()) {
            return std::unexpected(row.error());
        }

        csv += row.value();
    }

    // Encode the completed document as UTF-8.
    return csv.toUtf8();
}

} // namespace core
