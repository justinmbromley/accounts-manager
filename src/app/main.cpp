#include "ApplicationController.h"
#include "Database.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStandardPaths>

#include <cstdlib>
#include <exception>
#include <stdexcept>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    app.setApplicationName("accounts-manager");

    try {
        // Register the bundled Qt plugins, including SQLCipher.
        const QString plugin_directory = QDir(QCoreApplication::applicationDirPath()).filePath("plugins");

        QCoreApplication::addLibraryPath(plugin_directory);

        // Determine the persistent application data directory.
        const QString data_directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

        if (data_directory.isEmpty()) {
            throw std::runtime_error("Unable to determine the application data directory.");
        }

        // Ensure the application data directory exists.
        if (!QDir().mkpath(data_directory)) {
            throw std::runtime_error("Unable to create the application data directory.");
        }

        // Resolve the persistent vault database path.
        const QString database_path = QDir(data_directory).filePath(data::DATABASE_FILENAME);

        app::ApplicationController controller{database_path};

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
