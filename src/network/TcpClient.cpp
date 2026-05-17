#include "network/TcpClient.hpp"

#include <array>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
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
#else
using NativeSocket = int;
constexpr NativeSocket kInvalidSocket = -1;

bool ensureSocketsReady() {
    return true;
}

void closeSocket(NativeSocket socket) {
    close(socket);
}
#endif

NativeSocket toNative(std::intptr_t socket) {
    return static_cast<NativeSocket>(socket);
}

}

TcpClient::~TcpClient() {
    disconnect();
}

bool TcpClient::connect(const std::string& host, std::uint16_t port) {
    disconnect();
    if (!ensureSocketsReady()) {
        return false;
    }

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    const auto portText = std::to_string(port);
    if (getaddrinfo(host.c_str(), portText.c_str(), &hints, &result) != 0) {
        return false;
    }

    for (addrinfo* current = result; current != nullptr; current = current->ai_next) {
        const auto candidate = socket(current->ai_family, current->ai_socktype, current->ai_protocol);
        if (candidate == kInvalidSocket) {
            continue;
        }

        if (::connect(candidate, current->ai_addr, static_cast<int>(current->ai_addrlen)) == 0) {
            socket_ = static_cast<std::intptr_t>(candidate);
            connected_ = true;
            break;
        }

        closeSocket(candidate);
    }

    freeaddrinfo(result);
    return connected_;
}

void TcpClient::disconnect() {
    if (socket_ != -1) {
#ifdef _WIN32
        shutdown(toNative(socket_), SD_BOTH);
#else
        shutdown(toNative(socket_), SHUT_RDWR);
#endif
        closeSocket(toNative(socket_));
    }
    socket_ = -1;
    receiveBuffer_.clear();
    connected_ = false;
}

bool TcpClient::isConnected() const {
    return connected_;
}

bool TcpClient::sendPacket(const ProtocolPacket& packet) {
    if (!connected_) {
        return false;
    }

    const auto raw = packet.serialize() + "\n";
    std::size_t sent = 0;
    while (sent < raw.size()) {
        const auto result = send(
            toNative(socket_),
            raw.data() + sent,
            static_cast<int>(raw.size() - sent),
            0
        );
        if (result <= 0) {
            disconnect();
            return false;
        }
        sent += static_cast<std::size_t>(result);
    }
    return true;
}

std::optional<ProtocolPacket> TcpClient::receivePacket() {
    if (!connected_) {
        return std::nullopt;
    }

    while (true) {
        const auto newline = receiveBuffer_.find('\n');
        if (newline != std::string::npos) {
            auto line = receiveBuffer_.substr(0, newline);
            receiveBuffer_.erase(0, newline + 1);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return ProtocolPacket::deserialize(line);
        }

        std::array<char, 4096> buffer{};
        const auto result = recv(toNative(socket_), buffer.data(), static_cast<int>(buffer.size()), 0);
        if (result <= 0) {
            disconnect();
            return std::nullopt;
        }
        receiveBuffer_.append(buffer.data(), static_cast<std::size_t>(result));
    }
}

}
