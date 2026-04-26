#pragma once

#include "common/Logger.hpp"
#include "common/Protocol.hpp"
#include "common/Types.hpp"
#include "server/ConnectionManager.hpp"

#include <string>
#include <vector>

namespace chat {

class ServerApp {
public:
    ServerApp();

    void run();

    [[nodiscard]] bool startServer(std::uint16_t port);
    void stopServer();
    [[nodiscard]] std::vector<std::string> viewLogs() const;

    [[nodiscard]] bool storeEncryptedMessage(const Message& message);
    [[nodiscard]] bool routeMessage(const ProtocolPacket& packet);
    [[nodiscard]] bool exchangePublicKey(const std::string& userLogin, const std::string& publicKey);

private:
    ConnectionManager connectionManager_;
};

}