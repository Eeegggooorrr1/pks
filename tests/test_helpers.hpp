#pragma once

#include "common/Encoding.hpp"
#include "common/Protocol.hpp"
#include "crypto/CryptoService.hpp"
#include "network/TcpClient.hpp"
#include "server/ConnectionManager.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <thread>

namespace test_support {

inline std::uint16_t nextPort() {
    static std::uint16_t port = static_cast<std::uint16_t>(30000 + (std::stoul(chat::randomHex(2), nullptr, 16) % 20000));
    return port++;
}

inline std::string uniqueName(const std::string& prefix) {
    return prefix + "_" + chat::randomHex(4);
}

inline chat::ProtocolPacket packet(
    const std::string& command,
    const std::string& sender,
    const std::string& receiver,
    const std::string& payload,
    bool encrypted = false
) {
    return chat::ProtocolPacket{
        chat::makeMessageId(),
        command,
        sender,
        receiver,
        payload,
        chat::nowTimestamp(),
        encrypted
    };
}

inline std::string auth(const std::string& token, const std::string& body = {}) {
    return token + "\n" + body;
}

inline chat::ProtocolPacket request(chat::TcpClient& client, const chat::ProtocolPacket& packet) {
    if (!client.sendPacket(packet)) {
        return {};
    }
    return client.receivePacket().value_or(chat::ProtocolPacket{});
}

inline std::filesystem::path tempPath(const std::string& name) {
    auto path = std::filesystem::temp_directory_path() / ("secure-chat-" + name + "-" + chat::randomHex(4));
    std::filesystem::create_directories(path);
    return path;
}

class TempDirectory {
public:
    explicit TempDirectory(const std::string& name)
        : path_(tempPath(name)) {}

    TempDirectory(const TempDirectory&) = delete;
    TempDirectory& operator=(const TempDirectory&) = delete;

    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    [[nodiscard]] const std::filesystem::path& path() const {
        return path_;
    }

    [[nodiscard]] std::filesystem::path operator/(const std::filesystem::path& child) const {
        return path_ / child;
    }

private:
    std::filesystem::path path_;
};

class RunningServer {
public:
    RunningServer()
        : dataDirectory_("server"),
          manager_(dataDirectory_ / "chat.sqlite"),
          port_(nextPort()) {
        started_ = manager_.start(port_);
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }

    ~RunningServer() {
        manager_.stop();
    }

    [[nodiscard]] bool started() const {
        return started_;
    }

    [[nodiscard]] std::uint16_t port() const {
        return port_;
    }

    [[nodiscard]] chat::ConnectionManager& manager() {
        return manager_;
    }

private:
    TempDirectory dataDirectory_;
    chat::ConnectionManager manager_;
    std::uint16_t port_;
    bool started_{false};
};

}
