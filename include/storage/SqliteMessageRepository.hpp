#pragma once

#include "storage/IMessageRepository.hpp"

#include <string>

namespace chat {

class SqliteMessageRepository final : public IMessageRepository {
public:
    explicit SqliteMessageRepository(std::string databasePath = {});

    [[nodiscard]] bool saveMessage(const Message& message) override;
    [[nodiscard]] std::vector<Message> loadHistory(const std::string& conversationId) const override;
    [[nodiscard]] bool exportHistory(
        const std::string& conversationId,
        ExportFormat format,
        const std::string& path
    ) const override;

private:
    std::string databasePath_;
};

}
