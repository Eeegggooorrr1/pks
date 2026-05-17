#include "server/ServerApp.hpp"

#include <iostream>
#include <string>

namespace chat {

ServerApp::ServerApp() = default;

void ServerApp::run() {
    Logger::info("Server application started");
    std::cout << "Port [5555]: ";
    std::string rawPort;
    std::getline(std::cin, rawPort);
    const auto port = rawPort.empty() ? 5555 : static_cast<std::uint16_t>(std::stoi(rawPort));

    if (!startServer(port)) {
        std::cout << "Cannot start server\n";
        return;
    }

    std::cout << "Server is listening on port " << port << ". Commands: logs, exit.\n";
    for (std::string command; std::getline(std::cin, command);) {
        if (command == "exit" || command == "0") {
            break;
        }
        if (command == "logs") {
            for (const auto& entry : viewLogs()) {
                std::cout << entry << '\n';
            }
        } else if (!command.empty()) {
            std::cout << "Unknown command. Available: logs, exit.\n";
        }
        std::cout << "> ";
    }
    stopServer();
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
    if (!message.encrypted) {
        return false;
    }
    return connectionManager_.forwardPacket(ProtocolPacket{
        message.messageId,
        "MESSAGE",
        message.senderId,
        message.receiverId,
        message.text,
        message.timestamp,
        true
    });
}

bool ServerApp::routeMessage(const ProtocolPacket& packet) {
    return connectionManager_.forwardPacket(packet);
}

bool ServerApp::exchangePublicKey(const std::string& userLogin, const std::string& publicKey) {
    return connectionManager_.exchangePublicKey(userLogin, publicKey);
}

}
