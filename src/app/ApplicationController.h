#pragma once

#include "VaultSession.h"

#include <QObject>
#include <QString>

#include <memory>

namespace core {
class AccountService;
}

namespace data {
class SqliteAccountRepository;
}

namespace ui {
class MainWindow;
}

namespace app {

/**
 * @brief Coordinates the application lifecycle and vault access.
 *
 * Manages vault creation, authentication, locking and the lifetime
 * of the components required during an unlocked vault session.
 *
 * Acts as the composition root of the application by constructing
 * and connecting the data, service and user interface components.
 *
 * The repository, account service and main window exist only while
 * the vault is unlocked.
 */
class ApplicationController : public QObject {
    Q_OBJECT

public:
    /**
     * @brief Constructs an application controller.
     *
     * @param vault_path Path to the encrypted vault database.
     * @param parent Optional parent QObject.
     */
    explicit ApplicationController(const QString& vault_path, QObject* parent = nullptr);

    /**
     * @brief Destroys the controller and releases application resources.
     *
     * The main window, account service and repository are destroyed
     * before the vault database connection is closed.
     */
    ~ApplicationController() override;

    // APPLICATION LIFECYCLE

    /**
     * @brief Initialises the application and requests vault access.
     *
     * Prompts the user to create a vault if one does not exist,
     * or unlock an existing vault using their master password.
     *
     * Opens the main window after successful vault access.
     *
     * @return True if the application starts successfully,
     *         or false if startup is cancelled or fails.
     */
    bool start();

private:
    // VAULT LIFECYCLE

    /**
     * @brief Coordinates the creation of a new encrypted vault.
     *
     * Prompts the user to choose a master password and handles
     * vault creation errors.
     *
     * @return True if the vault is successfully created and unlocked,
     *         or false otherwise.
     */
    bool create_vault();

    /**
     * @brief Coordinates authentication of an existing vault.
     *
     * Prompts the user to enter their master password and handles
     * authentication and database errors.
     *
     * @return True if the vault is successfully unlocked,
     *         or false otherwise.
     */
    bool unlock_vault();

    /**
     * @brief Coordinates a master password change.
     *
     * Retrieves and validates the supplied passwords through
     * the vault session and reports any errors to the main window.
     *
     * Requires reauthentication after a successful password change.
     * Terminates the authenticated session if the resulting
     * encryption state cannot be verified.
     */
    void change_master_password();

    /**
     * @brief Ends the current unlocked vault session.
     *
     * Destroys the main window, account service and repository
     * before closing the database connection.
     *
     * Returns the application to the vault authentication flow.
     */
    void lock_vault();

    // MAIN WINDOW LIFECYCLE

    /**
     * @brief Constructs and displays the authenticated application.
     *
     * Creates the SQLite account repository, account service and
     * main window, and establishes application lifecycle connections.
     *
     * @pre The vault is unlocked.
     * @pre No active main window or associated session components exist.
     */
    void open_main_window();

    /**
     * @brief Destroys the authenticated application components.
     *
     * Releases the main window, account service and repository
     * in dependency order without closing the vault connection.
     */
    void close_main_window();

    // APPLICATION STATE
    /// Prevents overlapping vault lifecycle transitions.
    bool password_change_transition_pending_ = false;

    /// Manages the encrypted vault and its database connection.
    data::VaultSession vault_;

    // Session components are declared in dependency order so that
    // they are destroyed in reverse order before the vault session.

    /// Provides persistent account storage during an unlocked session.
    std::unique_ptr<data::SqliteAccountRepository> repository_;

    /// Provides account management operations to the user interface.
    std::unique_ptr<core::AccountService> service_;

    /// Presents the account management interface while the vault is unlocked.
    std::unique_ptr<ui::MainWindow> window_;
};

} // namespace app
