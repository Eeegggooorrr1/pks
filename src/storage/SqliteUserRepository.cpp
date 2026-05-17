#include "storage/SqliteUserRepository.hpp"

#include "common/Encoding.hpp"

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
        "CREATE TABLE IF NOT EXISTS users ("
        "login TEXT PRIMARY KEY,"
        "user_id TEXT NOT NULL,"
        "salt TEXT NOT NULL,"
        "password_hash TEXT NOT NULL,"
        "public_key TEXT DEFAULT ''"
        ")")) {
        sqlite3_close(database);
        return nullptr;
    }
    return database;
}

}

SqliteUserRepository::SqliteUserRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteUserRepository::registerUser(const UserCredentials& credentials) {
    if (credentials.login.empty() || credentials.password.empty()) {
        return false;
    }

    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return false;
    }

    const auto salt = randomHex(16);
    const auto passwordHash = sha256Hex(salt + credentials.password);
    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT INTO users(login, user_id, salt, password_hash) VALUES(?, ?, ?, ?)";
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_text(statement, 1, credentials.login.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, credentials.login.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 3, salt.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 4, passwordHash.c_str(), -1, SQLITE_TRANSIENT);
        ok = sqlite3_step(statement) == SQLITE_DONE;
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return ok;
}

bool SqliteUserRepository::authenticateUser(const UserCredentials& credentials) {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return false;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT salt, password_hash FROM users WHERE login = ?";
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK;
    std::string salt;
    std::string expectedHash;
    if (ok) {
        sqlite3_bind_text(statement, 1, credentials.login.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(statement) == SQLITE_ROW) {
            salt = reinterpret_cast<const char*>(sqlite3_column_text(statement, 0));
            expectedHash = reinterpret_cast<const char*>(sqlite3_column_text(statement, 1));
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return !salt.empty() && sha256Hex(salt + credentials.password) == expectedHash;
}

std::optional<UserProfile> SqliteUserRepository::findUserByLogin(const std::string& login) const {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return std::nullopt;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql = "SELECT user_id, login FROM users WHERE login = ?";
    std::optional<UserProfile> profile;
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, login.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(statement) == SQLITE_ROW) {
            profile = UserProfile{
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 1))
            };
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return profile;
}

}
