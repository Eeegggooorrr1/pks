#include "common/Protocol.hpp"

namespace chat {

std::string ProtocolPacket::serialize() const {
    return command;
}

std::optional<ProtocolPacket> ProtocolPacket::deserialize(const std::string& raw) {
    if (raw.empty()) {
        return std::nullopt;
    }

    ProtocolPacket packet;
    packet.command = raw;
    return packet;
}

}
