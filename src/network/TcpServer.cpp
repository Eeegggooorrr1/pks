#include "network/TcpServer.hpp"

namespace chat {

bool TcpServer::start(std::uint16_t port) {
    (void)port;
    running_ = true;
    return running_;
}

void TcpServer::stop() {
    running_ = false;
}

bool TcpServer::isRunning() const {
    return running_;
}

}
