#pragma once

#include "crypto/EncryptionStrategy.hpp"

namespace chat {

class AsymmetricEncryptionStrategy final : public EncryptionStrategy {
public:
    [[nodiscard]] std::string encrypt(const std::string& plainText) const override;
    [[nodiscard]] std::string decrypt(const std::string& cipherText) const override;
};

}
