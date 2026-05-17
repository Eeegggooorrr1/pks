#include "server/ConnectionManager.hpp"

#include "common/Encoding.hpp"
#include "common/Logger.hpp"

#include <filesystem>
#include <sstream>

#include <sqlite3.h>

namespace chat {
namespace {

std::pair<std::string, std::string> splitTokenPayload(const std::string& payload) {
    const auto separator = payload.find('\n');
    if (separator == std::string::npos) {
        return {payload, {}};
    }
    return {payload.substr(0, separator), payload.substr(separator + 1)};
}

bool exec(sqlite3* database, const char* sql) {
    char* error = nullptr;
    const auto result = sqlite3_exec(database, sql, nullptr, nullptr, &error);
    sqlite3_free(error);
    return result == SQLITE_OK;
}

sqlite3* openServerDatabase(const std::filesystem::path& path) {
    const auto parent = path.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }
    sqlite3* database = nullptr;
    if (sqlite3_open(path.string().c_str(), &database) != SQLITE_OK) {
        sqlite3_close(database);
        return nullptr;
    }

    const bool ok =
        exec(database,
            "CREATE TABLE IF NOT EXISTS users ("
            "login TEXT PRIMARY KEY,"
            "salt TEXT NOT NULL,"
            "password_hash TEXT NOT NULL,"
            "public_key TEXT DEFAULT ''"
            ")") &&
        exec(database,
            "CREATE TABLE IF NOT EXISTS contacts ("
            "owner_login TEXT NOT NULL,"
            "contact_login TEXT NOT NULL,"
            "PRIMARY KEY(owner_login, contact_login)"
            ")") &&
        exec(database,
            "CREATE TABLE IF NOT EXISTS encrypted_messages ("
            "message_id TEXT PRIMARY KEY,"
            "command TEXT NOT NULL,"
            "sender_id TEXT NOT NULL,"
            "receiver_id TEXT NOT NULL,"
            "payload TEXT NOT NULL,"
            "timestamp TEXT NOT NULL,"
            "encrypted INTEGER NOT NULL"
            ")");

    if (!ok) {
        sqlite3_close(database);
        return nullptr;
    }
    return database;
}

}

ConnectionManager::ConnectionManager()
    : ConnectionManager("server_data/chat.sqlite") {}

ConnectionManager::ConnectionManager(std::filesystem::path databasePath)
    : databasePath_(std::move(databasePath)) {
    loadPersistentState();
    server_.setPacketHandler([this](const ProtocolPacket& packet) {
        return handlePacket(packet);
    });
}

bool ConnectionManager::start(std::uint16_t port) {
    return server_.start(port);
}

void ConnectionManager::stop() {
    server_.stop();
}

bool ConnectionManager::isRunning() const {
    return server_.isRunning();
}

bool ConnectionManager::forwardPacket(const ProtocolPacket& packet) {
    std::lock_guard lock(mutex_);
    if (!server_.isRunning() || packet.receiverId.empty()) {
        return false;
    }

    messageQueues_[packet.receiverId].push_back(packet);
    encryptedArchive_.push_back(packet);
    saveEncryptedMessage(packet);
    return true;
}

bool ConnectionManager::exchangePublicKey(const std::string& userLogin, const std::string& publicKey) {
    std::lock_guard lock(mutex_);
    const auto user = users_.find(userLogin);
    if (user == users_.end()) {
        return false;
    }
    user->second.publicKey = publicKey;
    saveUser(userLogin, user->second);
    return true;
}

ProtocolPacket ConnectionManager::makeResponse(
    const ProtocolPacket& request,
    const std::string& command,
    const std::string& payload
) const {
    return ProtocolPacket{
        request.messageId.empty() ? makeMessageId() : request.messageId,
        command,
        "server",
        request.senderId,
        payload,
        nowTimestamp(),
        false
    };
}

bool ConnectionManager::credentialsMatch(const std::string& login, const std::string& password) const {
    const auto user = users_.find(login);
    if (user == users_.end()) {
        return false;
    }
    return sha256Hex(user->second.salt + password) == user->second.passwordHash;
}

std::optional<std::string> ConnectionManager::authenticatedPayload(const ProtocolPacket& packet) const {
    const auto [token, body] = splitTokenPayload(packet.payload);
    const auto session = sessions_.find(token);
    if (session == sessions_.end() || session->second != packet.senderId) {
        return std::nullopt;
    }
    return body;
}

std::optional<ProtocolPacket> ConnectionManager::handlePacket(const ProtocolPacket& packet) {
    std::lock_guard lock(mutex_);
    const auto& command = packet.command;

    if (command == "REGISTER") {
        if (packet.senderId.empty() || packet.payload.empty()) {
            return makeResponse(packet, "ERROR", "login and password are required");
        }
        if (users_.contains(packet.senderId)) {
            return makeResponse(packet, "ERROR", "user already exists");
        }

        const auto salt = randomHex(16);
        auto record = UserRecord{salt, sha256Hex(salt + packet.payload), {}};
        users_.emplace(packet.senderId, record);
        saveUser(packet.senderId, record);
        Logger::info("Registered user: " + packet.senderId);
        return makeResponse(packet, "OK", "registered");
    }

    if (command == "LOGIN") {
        if (!credentialsMatch(packet.senderId, packet.payload)) {
            return makeResponse(packet, "ERROR", "invalid login or password");
        }
        const auto token = randomHex(24);
        sessions_[token] = packet.senderId;
        return makeResponse(packet, "OK", token);
    }

    if (command == "ADD_CONTACT") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        if (!users_.contains(packet.senderId) || !users_.contains(packet.receiverId)) {
            return makeResponse(packet, "ERROR", "unknown user");
        }
        if (packet.senderId == packet.receiverId) {
            return makeResponse(packet, "ERROR", "cannot add yourself");
        }
        contacts_[packet.senderId].insert(packet.receiverId);
        saveContact(packet.senderId, packet.receiverId);
        return makeResponse(packet, "OK", "contact added");
    }

    if (command == "DELETE_CONTACT") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        contacts_[packet.senderId].erase(packet.receiverId);
        deletePersistentContact(packet.senderId, packet.receiverId);
        return makeResponse(packet, "OK", "contact deleted");
    }

    if (command == "FIND_CONTACT") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        if (!contacts_[packet.senderId].contains(packet.receiverId)) {
            return makeResponse(packet, "ERROR", "contact not found");
        }
        const auto user = users_.find(packet.receiverId);
        if (user == users_.end()) {
            return makeResponse(packet, "ERROR", "contact not found");
        }
        return makeResponse(packet, "CONTACT", packet.receiverId + "\n" + user->second.publicKey);
    }

    if (command == "UPLOAD_KEY") {
        const auto body = authenticatedPayload(packet);
        if (!body) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        const auto user = users_.find(packet.senderId);
        if (user == users_.end()) {
            return makeResponse(packet, "ERROR", "user not found");
        }
        user->second.publicKey = *body;
        saveUser(packet.senderId, user->second);
        return makeResponse(packet, "OK", "public key uploaded");
    }

    if (command == "GET_KEY") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        if (!contacts_[packet.senderId].contains(packet.receiverId)) {
            return makeResponse(packet, "ERROR", "contact not found");
        }
        const auto user = users_.find(packet.receiverId);
        if (user == users_.end() || user->second.publicKey.empty()) {
            return makeResponse(packet, "ERROR", "public key not found");
        }
        return makeResponse(packet, "PUBLIC_KEY", user->second.publicKey);
    }

    if (command == "LIST_CONTACTS") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }

        std::ostringstream out;
        bool first = true;
        for (const auto& contactLogin : contacts_[packet.senderId]) {
            const auto user = users_.find(contactLogin);
            if (user == users_.end()) {
                continue;
            }
            if (!first) {
                out << '\n';
            }
            first = false;
            out << contactLogin << '\t' << user->second.publicKey;
        }
        return makeResponse(packet, "CONTACT_LIST", out.str());
    }

    if (command == "SEND") {
        const auto body = authenticatedPayload(packet);
        if (!body) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        if (!users_.contains(packet.senderId) || !users_.contains(packet.receiverId)) {
            return makeResponse(packet, "ERROR", "sender or receiver not found");
        }
        if (!contacts_[packet.senderId].contains(packet.receiverId)) {
            return makeResponse(packet, "ERROR", "receiver is not in contact list");
        }
        messageQueues_[packet.receiverId].push_back(ProtocolPacket{
            packet.messageId.empty() ? makeMessageId() : packet.messageId,
            "MESSAGE",
            packet.senderId,
            packet.receiverId,
            *body,
            packet.timestamp.empty() ? nowTimestamp() : packet.timestamp,
            packet.encrypted
        });
        encryptedArchive_.push_back(messageQueues_[packet.receiverId].back());
        saveEncryptedMessage(messageQueues_[packet.receiverId].back());
        return makeResponse(packet, "OK", "message queued");
    }

    if (command == "POLL") {
        if (!authenticatedPayload(packet)) {
            return makeResponse(packet, "ERROR", "authentication required");
        }
        auto& queue = messageQueues_[packet.senderId];
        if (queue.empty()) {
            return makeResponse(packet, "NO_MESSAGE", "");
        }

        auto message = queue.front();
        queue.pop_front();
        return message;
    }

    return makeResponse(packet, "ERROR", "unknown command");
}

void ConnectionManager::loadPersistentState() {
    sqlite3* database = openServerDatabase(databasePath_);
    if (database == nullptr) {
        return;
    }

    sqlite3_stmt* statement = nullptr;
    if (sqlite3_prepare_v2(database, "SELECT login, salt, password_hash, public_key FROM users", -1, &statement, nullptr) == SQLITE_OK) {
        while (sqlite3_step(statement) == SQLITE_ROW) {
            users_[reinterpret_cast<const char*>(sqlite3_column_text(statement, 0))] = UserRecord{
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 2)),
                reinterpret_cast<const char*>(sqlite3_column_text(statement, 3))
            };
        }
    }
    sqlite3_finalize(statement);

    statement = nullptr;
    if (sqlite3_prepare_v2(database, "SELECT owner_login, contact_login FROM contacts", -1, &statement, nullptr) == SQLITE_OK) {
        while (sqlite3_step(statement) == SQLITE_ROW) {
            contacts_[reinterpret_cast<const char*>(sqlite3_column_text(statement, 0))]
                .insert(reinterpret_cast<const char*>(sqlite3_column_text(statement, 1)));
        }
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
}

void ConnectionManager::saveUser(const std::string& login, const UserRecord& user) const {
    sqlite3* database = openServerDatabase(databasePath_);
    if (database == nullptr) {
        return;
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT OR REPLACE INTO users(login, salt, password_hash, public_key) "
        "VALUES(?, ?, ?, ?)";
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, login.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, user.salt.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 3, user.passwordHash.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 4, user.publicKey.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
}

void ConnectionManager::saveContact(const std::string& ownerLogin, const std::string& contactLogin) const {
    sqlite3* database = openServerDatabase(databasePath_);
    if (database == nullptr) {
        return;
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql = "INSERT OR REPLACE INTO contacts(owner_login, contact_login) VALUES(?, ?)";
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, contactLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
}

void ConnectionManager::deletePersistentContact(const std::string& ownerLogin, const std::string& contactLogin) const {
    sqlite3* database = openServerDatabase(databasePath_);
    if (database == nullptr) {
        return;
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql = "DELETE FROM contacts WHERE owner_login = ? AND contact_login = ?";
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, ownerLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, contactLogin.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
}

void ConnectionManager::saveEncryptedMessage(const ProtocolPacket& packet) const {
    sqlite3* database = openServerDatabase(databasePath_);
    if (database == nullptr) {
        return;
    }
    sqlite3_stmt* statement = nullptr;
    const char* sql =
        "INSERT OR REPLACE INTO encrypted_messages("
        "message_id, command, sender_id, receiver_id, payload, timestamp, encrypted"
        ") VALUES(?, ?, ?, ?, ?, ?, ?)";
    if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, packet.messageId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 2, packet.command.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 3, packet.senderId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 4, packet.receiverId.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 5, packet.payload.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(statement, 6, packet.timestamp.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(statement, 7, packet.encrypted ? 1 : 0);
        sqlite3_step(statement);
    }
    sqlite3_finalize(statement);
    sqlite3_close(database);
}

}
