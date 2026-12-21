#include "AccountService.h"
#include "Database.h"
#include "MainWindow.h"
#include "SqliteAccountRepository.h"

#include <QApplication>
#include <QDebug>

#include <cstdlib>
#include <exception>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    try {
        auto db = data::open_database(data::DATABASE_FILENAME, QStringLiteral("test-master-password"));

        if (!data::initialise_schema(db)) {
            qCritical() << "Failed to initialise database schema.";
            return EXIT_FAILURE;
        }

        data::SqliteAccountRepository repository{db};
        core::AccountService service{repository};

        ui::MainWindow window{service};
        window.show();

        return app.exec();

    } catch (const std::exception& error) {
        qCritical() << error.what();
        return EXIT_FAILURE;
    }
}
