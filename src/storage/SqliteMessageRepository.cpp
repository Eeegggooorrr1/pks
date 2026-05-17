#include "storage/SqliteMessageRepository.hpp"

#include <filesystem>
#include <fstream>
#include <utility>

#include <sqlite3.h>

namespace chat {
namespace {

std::string effectivePath(const std::string& databasePath) {
    return databasePath.empty() ? "chat_data/messages.sqlite" : databasePath;
}

std::string csvCell(const std::string& value) {
    std::string escaped = "\"";
    for (const char c : value) {
        escaped += c == '"' ? "\"\"" : std::string(1, c);
    }
    escaped += '"';
    return escaped;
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
        "CREATE TABLE IF NOT EXISTS messages ("
        "message_id TEXT PRIMARY KEY,"
        "sender_id TEXT NOT NULL,"
        "receiver_id TEXT NOT NULL,"
        "text TEXT NOT NULL,"
        "timestamp TEXT NOT NULL,"
        "encrypted INTEGER NOT NULL"
        ")")) {
        sqlite3_close(database);
        return nullptr;
    }
    return database;
}

}

SqliteMessageRepository::SqliteMessageRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteMessageRepository::saveMessage(const Message& message) {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return false;
    }

    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT OR REPLACE INTO messages(message_id, sender_id, receiver_id, text, timestamp, encrypted) "
        "VALUES(?, ?, ?, ?, ?, ?)";
    bool ok = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK;
    if (ok) {
        sqlite3_bind_text(statement, 1, message.messageId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, message.senderId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 3, message.receiverId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 4, message.text.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 5, message.timestamp.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(statement, 6, message.encrypted ? 1 : 0);
        ok = sqlite3_step(statement) == SQLITE_DONE;
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return ok;
}

std::vector<Message> SqliteMessageRepository::loadHistory(const std::string& conversationId) const {
    sqlite3* database = openDatabase(databasePath_);
    if (database == nullptr) {
        return {};
    }

    sqlite3_stmt* statement = nullptr;
    const char* allSql =
        "SELECT message_id, sender_id, receiver_id, text, timestamp, encrypted "
        "FROM messages ORDER BY timestamp";
    const char* filteredSql =
        "SELECT message_id, sender_id, receiver_id, text, timestamp, encrypted "
        "FROM messages WHERE sender_id = ? OR receiver_id = ? ORDER BY timestamp";
    std::vector<Message> messages;
    if (sqlite3_prepare_v2(database, conversationId.empty() ? allSql : filteredSql, -1, &statement, nullptr) == SQLITE_OK) {
        if (!conversationId.empty()) {
            sqlite3_bind_text(statement, 1, conversationId.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(statement, 2, conversationId.c_str(), -1, SQLITE_TRANSIENT);
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            messages.push_back(Message{
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 0)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 2)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 3)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 4)),
                sqlite3_column_int(statement, 5) != 0
            });
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
    return messages;
}

bool SqliteMessageRepository::exportHistory(const std::string& conversationId, ExportFormat format, const std::string& path) const {
    std::ofstream output(path);
    if (!output) {
        return false;
    }

    const auto messages = loadHistory(conversationId);
    if (format == ExportFormat::Csv) {
        output << "message_id,sender,receiver,timestamp,encrypted,text\n";
        for (const auto& message : messages) {
            output
                << csvCell(message.messageId) << ','
                << csvCell(message.senderId) << ','
                << csvCell(message.receiverId) << ','
                << csvCell(message.timestamp) << ','
                << (message.encrypted ? "true" : "false") << ','
                << csvCell(message.text) << '\n';
        }
        return true;
    }

    for (const auto& message : messages) {
        output << "[" << message.timestamp << "] "
               << message.senderId << " -> " << message.receiverId
               << ": " << message.text << '\n';
    }
    return true;
}

}
