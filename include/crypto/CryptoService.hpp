#pragma once

#include "common/Types.hpp"
#include "crypto/EncryptionStrategy.hpp"

#include <memory>
#include <string>

namespace chat {

class CryptoService {
public:
    CryptoService();

    void setStrategy(std::unique_ptr<EncryptionStrategy> strategy);
    void setEncryptionMode(EncryptionMode mode);
    [[nodiscard]] EncryptionMode encryptionMode() const;

    [[nodiscard]] std::string encryptMessage(const std::string& plainText) const;
    [[nodiscard]] std::string decryptMessage(const std::string& cipherText) const;

    [[nodiscard]] KeyPair generateKeyPair() const;
    void uploadPublicKeyToServer(const std::string& publicKey);
    [[nodiscard]] std::string downloadContactPublicKey(const std::string& contactLogin) const;
    void loadPrivateKey(const std::string& privateKeyPath);

private:
    std::unique_ptr<EncryptionStrategy> strategy_;
    EncryptionMode mode_;
    std::string privateKeyPath_;
};

}
