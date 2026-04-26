#pragma once

#include <cstdint>

namespace chat {

class TcpServer {
public:
    bool start(std::uint16_t port);
    void stop();
    [[nodiscard]] bool isRunning() const;

private:
    bool running_{false};
};

}
