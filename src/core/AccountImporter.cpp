#include "AccountImporter.h"
#include "AccountValidator.h"
#include "Credential.h"
#include "CredentialType.h"
#include "CredentialValidator.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringDecoder>
#include <QStringList>

#include <array>
#include <cmath>
#include <optional>
#include <utility>
#include <vector>

namespace core {

namespace {

// JSON CREDENTIAL TYPES
std::optional<CredentialType> parse_credential_type(const QString& type) {
    if (type == "username") {
        return CredentialType::Username;
    }

    if (type == "email") {
        return CredentialType::Email;
    }

    if (type == "password") {
        return CredentialType::Password;
    }

    if (type == "secret_qa") {
        return CredentialType::SecretQA;
    }

    if (type == "recovery_phrase") {
        return CredentialType::RecoveryPhrase;
    }

    if (type == "pin") {
        return CredentialType::Pin;
    }

    if (type == "expiry_date") {
        return CredentialType::ExpiryDate;
    }

    if (type == "phone_number") {
        return CredentialType::PhoneNumber;
    }

    return std::nullopt;
}

// JSON CREDENTIAL DESERIALISATION
std::optional<Credential> parse_json_credential(const QJsonValue& value) {
    // Every credential must be represented by a JSON object.
    if (!value.isObject()) {
        return std::nullopt;
    }

    const auto object = value.toObject();

    const auto type_value = object.value("type");
    const auto credential_value = object.value("value");

    if (!type_value.isString()) {
        return std::nullopt;
    }

    // Reject unknown or unsupported credential types.
    const auto type = parse_credential_type(type_value.toString());

    if (!type) {
        return std::nullopt;
    }

    // Default construction generates a new credential identity.
    Credential credential;

    credential.type = *type;

    if (*type == CredentialType::SecretQA) {
        // Security questions require a structured JSON value.
        if (!credential_value.isObject()) {
            return std::nullopt;
        }

        const auto secret_qa = credential_value.toObject();

        const auto question = secret_qa.value("question");
        const auto answer = secret_qa.value("answer");

        if (!question.isString() || !answer.isString()) {
            return std::nullopt;
        }

        credential.value = SecretQA{question.toString(), answer.toString()};

    } else {
        // All other credential types require string values.
        if (!credential_value.isString()) {
            return std::nullopt;
        }

        credential.value = credential_value.toString();
    }

    // Apply the existing domain validation rules.
    if (!is_valid_credential(credential)) {
        return std::nullopt;
    }

    return credential;
}

// JSON TIMESTAMP DESERIALISATION
std::optional<QDateTime> parse_json_timestamp(const QJsonValue& value) {
    if (!value.isString()) {
        return std::nullopt;
    }

    const auto timestamp = QDateTime::fromString(value.toString(), Qt::ISODateWithMs);

    // Reject invalid timestamps and timestamps without a time zone.
    if (!timestamp.isValid() || timestamp.timeSpec() == Qt::LocalTime) {
        return std::nullopt;
    }

    // Maintain the domain's UTC timestamp convention.
    return timestamp.toUTC();
}

// JSON ACCOUNT DESERIALISATION
std::expected<Account, JsonImportError> parse_json_account(const QJsonValue& value) {

    using Error = JsonImportError;

    // Every account must be represented by a JSON object.
    if (!value.isObject()) {
        return std::unexpected(Error::InvalidAccount);
    }

    const auto object = value.toObject();

    const auto name_value = object.value("name");
    const auto credentials_value = object.value("credentials");

    // Validate the required account fields.
    if (!name_value.isString() || !credentials_value.isArray()) {
        return std::unexpected(Error::InvalidAccount);
    }

    const auto name = name_value.toString();

    if (!is_valid_account_name(name)) {
        return std::unexpected(Error::InvalidAccount);
    }

    // Restore the original account timestamps.
    const auto created_at = parse_json_timestamp(object.value("created_at"));

    const auto updated_at = parse_json_timestamp(object.value("updated_at"));

    if (!created_at || !updated_at) {
        return std::unexpected(Error::InvalidTimestamp);
    }

    const auto json_credentials = credentials_value.toArray();

    std::vector<Credential> credentials;

    credentials.reserve(static_cast<std::size_t>(json_credentials.size()));

    // Reconstruct credentials in their original order.
    for (const auto& json_credential : json_credentials) {
        auto credential = parse_json_credential(json_credential);

        if (!credential) {
            return std::unexpected(Error::InvalidCredential);
        }

        credentials.push_back(std::move(*credential));
    }

    // Generate a new account identity while preserving its timestamps.
    return Account::restore(AccountId{}, name.trimmed(), std::move(credentials), *created_at, *updated_at);
}

// CSV RECORD PARSING
std::optional<QStringList> parse_csv_record(const QString& text, qsizetype& position) {

    QStringList fields;

    while (true) {
        QString field;

        // Parse a quoted field.
        if (position < text.size() && text.at(position) == u'"') {
            ++position;

            bool closed = false;

            while (position < text.size()) {
                const auto character = text.at(position++);

                // Preserve all ordinary characters inside quotes,
                // including commas and line breaks.
                if (character != u'"') {
                    field += character;
                    continue;
                }

                // Two consecutive quotes represent a literal quote.
                if (position < text.size() && text.at(position) == u'"') {

                    field += u'"';
                    ++position;

                    continue;
                }

                // A single quote terminates the quoted field.
                closed = true;
                break;
            }

            // Reject unterminated quoted fields.
            if (!closed) {
                return std::nullopt;
            }

        } else {
            // Parse an unquoted field.
            while (position < text.size()) {
                const auto character = text.at(position);

                // Stop at the next field or record delimiter.
                if (character == u',' || character == u'\r' || character == u'\n') {

                    break;
                }

                // Quotes are not permitted inside unquoted fields.
                if (character == u'"') {
                    return std::nullopt;
                }

                field += character;
                ++position;
            }
        }

        fields.push_back(std::move(field));

        // The final record does not require a line break.
        if (position == text.size()) {
            return fields;
        }

        const auto delimiter = text.at(position++);

        // A comma introduces another field.
        if (delimiter == u',') {
            continue;
        }

        // Accept LF record separators.
        if (delimiter == u'\n') {
            return fields;
        }

        // Accept CRLF record separators.
        if (delimiter == u'\r' && position < text.size() && text.at(position) == u'\n') {

            ++position;

            return fields;
        }

        // Reject unexpected characters after a closing quote
        // and unsupported record separators.
        return std::nullopt;
    }
}

// CSV ACCOUNT DESERIALISATION
std::expected<Account, CsvImportError> parse_csv_account(const QStringList& fields) {

    using Error = CsvImportError;

    // Every record must contain exactly four fields.
    if (fields.size() != 4) {
        return std::unexpected(Error::InvalidRecord);
    }

    const auto& name = fields.at(0);

    if (!is_valid_account_name(name)) {
        return std::unexpected(Error::InvalidAccount);
    }

    // Credential types correspond to the remaining CSV columns.
    constexpr std::array credential_types{CredentialType::Username, CredentialType::Email, CredentialType::Password};

    std::vector<Credential> credentials;

    credentials.reserve(credential_types.size());

    for (std::size_t i = 0; i < credential_types.size(); ++i) {
        const auto& value = fields.at(static_cast<qsizetype>(i + 1));

        // Empty CSV fields represent absent credentials.
        if (value.isEmpty()) {
            continue;
        }

        Credential credential;

        credential.type = credential_types[i];
        credential.value = value;

        // Whitespace-only values are invalid rather than absent.
        if (!is_valid_credential(credential)) {
            return std::unexpected(Error::InvalidCredential);
        }

        credentials.push_back(std::move(credential));
    }

    // Construct a new account with a fresh identity and timestamps.
    return Account{name.trimmed(), std::move(credentials)};
}

} // namespace

// JSON IMPORT
std::expected<std::vector<Account>, JsonImportError> import_accounts_from_json(const QByteArray& data) {
    using Error = JsonImportError;

    // Parse the supplied JSON document.
    QJsonParseError parse_error;

    const auto document = QJsonDocument::fromJson(data, &parse_error);

    if (parse_error.error != QJsonParseError::NoError) {
        return std::unexpected(Error::InvalidJson);
    }

    // The document must contain an object at its root.
    if (!document.isObject()) {
        return std::unexpected(Error::InvalidFormat);
    }

    const auto root = document.object();

    // Verify that the document belongs to Accounts Manager.
    if (root.value("format").toString() != "accounts-manager") {
        return std::unexpected(Error::InvalidFormat);
    }

    // Validate the format version.
    const auto version = root.value("version");

    if (!version.isDouble()) {
        return std::unexpected(Error::InvalidFormat);
    }

    const auto version_number = version.toDouble();

    if (std::trunc(version_number) != version_number) {
        return std::unexpected(Error::InvalidFormat);
    }

    if (version_number != 1) {
        return std::unexpected(Error::UnsupportedVersion);
    }

    // The document must contain an array of accounts.
    const auto accounts_value = root.value("accounts");

    if (!accounts_value.isArray()) {
        return std::unexpected(Error::InvalidFormat);
    }

    const auto json_accounts = accounts_value.toArray();

    std::vector<Account> accounts;

    accounts.reserve(static_cast<std::size_t>(json_accounts.size()));

    // Reconstruct each account.
    for (const auto& json_account : json_accounts) {
        auto account = parse_json_account(json_account);

        // Reject the entire document if any account is invalid.
        if (!account) {
            return std::unexpected(account.error());
        }

        accounts.push_back(std::move(*account));
    }

    return accounts;
}

// CSV IMPORT
std::expected<std::vector<Account>, CsvImportError> import_accounts_from_csv(const QByteArray& data) {
    using Error = CsvImportError;

    // Decode UTF-8 without silently accepting malformed input.
    QStringDecoder decoder{QStringConverter::Utf8, QStringConverter::Flag::Stateless};

    const QString text = decoder(data);

    if (decoder.hasError()) {
        return std::unexpected(Error::InvalidRecord);
    }

    if (text.isEmpty()) {
        return std::unexpected(Error::InvalidHeader);
    }

    qsizetype position = 0;

    // Parse and validate the header.
    const auto header = parse_csv_record(text, position);

    const QStringList expected_header{"name", "username", "email", "password"};

    if (!header || *header != expected_header) {
        return std::unexpected(Error::InvalidHeader);
    }

    std::vector<Account> accounts;

    // Parse each remaining record.
    while (position < text.size()) {
        const auto fields = parse_csv_record(text, position);

        if (!fields) {
            return std::unexpected(Error::InvalidRecord);
        }

        auto account = parse_csv_account(*fields);

        // Reject the entire document if any account is invalid.
        if (!account) {
            return std::unexpected(account.error());
        }

        accounts.push_back(std::move(*account));
    }

    return accounts;
}

} // namespace core
