#pragma once

#include "crypto/EncryptionStrategy.hpp"

namespace chat {

class SymmetricEncryptionStrategy final : public EncryptionStrategy {
public:
    explicit SymmetricEncryptionStrategy(std::string preSharedKey = "secure-chat-demo-psk");

    [[nodiscard]] std::string encrypt(const std::string& plainText) const override;
    [[nodiscard]] std::string decrypt(const std::string& cipherText) const override;

private:
    std::string preSharedKey_;
};

}
