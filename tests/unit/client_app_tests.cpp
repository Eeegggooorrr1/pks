#include <catch2/catch_test_macros.hpp>

#include "client/ClientApp.hpp"
#include "tests/test_helpers.hpp"

#include <filesystem>

TEST_CASE("ClientApp handles account and contact operations through server", "[client]") {
    test_support::RunningServer server;
    REQUIRE(server.started());
    const test_support::TempDirectory dataDir("client-accounts");

    chat::ClientApp alice(dataDir / "alice");
    REQUIRE_FALSE(alice.connectToServer("127.0.0.1", test_support::nextPort()));
    REQUIRE(alice.connectToServer("127.0.0.1", server.port()));

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "client_alice_" + suffix;
    const auto bobName = "client_bob_" + suffix;

    REQUIRE(alice.registerUser({aliceName, "pass"}));
    REQUIRE_FALSE(alice.registerUser({aliceName, "pass"}));
    REQUIRE_FALSE(alice.loginUser({aliceName, "bad"}));
    REQUIRE(alice.loginUser({aliceName, "pass"}));

    REQUIRE_FALSE(alice.addContact("missing_" + suffix));
    REQUIRE_FALSE(alice.addContact(aliceName));

    chat::ClientApp bob(dataDir / "bob");
    REQUIRE(bob.connectToServer("127.0.0.1", server.port()));
    REQUIRE(bob.registerUser({bobName, "pass"}));
    REQUIRE(bob.loginUser({bobName, "pass"}));

    REQUIRE(alice.addContact(bobName));
    REQUIRE(alice.findContact(bobName).has_value());
    REQUIRE(alice.listContacts().size() == 1);
    REQUIRE(alice.listContacts().front().login == bobName);
    REQUIRE_FALSE(alice.findContact("nobody_" + suffix).has_value());

    REQUIRE(alice.deleteContact(bobName));
    REQUIRE_FALSE(alice.findContact(bobName).has_value());
    REQUIRE(alice.listContacts().empty());
    REQUIRE(alice.addContact(bobName));

    alice.disconnectFromServer();
    bob.disconnectFromServer();
}

TEST_CASE("ClientApp exposes contacts and handles disconnected operations", "[client]") {
    const test_support::TempDirectory dataDir("client-offline");
    chat::ClientApp offline(dataDir.path());
    REQUIRE(offline.listContacts().empty());
    REQUIRE_FALSE(offline.registerUser({"offline", "pass"}));
    REQUIRE_FALSE(offline.loginUser({"offline", "pass"}));
    REQUIRE_FALSE(offline.addContact("nobody"));
    REQUIRE_FALSE(offline.deleteContact("nobody"));
    REQUIRE_FALSE(offline.findContact("nobody").has_value());
    REQUIRE_FALSE(offline.sendMessage("nobody", "hello"));
    REQUIRE_FALSE(offline.receiveMessage().has_value());

    REQUIRE(offline.saveMessageToLocalHistory({"offline-local", "offline", "nobody", "saved", "1", false}));
    REQUIRE_FALSE(offline.viewHistory("nobody").empty());
}

TEST_CASE("ClientApp sends receives stores and exports messages", "[client][messages]") {
    test_support::RunningServer server;
    REQUIRE(server.started());

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "msg_alice_" + suffix;
    const auto bobName = "msg_bob_" + suffix;
    const test_support::TempDirectory dataDir("client-messages");

    chat::ClientApp alice(dataDir / "alice");
    chat::ClientApp bob(dataDir / "bob");
    REQUIRE(alice.connectToServer("127.0.0.1", server.port()));
    REQUIRE(bob.connectToServer("127.0.0.1", server.port()));
    REQUIRE(alice.registerUser({aliceName, "pass"}));
    REQUIRE(bob.registerUser({bobName, "pass"}));
    REQUIRE(alice.loginUser({aliceName, "pass"}));
    REQUIRE(bob.loginUser({bobName, "pass"}));
    REQUIRE(alice.addContact(bobName));

    alice.setEncryptionMode(chat::EncryptionMode::Symmetric);
    bob.setEncryptionMode(chat::EncryptionMode::Symmetric);
    REQUIRE(alice.sendMessage(bobName, "hello psk"));

    const auto incoming = bob.receiveMessage();
    REQUIRE(incoming.has_value());
    REQUIRE(incoming->text == "hello psk");
    REQUIRE(bob.receiveMessage() == std::nullopt);

    REQUIRE_FALSE(alice.sendMessage("missing_" + suffix, "no route"));
    REQUIRE(alice.saveMessageToLocalHistory({"local1", aliceName, bobName, "manual", "10", false}));
    REQUIRE_FALSE(alice.viewHistory(bobName).empty());

    const auto exportPath = std::filesystem::temp_directory_path() / ("secure-chat-client-export-" + suffix + ".csv");
    REQUIRE(alice.exportHistory(bobName, chat::ExportFormat::Csv, exportPath.string()));
    REQUIRE(std::filesystem::exists(exportPath));
    std::filesystem::remove(exportPath);

    alice.disconnectFromServer();
    bob.disconnectFromServer();
}

TEST_CASE("ClientApp fails gracefully in asymmetric mode when keys are missing", "[client][asymmetric]") {
    test_support::RunningServer server;
    REQUIRE(server.started());

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "rsa_alice_" + suffix;
    const auto bobName = "rsa_bob_" + suffix;
    const test_support::TempDirectory dataDir("client-asymmetric");

    chat::ClientApp alice(dataDir / "alice");
    chat::ClientApp bob(dataDir / "bob");
    REQUIRE(alice.connectToServer("127.0.0.1", server.port()));
    REQUIRE(bob.connectToServer("127.0.0.1", server.port()));
    REQUIRE(alice.registerUser({aliceName, "pass"}));
    REQUIRE(bob.registerUser({bobName, "pass"}));
    REQUIRE(alice.loginUser({aliceName, "pass"}));
    REQUIRE(bob.loginUser({bobName, "pass"}));
    REQUIRE(alice.addContact(bobName));

    alice.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    REQUIRE_FALSE(alice.sendMessage(bobName, "should fail without own keypair"));

    const auto keys = alice.generateKeyPair();
    REQUIRE(alice.uploadPublicKeyToServer(keys.publicKey));
    REQUIRE_FALSE(alice.sendMessage(bobName, "should fail without bob public key"));

    bob.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    const auto bobKeys = bob.generateKeyPair();
    REQUIRE(bob.uploadPublicKeyToServer(bobKeys.publicKey));
    REQUIRE(alice.sendMessage(bobName, "now works"));

    alice.disconnectFromServer();
    bob.disconnectFromServer();
}
