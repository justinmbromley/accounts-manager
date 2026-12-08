# Creates the UI library
add_library(accounts_ui STATIC
    windows/MainWindow.cpp
    windows/MainWindow.h
    windows/MainWindow.ui
)

set_target_properties(accounts_ui PROPERTIES
    AUTOMOC ON      # Processes classes containing Q_OBJECT
    AUTOUIC ON      # Generates C++ headers from .ui files
)

# Makes MainWindow.h accessible to targets linking the UI library
target_include_directories(accounts_ui PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/windows
)

# Processes Qt Widgets classes and their include paths.
target_link_libraries(accounts_ui PUBLIC
    Qt6::Widgets
)
