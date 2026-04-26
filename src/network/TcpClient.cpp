#include "network/TcpClient.hpp"

namespace chat {

bool TcpClient::connect(const std::string& host, std::uint16_t port) {
    (void)host;
    (void)port;
    connected_ = true;
    return connected_;
}

void TcpClient::disconnect() {
    connected_ = false;
}

bool TcpClient::isConnected() const {
    return connected_;
}

bool TcpClient::sendPacket(const ProtocolPacket& packet) {
    (void)packet;
    return connected_;
}

std::optional<ProtocolPacket> TcpClient::receivePacket() {
    return std::nullopt;
}

}
