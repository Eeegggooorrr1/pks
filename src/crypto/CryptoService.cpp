#include "crypto/CryptoService.hpp"

#include "common/Encoding.hpp"
#include "crypto/AsymmetricEncryptionStrategy.hpp"
#include "crypto/SymmetricEncryptionStrategy.hpp"

#include <fstream>
#include <memory>
#include <sstream>
#include <utility>

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

namespace chat {

CryptoService::CryptoService()
    : mode_(EncryptionMode::Symmetric),
      preSharedKey_("secure-chat-demo-psk") {
    rebuildStrategy();
}

void CryptoService::setStrategy(std::unique_ptr<EncryptionStrategy> strategy) {
    strategy_ = std::move(strategy);
}

void CryptoService::setEncryptionMode(EncryptionMode mode) {
    mode_ = mode;
    rebuildStrategy();
}

void CryptoService::setPreSharedKey(const std::string& key) {
    preSharedKey_ = key.empty() ? "secure-chat-demo-psk" : key;
    if (mode_ == EncryptionMode::Symmetric) {
        rebuildStrategy();
    }
}

void CryptoService::setAsymmetricKeys(const std::string& recipientPublicKey, const std::string& privateKey) {
    recipientPublicKey_ = recipientPublicKey;
    privateKey_ = privateKey;
    if (mode_ == EncryptionMode::Asymmetric) {
        rebuildStrategy();
    }
}

void CryptoService::rebuildStrategy() {
    switch (mode_) {
    case EncryptionMode::Symmetric:
        strategy_ = std::make_unique<SymmetricEncryptionStrategy>(preSharedKey_);
        break;
    case EncryptionMode::Asymmetric:
        strategy_ = std::make_unique<AsymmetricEncryptionStrategy>(recipientPublicKey_, privateKey_);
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
    return {};
}

std::string CryptoService::decryptMessage(const std::string& cipherText) const {
    if (strategy_) {
        return strategy_->decrypt(cipherText);
    }
    return {};
}

KeyPair CryptoService::generateKeyPair() const {
    EVP_PKEY_CTX* rawContext = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
    if (rawContext == nullptr) {
        return {};
    }

    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)> context(rawContext, EVP_PKEY_CTX_free);
    EVP_PKEY* rawKey = nullptr;
    if (EVP_PKEY_keygen_init(context.get()) <= 0 ||
        EVP_PKEY_CTX_set_rsa_keygen_bits(context.get(), 2048) <= 0 ||
        EVP_PKEY_keygen(context.get(), &rawKey) <= 0) {
        return {};
    }

    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(rawKey, EVP_PKEY_free);
    std::unique_ptr<BIO, decltype(&BIO_free)> publicBio(BIO_new(BIO_s_mem()), BIO_free);
    std::unique_ptr<BIO, decltype(&BIO_free)> privateBio(BIO_new(BIO_s_mem()), BIO_free);
    if (!publicBio || !privateBio ||
        PEM_write_bio_PUBKEY(publicBio.get(), key.get()) != 1 ||
        PEM_write_bio_PrivateKey(privateBio.get(), key.get(), nullptr, nullptr, 0, nullptr, nullptr) != 1) {
        return {};
    }

    BUF_MEM* publicBuffer = nullptr;
    BUF_MEM* privateBuffer = nullptr;
    BIO_get_mem_ptr(publicBio.get(), &publicBuffer);
    BIO_get_mem_ptr(privateBio.get(), &privateBuffer);
    return {
        std::string(publicBuffer->data, publicBuffer->length),
        std::string(privateBuffer->data, privateBuffer->length)
    };
}

void CryptoService::loadPrivateKey(const std::string& privateKeyPath) {
    privateKeyPath_ = privateKeyPath;
    std::ifstream input(privateKeyPath_);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    privateKey_ = buffer.str();
    if (mode_ == EncryptionMode::Asymmetric) {
        rebuildStrategy();
    }
}

}
