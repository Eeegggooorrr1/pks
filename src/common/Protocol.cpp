#include "common/Protocol.hpp"

#include "common/Encoding.hpp"

#include <array>
#include <sstream>
#include <vector>

namespace chat {

std::string ProtocolPacket::serialize() const {
    const std::array<std::string, 7> fields{
        messageId,
        command,
        senderId,
        receiverId,
        payload,
        timestamp,
        encrypted ? "1" : "0"
    };

    std::ostringstream out;
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i != 0) {
            out << '|';
        }
        out << percentEncode(fields[i]);
    }
    return out.str();
}

std::optional<ProtocolPacket> ProtocolPacket::deserialize(const std::string& raw) {
    if (raw.empty()) {
        return std::nullopt;
    }

    std::vector<std::string> fields;
    std::string current;
    std::istringstream input(raw);
    while (std::getline(input, current, '|')) {
        fields.push_back(percentDecode(current));
    }

    if (fields.size() != 7) {
        return std::nullopt;
    }

    ProtocolPacket packet;
    packet.messageId = fields[0];
    packet.command = fields[1];
    packet.senderId = fields[2];
    packet.receiverId = fields[3];
    packet.payload = fields[4];
    packet.timestamp = fields[5];
    packet.encrypted = fields[6] == "1";
    return packet;
}

}
