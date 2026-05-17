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
    const auto aliceName = "rsa_alice_" + suffix;
    const auto bobName = "rsa_bob_" + suffix;
    test_support::request(alice, test_support::packet("REGISTER", aliceName, "", "pass"));
    test_support::request(bob, test_support::packet("REGISTER", bobName, "", "pass"));
    const auto aliceToken = test_support::request(alice, test_support::packet("LOGIN", aliceName, "", "pass")).payload;
    const auto bobToken = test_support::request(bob, test_support::packet("LOGIN", bobName, "", "pass")).payload;
    test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth(aliceToken)));

    chat::CryptoService bobCrypto;
    bobCrypto.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    const auto keys = bobCrypto.generateKeyPair();
    bobCrypto.setAsymmetricKeys({}, keys.privateKey);
    test_support::request(bob, test_support::packet("UPLOAD_KEY", bobName, "", test_support::auth(bobToken, keys.publicKey)));

    const auto publicKey = test_support::request(alice, test_support::packet("GET_KEY", aliceName, bobName, test_support::auth(aliceToken))).payload;
    chat::CryptoService aliceCrypto;
    aliceCrypto.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    aliceCrypto.setAsymmetricKeys(publicKey, {});
    const auto encrypted = aliceCrypto.encryptMessage("hello hybrid");

    if (test_support::request(alice, test_support::packet("SEND", aliceName, bobName, test_support::auth(aliceToken, encrypted), true)).command != "OK") {
        return 2;
    }
    const auto incoming = test_support::request(bob, test_support::packet("POLL", bobName, "", test_support::auth(bobToken)));
    if (bobCrypto.decryptMessage(incoming.payload) != "hello hybrid") {
        return 3;
    }

    std::cout << "asymmetric key exchange scenario passed\n";
}
