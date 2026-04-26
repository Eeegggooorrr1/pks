#include "common/Logger.hpp"

#include <sstream>
#include <vector>

namespace chat {
namespace {
std::vector<std::string>& storage() {
    static std::vector<std::string> entries;
    return entries;
}
} 

void Logger::append(const std::string& level, const std::string& message) {
    std::ostringstream out;
    out << "[" << level << "] " << message;
    storage().push_back(out.str());
}

void Logger::info(const std::string& message) {
    append("INFO", message);
}

void Logger::warn(const std::string& message) {
    append("WARN", message);
}

void Logger::error(const std::string& message) {
    append("ERROR", message);
}

std::vector<std::string> Logger::entries() {
    return storage();
}

void Logger::clear() {
    storage().clear();
}

}
