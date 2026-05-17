#pragma once

#include "common/Protocol.hpp"
#include "network/TcpServer.hpp"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace chat {

class ConnectionManager {
public:
    ConnectionManager();
    explicit ConnectionManager(std::filesystem::path databasePath);

    [[nodiscard]] bool start(std::uint16_t port);
    void stop();
    [[nodiscard]] bool isRunning() const;

    [[nodiscard]] bool forwardPacket(const ProtocolPacket& packet);
    [[nodiscard]] bool exchangePublicKey(const std::string& userLogin, const std::string& publicKey);

private:
    struct UserRecord {
        std::string salt;
        std::string passwordHash;
        std::string publicKey;
    };

    [[nodiscard]] std::optional<ProtocolPacket> handlePacket(const ProtocolPacket& packet);
    [[nodiscard]] ProtocolPacket makeResponse(
        const ProtocolPacket& request,
        const std::string& command,
        const std::string& payload
    ) const;
    [[nodiscard]] bool credentialsMatch(const std::string& login, const std::string& password) const;
    [[nodiscard]] std::optional<std::string> authenticatedPayload(const ProtocolPacket& packet) const;
    void loadPersistentState();
    void saveUser(const std::string& login, const UserRecord& user) const;
    void saveContact(const std::string& ownerLogin, const std::string& contactLogin) const;
    void deletePersistentContact(const std::string& ownerLogin, const std::string& contactLogin) const;
    void saveEncryptedMessage(const ProtocolPacket& packet) const;

    TcpServer server_;
    mutable std::mutex mutex_;
    std::unordered_map<std::string, UserRecord> users_;
    std::unordered_map<std::string, std::unordered_set<std::string>> contacts_;
    std::unordered_map<std::string, std::deque<ProtocolPacket>> messageQueues_;
    std::unordered_map<std::string, std::string> sessions_;
    std::vector<ProtocolPacket> encryptedArchive_;
    std::filesystem::path databasePath_;
};

}
