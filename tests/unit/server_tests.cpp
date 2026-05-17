#include <catch2/catch_test_macros.hpp>

#include "common/Logger.hpp"
#include "server/ServerApp.hpp"
#include "tests/test_helpers.hpp"

TEST_CASE("ConnectionManager enforces authentication and routes messages", "[server][connection-manager]") {
    test_support::RunningServer server;
    REQUIRE(server.started());

    chat::TcpClient alice;
    chat::TcpClient bob;
    REQUIRE(alice.connect("127.0.0.1", server.port()));
    REQUIRE(bob.connect("127.0.0.1", server.port()));

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "cm_alice_" + suffix;
    const auto bobName = "cm_bob_" + suffix;

    REQUIRE(test_support::request(alice, test_support::packet("REGISTER", aliceName, "", "pass")).command == "OK");
    REQUIRE(test_support::request(alice, test_support::packet("REGISTER", aliceName, "", "pass")).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("LOGIN", aliceName, "", "bad")).command == "ERROR");

    const auto aliceLogin = test_support::request(alice, test_support::packet("LOGIN", aliceName, "", "pass"));
    REQUIRE(aliceLogin.command == "OK");
    REQUIRE_FALSE(aliceLogin.payload.empty());
    const auto aliceToken = aliceLogin.payload;

    REQUIRE(test_support::request(bob, test_support::packet("REGISTER", bobName, "", "pass")).command == "OK");
    const auto bobLogin = test_support::request(bob, test_support::packet("LOGIN", bobName, "", "pass"));
    REQUIRE(bobLogin.command == "OK");
    const auto bobToken = bobLogin.payload;

    REQUIRE(test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, bobName, "")).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, aliceName, test_support::auth(aliceToken))).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth(aliceToken))).command == "OK");
    REQUIRE(test_support::request(alice, test_support::packet("FIND_CONTACT", aliceName, bobName, test_support::auth(aliceToken))).command == "CONTACT");
    const auto list = test_support::request(alice, test_support::packet("LIST_CONTACTS", aliceName, "", test_support::auth(aliceToken)));
    REQUIRE(list.command == "CONTACT_LIST");
    REQUIRE(list.payload.find(bobName) != std::string::npos);
    REQUIRE(test_support::request(bob, test_support::packet("FIND_CONTACT", bobName, aliceName, test_support::auth(bobToken))).command == "ERROR");

    chat::CryptoService bobCrypto;
    bobCrypto.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    const auto bobKeys = bobCrypto.generateKeyPair();
    bobCrypto.setAsymmetricKeys({}, bobKeys.privateKey);
    REQUIRE(test_support::request(bob, test_support::packet("UPLOAD_KEY", bobName, "", test_support::auth(bobToken, bobKeys.publicKey))).command == "OK");

    const auto publicKey = test_support::request(alice, test_support::packet("GET_KEY", aliceName, bobName, test_support::auth(aliceToken)));
    REQUIRE(publicKey.command == "PUBLIC_KEY");
    REQUIRE(publicKey.payload == bobKeys.publicKey);

    chat::CryptoService aliceCrypto;
    aliceCrypto.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    aliceCrypto.setAsymmetricKeys(publicKey.payload, {});
    const auto encrypted = aliceCrypto.encryptMessage("server route");
    REQUIRE(test_support::request(alice, test_support::packet("SEND", aliceName, bobName, encrypted, true)).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("SEND", aliceName, bobName, test_support::auth(aliceToken, encrypted), true)).command == "OK");

    const auto incoming = test_support::request(bob, test_support::packet("POLL", bobName, "", test_support::auth(bobToken)));
    REQUIRE(incoming.command == "MESSAGE");
    REQUIRE(bobCrypto.decryptMessage(incoming.payload) == "server route");

    REQUIRE(test_support::request(bob, test_support::packet("POLL", bobName, "", test_support::auth(bobToken))).command == "NO_MESSAGE");
    REQUIRE(test_support::request(alice, test_support::packet("DELETE_CONTACT", aliceName, bobName, test_support::auth(aliceToken))).command == "OK");
    REQUIRE(test_support::request(alice, test_support::packet("FIND_CONTACT", aliceName, bobName, test_support::auth(aliceToken))).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("SEND", aliceName, bobName, test_support::auth(aliceToken, encrypted), true)).command == "ERROR");
    REQUIRE(test_support::request(alice, test_support::packet("UNKNOWN", aliceName, "", test_support::auth(aliceToken))).command == "ERROR");

    alice.disconnect();
    bob.disconnect();
}

TEST_CASE("ServerApp facade controls server and logs", "[server][facade]") {
    chat::Logger::clear();
    chat::ServerApp app;
    const auto port = test_support::nextPort();

    REQUIRE(app.startServer(port));
    REQUIRE_FALSE(app.storeEncryptedMessage({"m1", "alice", "bob", "plain", "1", false}));
    REQUIRE(app.storeEncryptedMessage({"m2", "alice", "bob", "cipher", "2", true}));
    REQUIRE(app.routeMessage({"m3", "MESSAGE", "alice", "bob", "payload", "3", true}));
    REQUIRE_FALSE(app.exchangePublicKey("missing", "pk"));
    REQUIRE_FALSE(app.viewLogs().empty());
    app.stopServer();
}

TEST_CASE("ConnectionManager rejects unauthorized key and contact operations", "[server][connection-manager]") {
    test_support::RunningServer server;
    REQUIRE(server.started());

    chat::TcpClient client;
    REQUIRE(client.connect("127.0.0.1", server.port()));

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "auth_alice_" + suffix;
    const auto bobName = "auth_bob_" + suffix;

    REQUIRE(test_support::request(client, test_support::packet("REGISTER", aliceName, "", "pass")).command == "OK");
    REQUIRE(test_support::request(client, test_support::packet("REGISTER", bobName, "", "pass")).command == "OK");
    const auto token = test_support::request(client, test_support::packet("LOGIN", aliceName, "", "pass")).payload;

    REQUIRE(test_support::request(client, test_support::packet("LIST_CONTACTS", aliceName, "", "")).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("UPLOAD_KEY", aliceName, "", "public-key")).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("GET_KEY", aliceName, bobName, "")).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("DELETE_CONTACT", aliceName, bobName, "")).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("GET_KEY", aliceName, bobName, test_support::auth(token))).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth("wrong-token"))).command == "ERROR");
    REQUIRE(test_support::request(client, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth(token))).command == "OK");

    client.disconnect();
}
