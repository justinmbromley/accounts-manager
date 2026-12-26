find_package(Qt6 REQUIRED COMPONENTS Core)

add_library(accounts_core
    Account.cpp
    Account.h
    AccountSummary.cpp
    AccountSummary.h
    AccountService.cpp
    AccountService.h
    AccountValidator.cpp
    AccountValidator.h
    Credential.h
    CredentialType.cpp
    CredentialType.h
    CredentialValidator.cpp
    CredentialValidator.h
    AccountRepository.h
    AccountErrors.h
    ids/EntityIds.h
    MasterPasswordValidator.h
    MasterPasswordValidator.cpp
    AccountExporter.cpp
    AccountExporter.h
    AccountImporter.cpp
    AccountImporter.h
)

target_link_libraries(accounts_core
    PUBLIC
        Qt6::Core
)

target_include_directories(accounts_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)
