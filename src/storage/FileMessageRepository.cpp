#include "storage/FileMessageRepository.hpp"

#include "common/Encoding.hpp"

#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <utility>

namespace chat {
namespace {

std::filesystem::path messagesPath(const std::string& basePath) {
    const auto base = basePath.empty() ? std::filesystem::path{"chat_data"} : std::filesystem::path{basePath};
    return base / "messages.tsv";
}

std::string csvCell(const std::string& value) {
    std::string escaped = "\"";
    for (const char c : value) {
        if (c == '"') {
            escaped += "\"\"";
        } else {
            escaped += c;
        }
    }
    escaped += '"';
    return escaped;
}

std::optional<Message> parseLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    std::istringstream input(line);
    while (std::getline(input, field, '\t')) {
        fields.push_back(percentDecode(field));
    }

    if (fields.size() < 6) {
        return std::nullopt;
    }

    return Message{
        fields[0],
        fields[1],
        fields[2],
        fields[3],
        fields[4],
        fields[5] == "1"
    };
}

}

FileMessageRepository::FileMessageRepository(std::string basePath)
    : basePath_(std::move(basePath)) {}

bool FileMessageRepository::saveMessage(const Message& message) {
    const auto path = messagesPath(basePath_);
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        return false;
    }

    std::ofstream output(path, std::ios::app);
    if (!output) {
        return false;
    }

    output
        << percentEncode(message.messageId) << '\t'
        << percentEncode(message.senderId) << '\t'
        << percentEncode(message.receiverId) << '\t'
        << percentEncode(message.text) << '\t'
        << percentEncode(message.timestamp) << '\t'
        << percentEncode(message.encrypted ? "1" : "0") << '\t'
        << percentEncode("") << '\n';

    return true;
}

std::vector<Message> FileMessageRepository::loadHistory(const std::string& conversationId) const {
    std::vector<Message> messages;
    std::ifstream input(messagesPath(basePath_));
    std::string line;
    while (std::getline(input, line)) {
        auto message = parseLine(line);
        if (!message) {
            continue;
        }
        if (conversationId.empty() ||
            message->senderId == conversationId ||
            message->receiverId == conversationId) {
            messages.push_back(*message);
        }
    }
    return messages;
}

bool FileMessageRepository::exportHistory(const std::string& conversationId, ExportFormat format, const std::string& path) const {
    std::ofstream output(path);
    if (!output) {
        return false;
    }

    const auto messages = loadHistory(conversationId);
    if (format == ExportFormat::Csv) {
        output << "message_id,sender,receiver,timestamp,encrypted,text\n";
        for (const auto& message : messages) {
            output
                << csvCell(message.messageId) << ','
                << csvCell(message.senderId) << ','
                << csvCell(message.receiverId) << ','
                << csvCell(message.timestamp) << ','
                << (message.encrypted ? "true" : "false") << ','
                << csvCell(message.text) << '\n';
        }
        return true;
    }

    for (const auto& message : messages) {
        output << "[" << message.timestamp << "] "
               << message.senderId << " -> " << message.receiverId
               << ": " << message.text << '\n';
    }
    return true;
}

}
