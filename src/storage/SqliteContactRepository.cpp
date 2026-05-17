#include "storage/SqliteContactRepository.hpp"

#include <filesystem>
#include <utility>

#include <sqlite3.h>

namespace chat {
namespace {

std::string effectivePath(const std::string& databasePath) {
    return databasePath.empty() ? "server_data/chat.sqlite" : databasePath;
}

bool exec(sqlite3* database, const char* sql) {
    char* error = nullptr;
    const auto result = sqlite3_exec(database, sql, nullptr, nullptr, &error);
    sqlite3_free(error);
    return result == SQLITE_OK;
}

sqlite3* openDatabase(const std::string& databasePath) {
    const auto path = effectivePath(databasePath);
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }

    sqlite3* database = nullptr;
    if (sqlite3_open(path.c_str(), &database) != SQLITE_OK) {
        sqlite3_close(database);
        return nullptr;
    }

    if (!exec(database,
        "CREATE TABLE IF NOT EXISTS contacts ("
        "owner_login TEXT NOT NULL,"
        "contact_login TEXT NOT NULL,"
        "contact_id TEXT NOT NULL,"
        "public_key TEXT DEFAULT '',"
        "PRIMARY KEY(owner_login, contact_login)"
        ")")) {
        sqlite3_close(database);
        return nullptr;
    }
    return database;
}

}

SqliteContactRepository::SqliteContactRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteContactRepository::addContact(const std::string& ownerLogin, const Contact& contact) {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return false;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT OR REPLACE INTO contacts(owner_login, contact_login, contact_id, public_key) "
        "VALUES(?, ?, ?, ?)";
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, contact.login.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 3, contact.contactId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 4, contact.publicKey.c_str(), -1, SQLITE_TRANSIENT);
        ok = sqlite3_step(statement) == SQLITE_DONE;
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return ok;
}

bool SqliteContactRepository::deleteContact(const std::string& ownerLogin, const std::string& contactLogin) {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return false;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql = "DELETE FROM contacts WHERE owner_login = ? AND contact_login = ?";
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, contactLogin.c_str(), -1, SQLITE_TRANSIENT);
        ok = sqlite3_step(statement) == SQLITE_DONE;
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return ok;
}

std::optional<Contact> SqliteContactRepository::findContact(const std::string& ownerLogin, const std::string& contactLogin) const {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return std::nullopt;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "SELECT contact_id, contact_login, public_key FROM contacts "
        "WHERE owner_login = ? AND contact_login = ?";
    std::optional<Contact> contact;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, contactLogin.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(statement) == SQLITE_ROW) {
            contact = Contact{
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 2))
            };
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return contact;
}

std::vector<Contact> SqliteContactRepository::listContacts(const std::string& ownerLogin) const {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return {};
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT contact_id, contact_login, public_key FROM contacts WHERE owner_login = ?";
    std::vector<Contact> contacts;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(statement) == SQLITE_ROW) {
            contacts.push_back(Contact{
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 2))
            });
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return contacts;
}

}
