#include "AccountImporter.h"

#include <stdexcept>

namespace core {

// JSON IMPORT
std::expected<std::vector<Account>, JsonImportError> import_accounts_from_json(const QByteArray& data) {
    // TODO: Parse and validate the JSON document.

    // TODO: Deserialise accounts and credentials.

    // TODO: Reconstruct the imported accounts.

    throw std::logic_error("JSON import is not implemented");
}

// CSV IMPORT
std::expected<std::vector<Account>, CsvImportError> import_accounts_from_csv(const QByteArray& data) {
    // TODO: Parse the CSV document.

    // TODO: Validate the column headers.

    // TODO: Deserialise accounts and credentials.

    // TODO: Reconstruct the imported accounts.

    throw std::logic_error("CSV import is not implemented");
}

} // namespace core
