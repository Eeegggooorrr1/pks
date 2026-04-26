#pragma once

#include "common/Protocol.hpp"
#include "network/TcpServer.hpp"

#include <cstdint>
#include <string>

namespace chat {

class ConnectionManager {
public:
    ConnectionManager();

    [[nodiscard]] bool start(std::uint16_t port);
    void stop();
    [[nodiscard]] bool isRunning() const;

    [[nodiscard]] bool forwardPacket(const ProtocolPacket& packet);
    [[nodiscard]] bool exchangePublicKey(const std::string& userLogin, const std::string& publicKey);

private:
    TcpServer server_;
};

}
