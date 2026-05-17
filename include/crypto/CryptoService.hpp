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
    void setPreSharedKey(const std::string& key);
    void setAsymmetricKeys(const std::string& recipientPublicKey, const std::string& privateKey);
    [[nodiscard]] EncryptionMode encryptionMode() const;

    [[nodiscard]] std::string encryptMessage(const std::string& plainText) const;
    [[nodiscard]] std::string decryptMessage(const std::string& cipherText) const;

    [[nodiscard]] KeyPair generateKeyPair() const;
    void loadPrivateKey(const std::string& privateKeyPath);

private:
    void rebuildStrategy();

    std::unique_ptr<EncryptionStrategy> strategy_;
    EncryptionMode mode_;
    std::string preSharedKey_;
    std::string recipientPublicKey_;
    std::string privateKey_;
    std::string privateKeyPath_;
};

}
