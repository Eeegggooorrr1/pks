#pragma once

#include <string>

namespace chat {

class EncryptionStrategy {
public:
    virtual ~EncryptionStrategy() = default;

    [[nodiscard]] virtual std::string encrypt(const std::string& plainText) const = 0;
    [[nodiscard]] virtual std::string decrypt(const std::string& cipherText) const = 0;
};

}
