#pragma once

#include <string>
#include <vector>

namespace chat {

class Logger {
public:
    static void info(const std::string& message);
    static void warn(const std::string& message);
    static void error(const std::string& message);

    [[nodiscard]] static std::vector<std::string> entries();
    static void clear();

private:
    static void append(const std::string& level, const std::string& message);
};

}
