#include "MasterPasswordValidator.h"

namespace core {

bool is_valid_master_password(const QString& password) {
    return !password.isEmpty() && !password.contains(QChar(u'\0')) && !password.startsWith("x'", Qt::CaseInsensitive);
}

} // namespace core
