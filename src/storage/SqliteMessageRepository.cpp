#include "storage/SqliteMessageRepository.hpp"

#include <utility>

namespace chat {

SqliteMessageRepository::SqliteMessageRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteMessageRepository::saveMessage(const Message& message) {
    (void)message;
    return false;
}

std::vector<Message> SqliteMessageRepository::loadHistory(const std::string& conversationId) const {
    (void)conversationId;
    return {};
}

bool SqliteMessageRepository::exportHistory(const std::string& conversationId, ExportFormat format, const std::string& path) const {
    (void)conversationId;
    (void)format;
    (void)path;
    return false;
}

}
