find_package(Qt6 REQUIRED COMPONENTS Core Sql)

add_library(accounts_data
    InMemoryAccountRepository.cpp
    InMemoryAccountRepository.h
    SqliteAccountRepository.cpp
    SqliteAccountRepository.h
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
