#include "crypto/CryptoService.hpp"

#include "crypto/AsymmetricEncryptionStrategy.hpp"
#include "crypto/SymmetricEncryptionStrategy.hpp"

#include <memory>
#include <utility>

namespace chat {

CryptoService::CryptoService()
    : strategy_(std::make_unique<SymmetricEncryptionStrategy>()),
      mode_(EncryptionMode::Symmetric) {}

void CryptoService::setStrategy(std::unique_ptr<EncryptionStrategy> strategy) {
    strategy_ = std::move(strategy);
}

void CryptoService::setEncryptionMode(EncryptionMode mode) {
    mode_ = mode;

    switch (mode_) {
    case EncryptionMode::Symmetric:
        strategy_ = std::make_unique<SymmetricEncryptionStrategy>();
        break;
    case EncryptionMode::Asymmetric:
        strategy_ = std::make_unique<AsymmetricEncryptionStrategy>();
        break;
    }
}

EncryptionMode CryptoService::encryptionMode() const {
    return mode_;
}

std::string CryptoService::encryptMessage(const std::string& plainText) const {
    if (strategy_) {
        return strategy_->encrypt(plainText);
    }
    return plainText;
}

std::string CryptoService::decryptMessage(const std::string& cipherText) const {
    if (strategy_) {
        return strategy_->decrypt(cipherText);
    }
    return cipherText;
}

KeyPair CryptoService::generateKeyPair() const {
    return KeyPair{ "public-key", "private-key" };
}

void CryptoService::uploadPublicKeyToServer(const std::string& publicKey) {
    (void)publicKey;
}

std::string CryptoService::downloadContactPublicKey(const std::string& contactLogin) const {
    return "public-key-for-" + contactLogin;
}

void CryptoService::loadPrivateKey(const std::string& privateKeyPath) {
    privateKeyPath_ = privateKeyPath;
}

}
