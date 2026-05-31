#include "server/ServerApp.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <iostream>
#include <string>
#include <thread>

namespace {

std::atomic_bool running{true};

void handleSignal(int) {
    running = false;
}

}

int main(int argc, char** argv) {
    chat::ServerApp app;
    if (argc > 1) {
        const auto port = static_cast<std::uint16_t>(std::stoul(argv[1]));
        std::signal(SIGINT, handleSignal);
        std::signal(SIGTERM, handleSignal);

        if (!app.startServer(port)) {
            std::cerr << "Cannot start server\n";
            return 1;
        }

        std::cout << "Server is listening on port " << port
                  << ". Press Ctrl+C to stop." << std::endl;
        while (running) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        app.stopServer();
        return 0;
    }

    app.run();
    return 0;
}
