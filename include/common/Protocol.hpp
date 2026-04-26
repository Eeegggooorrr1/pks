#pragma once

#include <optional>
#include <string>

namespace chat {

struct ProtocolPacket {
    std::string messageId;
    std::string command;
    std::string senderId;
    std::string receiverId;
    std::string payload;
    std::string timestamp;
    bool encrypted{false};

    [[nodiscard]] std::string serialize() const;
    [[nodiscard]] static std::optional<ProtocolPacket> deserialize(const std::string& raw);
};

}
