#include "network/TcpServer.hpp"

#include "common/Logger.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace chat {
namespace {

#ifdef _WIN32
using NativeSocket = SOCKET;
constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;

bool ensureSocketsReady() {
    static const bool ready = [] {
        WSADATA data{};
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ready;
}

void closeSocket(NativeSocket socket) {
    closesocket(socket);
}

void shutdownSocket(NativeSocket socket) {
    shutdown(socket, SD_BOTH);
}
#else
using NativeSocket = int;
constexpr NativeSocket kInvalidSocket = -1;

bool ensureSocketsReady() {
    return true;
}

void closeSocket(NativeSocket socket) {
    close(socket);
}

void shutdownSocket(NativeSocket socket) {
    shutdown(socket, SHUT_RDWR);
}
#endif

NativeSocket toNative(std::intptr_t socket) {
    return static_cast<NativeSocket>(socket);
}

bool sendLine(NativeSocket socket, const std::string& line) {
    std::size_t sent = 0;
    while (sent < line.size()) {
        const auto result = send(socket, line.data() + sent, static_cast<int>(line.size() - sent), 0);
        if (result <= 0) {
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

}

TcpServer::~TcpServer() {
    stop();
}

void TcpServer::setPacketHandler(PacketHandler handler) {
    std::lock_guard lock(mutex_);
    packetHandler_ = std::move(handler);
}

bool TcpServer::start(std::uint16_t port) {
    if (running_) {
        return true;
    }

    if (!ensureSocketsReady()) {
        return false;
    }

    running_ = true;
    acceptThread_ = std::thread(&TcpServer::acceptLoop, this, port);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    if (!running_ && acceptThread_.joinable()) {
        acceptThread_.join();
    }
    return running_;
}

void TcpServer::stop() {
    running_.exchange(false);

    if (listenSocket_ != -1) {
        shutdownSocket(toNative(listenSocket_));
        closeSocket(toNative(listenSocket_));
        listenSocket_ = -1;
    }

    if (acceptThread_.joinable()) {
        acceptThread_.join();
    }

    std::vector<std::thread> clientThreads;
    std::vector<std::intptr_t> clientSockets;
    {
        std::lock_guard lock(mutex_);
        clientThreads = std::move(clientThreads_);
        clientThreads_.clear();
        clientSockets = clientSockets_;
    }

    for (const auto socket : clientSockets) {
        shutdownSocket(toNative(socket));
    }

    for (auto& thread : clientThreads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
}

void TcpServer::acceptLoop(std::uint16_t port) {
    const auto serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == kInvalidSocket) {
        running_ = false;
        return;
    }

    listenSocket_ = static_cast<std::intptr_t>(serverSocket);
    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (bind(serverSocket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        listen(serverSocket, SOMAXCONN) != 0) {
        Logger::error("Failed to bind TCP server socket");
        running_ = false;
        closeSocket(serverSocket);
        listenSocket_ = -1;
        return;
    }

    Logger::info("TCP server is listening");
    while (running_) {
        sockaddr_in clientAddress{};
#ifdef _WIN32
        int addressLength = sizeof(clientAddress);
#else
        socklen_t addressLength = sizeof(clientAddress);
#endif
        const auto clientSocket = accept(
            serverSocket,
            reinterpret_cast<sockaddr*>(&clientAddress),
            &addressLength
        );
        if (clientSocket == kInvalidSocket) {
            if (running_) {
                Logger::warn("TCP accept failed");
            }
            continue;
        }

        std::lock_guard lock(mutex_);
        clientSockets_.push_back(static_cast<std::intptr_t>(clientSocket));
        clientThreads_.emplace_back(&TcpServer::clientLoop, this, static_cast<std::intptr_t>(clientSocket));
    }

    closeSocket(serverSocket);
    listenSocket_ = -1;
}

void TcpServer::clientLoop(std::intptr_t clientSocketValue) {
    const auto clientSocket = toNative(clientSocketValue);
    std::string input;

    while (running_) {
        const auto newline = input.find('\n');
        if (newline != std::string::npos) {
            auto line = input.substr(0, newline);
            input.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            const auto packet = ProtocolPacket::deserialize(line);
            if (!packet) {
                continue;
            }

            PacketHandler handler;
            {
                std::lock_guard lock(mutex_);
                handler = packetHandler_;
            }

            if (handler) {
                const auto response = handler(*packet);
                if (response) {
                    if (!sendLine(clientSocket, response->serialize() + "\n")) {
                        break;
                    }
                }
            }
            continue;
        }

        std::array<char, 4096> buffer{};
        const auto received = recv(clientSocket, buffer.data(), static_cast<int>(buffer.size()), 0);
        if (received <= 0) {
            break;
        }
        input.append(buffer.data(), static_cast<std::size_t>(received));
    }

    shutdownSocket(clientSocket);
    closeSocket(clientSocket);

    std::lock_guard lock(mutex_);
    std::erase(clientSockets_, clientSocketValue);
}

bool TcpServer::isRunning() const {
    return running_;
}

}
