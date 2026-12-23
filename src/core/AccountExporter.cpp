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
std::expected<QByteArray, CsvExportError> export_accounts_to_csv([[maybe_unused]] std::span<const Account> accounts) {

    // TODO: Implement CSV serialisation.
    return QByteArray{};
}

} // namespace core
