#pragma once

#include "common/Protocol.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace chat {

class TcpClient {
public:
    bool connect(const std::string& host, std::uint16_t port);
    void disconnect();
    [[nodiscard]] bool isConnected() const;

    [[nodiscard]] bool sendPacket(const ProtocolPacket& packet);
    [[nodiscard]] std::optional<ProtocolPacket> receivePacket();

private:
    bool connected_{false};
};

}
