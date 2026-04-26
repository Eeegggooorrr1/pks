#include "server/ServerApp.hpp"

#include <iostream>

namespace chat {

ServerApp::ServerApp() = default;

void ServerApp::run() {
    Logger::info("Server application started");
    std::cout << "Server application started\n";
}

bool ServerApp::startServer(std::uint16_t port) {
    return connectionManager_.start(port);
}

void ServerApp::stopServer() {
    connectionManager_.stop();
}

std::vector<std::string> ServerApp::viewLogs() const {
    return Logger::entries();
}

bool ServerApp::storeEncryptedMessage(const Message& message) {
    (void)message;
    return connectionManager_.isRunning();
}

bool ServerApp::routeMessage(const ProtocolPacket& packet) {
    return connectionManager_.forwardPacket(packet);
}

bool ServerApp::exchangePublicKey(const std::string& userLogin, const std::string& publicKey) {
    return connectionManager_.exchangePublicKey(userLogin, publicKey);
}

}
