#include "ApplicationController.h"
#include "Database.h"

#include <QApplication>
#include <QDebug>

#include <cstdlib>
#include <exception>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    try {
        app::ApplicationController controller{data::DATABASE_FILENAME};

        // Request access to the vault and initialise the application.
        if (!controller.start()) {
            return EXIT_SUCCESS;
        }

        return app.exec();

    } catch (const std::exception& error) {
        qCritical() << error.what();
        return EXIT_FAILURE;
    }
}
