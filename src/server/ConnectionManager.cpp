#include "server/ConnectionManager.hpp"

namespace chat {

ConnectionManager::ConnectionManager() = default;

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
    (void)packet;
    return server_.isRunning();
}

bool ConnectionManager::exchangePublicKey(const std::string& userLogin, const std::string& publicKey) {
    (void)userLogin;
    (void)publicKey;
    return server_.isRunning();
}

}
