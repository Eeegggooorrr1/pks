#include "storage/FileMessageRepository.hpp"

#include <utility>

namespace chat {

FileMessageRepository::FileMessageRepository(std::string basePath)
    : basePath_(std::move(basePath)) {}

bool FileMessageRepository::saveMessage(const Message& message) {
    (void)message;
    return false;
}

std::vector<Message> FileMessageRepository::loadHistory(const std::string& conversationId) const {
    (void)conversationId;
    return {};
}

bool FileMessageRepository::exportHistory(const std::string& conversationId, ExportFormat format, const std::string& path) const {
    (void)conversationId;
    (void)format;
    (void)path;
    return false;
}

}
