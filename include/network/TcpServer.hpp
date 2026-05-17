#pragma once

#include "common/Protocol.hpp"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace chat {

class TcpServer {
public:
    using PacketHandler = std::function<std::optional<ProtocolPacket>(const ProtocolPacket&)>;

    ~TcpServer();

    void setPacketHandler(PacketHandler handler);
    bool start(std::uint16_t port);
    void stop();
    [[nodiscard]] bool isRunning() const;

private:
    void acceptLoop(std::uint16_t port);
    void clientLoop(std::intptr_t clientSocket);

    std::atomic_bool running_{false};
    std::intptr_t listenSocket_{-1};
    PacketHandler packetHandler_;
    std::thread acceptThread_;
    std::vector<std::thread> clientThreads_;
    std::vector<std::intptr_t> clientSockets_;
    mutable std::mutex mutex_;
};

}
