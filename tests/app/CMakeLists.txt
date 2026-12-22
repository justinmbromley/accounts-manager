find_package(Qt6 REQUIRED COMPONENTS Test Widgets Sql)

add_executable(test_application_controller
    application_controller_test.cpp
)

target_link_libraries(test_application_controller
    PRIVATE
        accounts_app
        Qt6::Test
        Qt6::Widgets
        Qt6::Sql
)

add_test(
    NAME test_application_controller
    COMMAND test_application_controller
)

set_tests_properties(test_application_controller PROPERTIES
    TIMEOUT 60
    ENVIRONMENT "QT_PLUGIN_PATH=${PROJECT_SOURCE_DIR}/plugins"
)
