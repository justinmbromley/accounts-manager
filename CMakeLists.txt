cmake_minimum_required(VERSION 3.20)
project(accounts-manager LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Sql
    Test
    Widgets
)

# SQLCipher driver configuration.
set(SQLCIPHER_PLUGIN_DIR "${PROJECT_SOURCE_DIR}/plugins")

if(NOT EXISTS "${SQLCIPHER_PLUGIN_DIR}/sqldrivers/libqsqlite.so")
    message(FATAL_ERROR "SQLCipher Qt driver is missing")
endif()

enable_testing()

add_subdirectory(src)
add_subdirectory(tests)
