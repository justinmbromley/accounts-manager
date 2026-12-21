find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

add_executable(accounts_manager
    main.cpp
)

target_link_libraries(accounts_manager
    PRIVATE accounts_core
    PRIVATE accounts_data
    PRIVATE accounts_ui
    PRIVATE Qt6::Core
    PRIVATE Qt6::Widgets
)

add_custom_command(TARGET accounts_manager POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:accounts_manager>/plugins/sqldrivers"

    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PROJECT_SOURCE_DIR}/plugins/sqldrivers/libqsqlite.so"
        "$<TARGET_FILE_DIR:accounts_manager>/plugins/sqldrivers/libqsqlite.so"

    VERBATIM
)
