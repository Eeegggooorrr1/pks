#include "crypto/SymmetricEncryptionStrategy.hpp"

#include "common/Encoding.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/sha.h>

namespace chat {
namespace {

std::array<unsigned char, 32> deriveKey(const std::string& preSharedKey) {
    std::array<unsigned char, 32> key{};
    SHA256(
        reinterpret_cast<const unsigned char*>(preSharedKey.data()),
        preSharedKey.size(),
        key.data()
    );
    return key;
}

}

SymmetricEncryptionStrategy::SymmetricEncryptionStrategy(std::string preSharedKey)
    : preSharedKey_(std::move(preSharedKey)) {}

std::string SymmetricEncryptionStrategy::encrypt(const std::string& plainText) const {
    const auto key = deriveKey(preSharedKey_);
    std::array<unsigned char, 12> iv{};
    if (RAND_bytes(iv.data(), static_cast<int>(iv.size())) != 1) {
        return {};
    }

    EVP_CIPHER_CTX* rawContext = EVP_CIPHER_CTX_new();
    if (rawContext == nullptr) {
        return {};
    }

    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(rawContext, EVP_CIPHER_CTX_free);
    std::vector<unsigned char> cipher(plainText.size() + 16);
    int length = 0;
    int cipherLength = 0;

    if (EVP_EncryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(iv.size()), nullptr) != 1 ||
        EVP_EncryptInit_ex(context.get(), nullptr, nullptr, key.data(), iv.data()) != 1 ||
        EVP_EncryptUpdate(
            context.get(),
            cipher.data(),
            &length,
            reinterpret_cast<const unsigned char*>(plainText.data()),
            static_cast<int>(plainText.size())
        ) != 1) {
        return {};
    }

    cipherLength = length;
    if (EVP_EncryptFinal_ex(context.get(), cipher.data() + length, &length) != 1) {
        return {};
    }
    cipherLength += length;

    std::array<unsigned char, 16> tag{};
    if (EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_GET_TAG, static_cast<int>(tag.size()), tag.data()) != 1) {
        return {};
    }

    return "gcm:" +
        base64Encode(std::string(reinterpret_cast<char*>(iv.data()), iv.size())) + ":" +
        base64Encode(std::string(reinterpret_cast<char*>(tag.data()), tag.size())) + ":" +
        base64Encode(std::string(reinterpret_cast<char*>(cipher.data()), static_cast<std::size_t>(cipherLength)));
}

std::string SymmetricEncryptionStrategy::decrypt(const std::string& cipherText) const {
    constexpr std::string_view prefix = "gcm:";
    if (!cipherText.starts_with(prefix)) {
        return {};
    }

    const auto first = cipherText.find(':', prefix.size());
    const auto second = cipherText.find(':', first == std::string::npos ? first : first + 1);
    if (first == std::string::npos || second == std::string::npos) {
        return {};
    }

    const auto ivRaw = base64Decode(cipherText.substr(prefix.size(), first - prefix.size()));
    const auto tagRaw = base64Decode(cipherText.substr(first + 1, second - first - 1));
    const auto encryptedRaw = base64Decode(cipherText.substr(second + 1));
    if (ivRaw.empty() || tagRaw.size() != 16) {
        return {};
    }

    const auto key = deriveKey(preSharedKey_);
    EVP_CIPHER_CTX* rawContext = EVP_CIPHER_CTX_new();
    if (rawContext == nullptr) {
        return {};
    }

    std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> context(rawContext, EVP_CIPHER_CTX_free);
    std::vector<unsigned char> plain(encryptedRaw.size() + 16);
    int length = 0;
    int plainLength = 0;

    if (EVP_DecryptInit_ex(context.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
        EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(ivRaw.size()), nullptr) != 1 ||
        EVP_DecryptInit_ex(
            context.get(),
            nullptr,
            nullptr,
            key.data(),
            reinterpret_cast<const unsigned char*>(ivRaw.data())
        ) != 1 ||
        EVP_DecryptUpdate(
            context.get(),
            plain.data(),
            &length,
            reinterpret_cast<const unsigned char*>(encryptedRaw.data()),
            static_cast<int>(encryptedRaw.size())
        ) != 1) {
        return {};
    }

    plainLength = length;
    std::array<unsigned char, 16> tag{};
    std::memcpy(tag.data(), tagRaw.data(), tag.size());
    if (EVP_CIPHER_CTX_ctrl(context.get(), EVP_CTRL_GCM_SET_TAG, static_cast<int>(tag.size()), tag.data()) != 1 ||
        EVP_DecryptFinal_ex(context.get(), plain.data() + length, &length) != 1) {
        return {};
    }

    plainLength += length;
    return std::string(reinterpret_cast<char*>(plain.data()), static_cast<std::size_t>(plainLength));
}

}
