add_library(accounts_data
    Database.cpp
    Database.h
    InMemoryAccountRepository.cpp
    InMemoryAccountRepository.h
    SqliteAccountRepository.cpp
    SqliteAccountRepository.h
    VaultSession.cpp
    VaultSession.h
    VaultInfo.h
)

target_link_libraries(accounts_data
    PUBLIC
        Qt6::Core
        Qt6::Sql
        accounts_core
)

target_include_directories(accounts_data
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)
