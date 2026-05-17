#include <catch2/catch_test_macros.hpp>

#include "network/TcpClient.hpp"
#include "network/TcpServer.hpp"
#include "tests/test_helpers.hpp"

#include <chrono>
#include <thread>

TEST_CASE("TcpServer starts stops and reports state", "[network][server]") {
    chat::TcpServer server;
    const auto port = test_support::nextPort();

    REQUIRE_FALSE(server.isRunning());
    REQUIRE(server.start(port));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(server.isRunning());
    REQUIRE(server.start(port));
    server.stop();
    REQUIRE_FALSE(server.isRunning());
    server.stop();
    REQUIRE_FALSE(server.isRunning());
}

TEST_CASE("TcpClient and TcpServer exchange protocol packets", "[network][client]") {
    chat::TcpServer server;
    server.setPacketHandler([](const chat::ProtocolPacket& packet) {
        return chat::ProtocolPacket{
            packet.messageId,
            "ECHO_" + packet.command,
            packet.receiverId,
            packet.senderId,
            packet.payload,
            packet.timestamp,
            packet.encrypted
        };
    });
    const auto port = test_support::nextPort();
    REQUIRE(server.start(port));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    chat::TcpClient client;
    REQUIRE_FALSE(client.isConnected());
    REQUIRE(client.connect("127.0.0.1", port));
    REQUIRE(client.isConnected());

    auto response = test_support::request(client, test_support::packet("PING", "alice", "server", "hello"));
    REQUIRE(response.command == "ECHO_PING");
    REQUIRE(response.payload == "hello");

    response = test_support::request(client, test_support::packet("SPECIAL", "a", "b", "x|y\nz", true));
    REQUIRE(response.command == "ECHO_SPECIAL");
    REQUIRE(response.payload == "x|y\nz");
    REQUIRE(response.encrypted);

    client.disconnect();
    REQUIRE_FALSE(client.isConnected());
    REQUIRE_FALSE(client.sendPacket(test_support::packet("AFTER_CLOSE", "a", "b", "")));

    chat::TcpClient badClient;
    REQUIRE_FALSE(badClient.connect("127.0.0.1", test_support::nextPort()));

    server.stop();
}

TEST_CASE("TcpServer supports multiple clients on one port", "[network][server]") {
    chat::TcpServer server;
    server.setPacketHandler([](const chat::ProtocolPacket& packet) {
        return chat::ProtocolPacket{packet.messageId, "OK", "server", packet.senderId, packet.payload, packet.timestamp, false};
    });
    const auto port = test_support::nextPort();
    REQUIRE(server.start(port));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    chat::TcpClient first;
    chat::TcpClient second;
    REQUIRE(first.connect("127.0.0.1", port));
    REQUIRE(second.connect("127.0.0.1", port));
    REQUIRE(test_support::request(first, test_support::packet("PING", "first", "", "one")).payload == "one");
    REQUIRE(test_support::request(second, test_support::packet("PING", "second", "", "two")).payload == "two");

    first.disconnect();
    second.disconnect();
    server.stop();
}

TEST_CASE("TcpServer can accept packets without producing responses", "[network][server]") {
    chat::TcpServer server;
    bool handled = false;
    server.setPacketHandler([&handled](const chat::ProtocolPacket& packet) -> std::optional<chat::ProtocolPacket> {
        handled = packet.command == "STORE_ONLY";
        return std::nullopt;
    });
    const auto port = test_support::nextPort();
    REQUIRE(server.start(port));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    chat::TcpClient client;
    REQUIRE(client.connect("127.0.0.1", port));
    REQUIRE(client.sendPacket(test_support::packet("STORE_ONLY", "alice", "", "payload")));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    REQUIRE(handled);

    client.disconnect();
    server.stop();
}
