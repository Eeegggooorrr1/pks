#include "tests/test_helpers.hpp"

#include <iostream>

int main() {
    test_support::RunningServer server;
    if (!server.started()) {
        return 1;
    }

    chat::TcpClient alice;
    chat::TcpClient bob;
    alice.connect("127.0.0.1", server.port());
    bob.connect("127.0.0.1", server.port());

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "psk_alice_" + suffix;
    const auto bobName = "psk_bob_" + suffix;
    test_support::request(alice, test_support::packet("REGISTER", aliceName, "", "pass"));
    test_support::request(bob, test_support::packet("REGISTER", bobName, "", "pass"));
    const auto aliceToken = test_support::request(alice, test_support::packet("LOGIN", aliceName, "", "pass")).payload;
    const auto bobToken = test_support::request(bob, test_support::packet("LOGIN", bobName, "", "pass")).payload;
    test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth(aliceToken)));

    chat::CryptoService crypto;
    crypto.setPreSharedKey("scenario-key");
    const auto encrypted = crypto.encryptMessage("hello symmetric");
    if (test_support::request(alice, test_support::packet("SEND", aliceName, bobName, test_support::auth(aliceToken, encrypted), true)).command != "OK") {
        return 2;
    }
    const auto incoming = test_support::request(bob, test_support::packet("POLL", bobName, "", test_support::auth(bobToken)));
    if (crypto.decryptMessage(incoming.payload) != "hello symmetric") {
        return 3;
    }

    std::cout << "symmetric message scenario passed\n";
}
