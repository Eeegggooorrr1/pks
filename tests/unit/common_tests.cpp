#include <catch2/catch_test_macros.hpp>

#include "common/Encoding.hpp"
#include "common/Logger.hpp"
#include "common/Protocol.hpp"

TEST_CASE("Encoding utilities cover special input variants", "[common][encoding]") {
    REQUIRE(chat::percentDecode(chat::percentEncode("plain")) == "plain");
    REQUIRE(chat::percentDecode(chat::percentEncode("a|b\nc% d")) == "a|b\nc% d");
    REQUIRE(chat::percentDecode("%7C%0A%25") == "|\n%");
    REQUIRE(chat::percentDecode("bad%XXvalue") == "bad%XXvalue");
    REQUIRE(chat::base64Decode(chat::base64Encode("hello")) == "hello");
    const std::string binary{"\0\1\2", 3};
    REQUIRE(chat::base64Decode(chat::base64Encode(binary)) == binary);
    REQUIRE(chat::base64Decode("!!!!") == "");
    REQUIRE(chat::sha256Hex("password").size() == 64);
    REQUIRE(chat::sha256Hex("password") == chat::sha256Hex("password"));
    REQUIRE(chat::sha256Hex("password") != chat::sha256Hex("Password"));
    REQUIRE(chat::randomHex(8).size() == 16);
    REQUIRE(chat::randomHex(8) != chat::randomHex(8));
    REQUIRE(!chat::nowTimestamp().empty());
    REQUIRE(chat::makeMessageId().find('-') != std::string::npos);
}

TEST_CASE("Encoding utilities handle boundaries and deterministic conversions", "[common][encoding]") {
    REQUIRE(chat::percentEncode("AZaz09-_.~") == "AZaz09-_.~");
    REQUIRE(chat::percentEncode(" ") == "%20");
    REQUIRE(chat::percentDecode("%") == "%");
    REQUIRE(chat::percentDecode("%2") == "%2");
    REQUIRE(chat::base64Encode("") == "");
    REQUIRE(chat::base64Decode("") == "");
    REQUIRE(chat::base64Decode(chat::base64Encode("abcde")) == "abcde");
    REQUIRE(chat::randomHex(0) == "");
    REQUIRE(chat::sha256Hex("") == chat::sha256Hex(""));
}

TEST_CASE("ProtocolPacket serializes and rejects malformed packets", "[common][protocol]") {
    chat::ProtocolPacket emptyFields{"id", "PING", "", "", "", "100", false};
    const auto parsedEmpty = chat::ProtocolPacket::deserialize(emptyFields.serialize());
    REQUIRE(parsedEmpty.has_value());
    REQUIRE(parsedEmpty->command == "PING");
    REQUIRE_FALSE(parsedEmpty->encrypted);

    chat::ProtocolPacket special{"m|1", "SEND", "alice", "bob", "line1\nline2|%", "200", true};
    const auto parsedSpecial = chat::ProtocolPacket::deserialize(special.serialize());
    REQUIRE(parsedSpecial.has_value());
    REQUIRE(parsedSpecial->messageId == special.messageId);
    REQUIRE(parsedSpecial->payload == special.payload);
    REQUIRE(parsedSpecial->encrypted);

    chat::ProtocolPacket unicode{"id", "MSG", "егор", "bob", "привет", "300", false};
    const auto parsedUnicode = chat::ProtocolPacket::deserialize(unicode.serialize());
    REQUIRE(parsedUnicode.has_value());
    REQUIRE(parsedUnicode->senderId == "егор");
    REQUIRE(parsedUnicode->payload == "привет");

    REQUIRE_FALSE(chat::ProtocolPacket::deserialize("").has_value());
    REQUIRE_FALSE(chat::ProtocolPacket::deserialize("only-command").has_value());
    REQUIRE_FALSE(chat::ProtocolPacket::deserialize("a|b|c|d|e|f").has_value());
    REQUIRE_FALSE(chat::ProtocolPacket::deserialize("a|b|c|d|e|f|g|h").has_value());
}

TEST_CASE("ProtocolPacket preserves every field independently", "[common][protocol]") {
    chat::ProtocolPacket packet{"id", "COMMAND", "sender", "receiver", "payload", "time", false};
    const auto parsed = chat::ProtocolPacket::deserialize(packet.serialize());
    REQUIRE(parsed.has_value());
    REQUIRE(parsed->messageId == "id");
    REQUIRE(parsed->command == "COMMAND");
    REQUIRE(parsed->senderId == "sender");
    REQUIRE(parsed->receiverId == "receiver");
    REQUIRE(parsed->payload == "payload");
    REQUIRE(parsed->timestamp == "time");
    REQUIRE_FALSE(parsed->encrypted);

    const auto rawTrue = chat::ProtocolPacket{"id", "C", "s", "r", "p", "t", true}.serialize();
    REQUIRE(chat::ProtocolPacket::deserialize(rawTrue)->encrypted);

    const auto rawFalse = "id|C|s|r|p|t|true";
    REQUIRE_FALSE(chat::ProtocolPacket::deserialize(rawFalse)->encrypted);
}

TEST_CASE("Logger records levels and can be cleared", "[common][logger]") {
    chat::Logger::clear();
    REQUIRE(chat::Logger::entries().empty());

    chat::Logger::info("started");
    REQUIRE(chat::Logger::entries().size() == 1);
    REQUIRE(chat::Logger::entries().front().find("[INFO] started") != std::string::npos);

    chat::Logger::warn("careful");
    chat::Logger::error("failed");
    REQUIRE(chat::Logger::entries().size() == 3);
    REQUIRE(chat::Logger::entries()[1].find("[WARN] careful") != std::string::npos);
    REQUIRE(chat::Logger::entries()[2].find("[ERROR] failed") != std::string::npos);

    const auto copy = chat::Logger::entries();
    REQUIRE(copy.size() == 3);
    chat::Logger::clear();
    REQUIRE(chat::Logger::entries().empty());
}

TEST_CASE("Logger preserves insertion order and supports repeated clear", "[common][logger]") {
    chat::Logger::clear();
    chat::Logger::clear();
    REQUIRE(chat::Logger::entries().empty());

    chat::Logger::info("first");
    chat::Logger::info("second");
    chat::Logger::warn("");
    const auto entries = chat::Logger::entries();
    REQUIRE(entries.size() == 3);
    REQUIRE(entries[0].find("first") != std::string::npos);
    REQUIRE(entries[1].find("second") != std::string::npos);
    REQUIRE(entries[2].find("[WARN] ") != std::string::npos);

    chat::Logger::clear();
}
