#include "crypto/AsymmetricEncryptionStrategy.hpp"

#include "common/Encoding.hpp"
#include "crypto/SymmetricEncryptionStrategy.hpp"

#include <memory>
#include <utility>
#include <vector>

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

namespace chat {
namespace {

using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;
using PKeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using PKeyContextPtr = std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;

PKeyPtr readPublicKey(const std::string& pem) {
    BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
    if (!bio) {
        return PKeyPtr(nullptr, EVP_PKEY_free);
    }
    return PKeyPtr(PEM_read_bio_PUBKEY(bio.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
}

PKeyPtr readPrivateKey(const std::string& pem) {
    BioPtr bio(BIO_new_mem_buf(pem.data(), static_cast<int>(pem.size())), BIO_free);
    if (!bio) {
        return PKeyPtr(nullptr, EVP_PKEY_free);
    }
    return PKeyPtr(PEM_read_bio_PrivateKey(bio.get(), nullptr, nullptr, nullptr), EVP_PKEY_free);
}

std::string rsaEncrypt(const std::string& plainText, const std::string& publicKey) {
    const auto key = readPublicKey(publicKey);
    if (!key) {
        return {};
    }

    PKeyContextPtr context(EVP_PKEY_CTX_new(key.get(), nullptr), EVP_PKEY_CTX_free);
    if (!context ||
        EVP_PKEY_encrypt_init(context.get()) <= 0 ||
        EVP_PKEY_CTX_set_rsa_padding(context.get(), RSA_PKCS1_OAEP_PADDING) <= 0) {
        return {};
    }

    std::size_t outputLength = 0;
    if (EVP_PKEY_encrypt(
            context.get(),
            nullptr,
            &outputLength,
            reinterpret_cast<const unsigned char*>(plainText.data()),
            plainText.size()
        ) <= 0) {
        return {};
    }

    std::vector<unsigned char> output(outputLength);
    if (EVP_PKEY_encrypt(
            context.get(),
            output.data(),
            &outputLength,
            reinterpret_cast<const unsigned char*>(plainText.data()),
            plainText.size()
        ) <= 0) {
        return {};
    }

    return std::string(reinterpret_cast<char*>(output.data()), outputLength);
}

std::string rsaDecrypt(const std::string& cipherText, const std::string& privateKey) {
    const auto key = readPrivateKey(privateKey);
    if (!key) {
        return {};
    }

    PKeyContextPtr context(EVP_PKEY_CTX_new(key.get(), nullptr), EVP_PKEY_CTX_free);
    if (!context ||
        EVP_PKEY_decrypt_init(context.get()) <= 0 ||
        EVP_PKEY_CTX_set_rsa_padding(context.get(), RSA_PKCS1_OAEP_PADDING) <= 0) {
        return {};
    }

    std::size_t outputLength = 0;
    if (EVP_PKEY_decrypt(
            context.get(),
            nullptr,
            &outputLength,
            reinterpret_cast<const unsigned char*>(cipherText.data()),
            cipherText.size()
        ) <= 0) {
        return {};
    }

    std::vector<unsigned char> output(outputLength);
    if (EVP_PKEY_decrypt(
            context.get(),
            output.data(),
            &outputLength,
            reinterpret_cast<const unsigned char*>(cipherText.data()),
            cipherText.size()
        ) <= 0) {
        return {};
    }

    return std::string(reinterpret_cast<char*>(output.data()), outputLength);
}

}

AsymmetricEncryptionStrategy::AsymmetricEncryptionStrategy(std::string publicKey, std::string privateKey)
    : publicKey_(std::move(publicKey)),
      privateKey_(std::move(privateKey)) {}

std::string AsymmetricEncryptionStrategy::encrypt(const std::string& plainText) const {
    const auto sessionKey = randomHex(32);
    const auto encryptedSessionKey = rsaEncrypt(sessionKey, publicKey_);
    if (encryptedSessionKey.empty()) {
        return {};
    }

    const auto encryptedMessage = SymmetricEncryptionStrategy(sessionKey).encrypt(plainText);
    if (encryptedMessage.empty()) {
        return {};
    }

    return "hybrid:" + base64Encode(encryptedSessionKey) + ":" + encryptedMessage;
}

std::string AsymmetricEncryptionStrategy::decrypt(const std::string& cipherText) const {
    constexpr std::string_view prefix = "hybrid:";
    if (!cipherText.starts_with(prefix)) {
        return {};
    }

    const auto separator = cipherText.find(':', prefix.size());
    if (separator == std::string::npos) {
        return {};
    }

    const auto encryptedSessionKey = base64Decode(cipherText.substr(prefix.size(), separator - prefix.size()));
    const auto sessionKey = rsaDecrypt(encryptedSessionKey, privateKey_);
    if (sessionKey.empty()) {
        return {};
    }

    return SymmetricEncryptionStrategy(sessionKey).decrypt(cipherText.substr(separator + 1));
}

} 
