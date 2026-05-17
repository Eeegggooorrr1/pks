#include "tests/test_helpers.hpp"

#include <iostream>

int main() {
    test_support::RunningServer server;
    if (!server.started()) {
        return 1;
    }

    chat::TcpClient client;
    if (!client.connect("127.0.0.1", server.port())) {
        return 2;
    }

    const auto login = test_support::uniqueName("scenario_user");
    if (test_support::request(client, test_support::packet("REGISTER", login, "", "pass")).command != "OK") {
        return 3;
    }
    if (test_support::request(client, test_support::packet("LOGIN", login, "", "bad")).command != "ERROR") {
        return 4;
    }
    if (test_support::request(client, test_support::packet("LOGIN", login, "", "pass")).command != "OK") {
        return 5;
    }

    std::cout << "registration/login scenario passed\n";
}
