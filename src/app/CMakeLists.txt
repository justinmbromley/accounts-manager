find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

# Application lifecycle and orchestration library.
add_library(accounts_app STATIC
    ApplicationController.h
    ApplicationController.cpp
)

target_include_directories(accounts_app
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(accounts_app
    PUBLIC
        accounts_data
        Qt6::Core
    PRIVATE
        accounts_core
        accounts_ui
        Qt6::Widgets
)

# Main application executable.
add_executable(accounts_manager
    main.cpp
)

target_link_libraries(accounts_manager
    PRIVATE
        accounts_app
        Qt6::Widgets
)

# Copy the SQLCipher-enabled SQLite driver alongside the executable.
add_custom_command(TARGET accounts_manager POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:accounts_manager>/plugins/sqldrivers"

    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/plugins/sqldrivers/libqsqlite.so"
        "$<TARGET_FILE_DIR:accounts_manager>/plugins/sqldrivers/libqsqlite.so"

    VERBATIM
)
