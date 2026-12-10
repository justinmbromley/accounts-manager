# Creates the UI library
add_library(accounts_ui STATIC
    windows/MainWindow.cpp
    windows/MainWindow.h
    windows/MainWindow.ui
    model/AccountListModel.cpp
    model/AccountListModel.h
)

set_target_properties(accounts_ui PROPERTIES
    AUTOMOC ON      # Processes classes containing Q_OBJECT
    AUTOUIC ON      # Generates C++ headers from .ui files
)

# Makes UI headers accessible to targets linking the UI library
target_include_directories(accounts_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/windows
    ${CMAKE_CURRENT_SOURCE_DIR}/model
)

# UI dependencies
target_link_libraries(accounts_ui PUBLIC
    accounts_core
    Qt6::Widgets
)
