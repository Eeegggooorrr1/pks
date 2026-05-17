#include "tests/test_helpers.hpp"

#include <iostream>

int main() {
    test_support::RunningServer server;
    if (!server.started()) {
        return 1;
    }

    chat::TcpClient alice;
    chat::TcpClient bob;
    if (!alice.connect("127.0.0.1", server.port()) || !bob.connect("127.0.0.1", server.port())) {
        return 2;
    }

    const auto suffix = chat::randomHex(4);
    const auto aliceName = "contact_alice_" + suffix;
    const auto bobName = "contact_bob_" + suffix;
    test_support::request(alice, test_support::packet("REGISTER", aliceName, "", "pass"));
    test_support::request(bob, test_support::packet("REGISTER", bobName, "", "pass"));
    const auto token = test_support::request(alice, test_support::packet("LOGIN", aliceName, "", "pass")).payload;

    if (test_support::request(alice, test_support::packet("ADD_CONTACT", aliceName, bobName, test_support::auth(token))).command != "OK") {
        return 3;
    }
    if (test_support::request(alice, test_support::packet("FIND_CONTACT", aliceName, bobName, test_support::auth(token))).command != "CONTACT") {
        return 4;
    }
    if (test_support::request(alice, test_support::packet("DELETE_CONTACT", aliceName, bobName, test_support::auth(token))).command != "OK") {
        return 5;
    }

    std::cout << "contact management scenario passed\n";
}
