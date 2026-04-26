#pragma once

#include "common/Types.hpp"

#include <string>
#include <vector>

namespace chat {

class IMessageRepository {
public:
    virtual ~IMessageRepository() = default;

    [[nodiscard]] virtual bool saveMessage(const Message& message) = 0;
    [[nodiscard]] virtual std::vector<Message> loadHistory(const std::string& conversationId) const = 0;
    [[nodiscard]] virtual bool exportHistory(
        const std::string& conversationId,
        ExportFormat format,
        const std::string& path
    ) const = 0;
};

}
