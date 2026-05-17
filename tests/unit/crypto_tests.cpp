#include <catch2/catch_test_macros.hpp>

#include "common/Encoding.hpp"
#include "crypto/AsymmetricEncryptionStrategy.hpp"
#include "crypto/CryptoService.hpp"
#include "crypto/EncryptionStrategy.hpp"
#include "crypto/SymmetricEncryptionStrategy.hpp"
#include "tests/test_helpers.hpp"

#include <filesystem>
#include <fstream>
#include <memory>
#include <string_view>

namespace {

class PrefixStrategy final : public chat::EncryptionStrategy {
public:
    std::string encrypt(const std::string& plainText) const override {
        return "prefix:" + plainText;
    }

    std::string decrypt(const std::string& cipherText) const override {
        constexpr std::string_view prefix = "prefix:";
        if (!cipherText.starts_with(prefix)) {
            return {};
        }
        return cipherText.substr(prefix.size());
    }
};

}

TEST_CASE("SymmetricEncryptionStrategy encrypts and decrypts varied payloads", "[crypto][symmetric]") {
    chat::SymmetricEncryptionStrategy strategy("shared-key");

    const auto hello = strategy.encrypt("hello");
    REQUIRE_FALSE(hello.empty());
    REQUIRE(hello != "hello");
    REQUIRE(strategy.decrypt(hello) == "hello");

    REQUIRE(strategy.decrypt(strategy.encrypt("")) == "");
    REQUIRE(strategy.decrypt(strategy.encrypt("привет")) == "привет");
    REQUIRE(strategy.decrypt(strategy.encrypt("line1\nline2|value")) == "line1\nline2|value");
    REQUIRE(strategy.decrypt(strategy.encrypt(std::string(1024, 'x'))) == std::string(1024, 'x'));

    chat::SymmetricEncryptionStrategy other("other-key");
    REQUIRE(other.decrypt(hello) == "");
    REQUIRE(strategy.decrypt("not-a-gcm-packet") == "");
}

TEST_CASE("SymmetricEncryptionStrategy uses authenticated random ciphertexts", "[crypto][symmetric]") {
    chat::SymmetricEncryptionStrategy strategy("same-key");

    const auto first = strategy.encrypt("repeatable plaintext");
    const auto second = strategy.encrypt("repeatable plaintext");
    REQUIRE_FALSE(first.empty());
    REQUIRE_FALSE(second.empty());
    REQUIRE(first != second);
    REQUIRE(strategy.decrypt(first) == "repeatable plaintext");
    REQUIRE(strategy.decrypt(second) == "repeatable plaintext");

    auto tampered = first;
    tampered.back() = tampered.back() == 'A' ? 'B' : 'A';
    REQUIRE(strategy.decrypt(tampered) == "");

    chat::SymmetricEncryptionStrategy emptyKey("");
    const auto encrypted = emptyKey.encrypt("default key path");
    REQUIRE(emptyKey.decrypt(encrypted) == "default key path");
}

TEST_CASE("AsymmetricEncryptionStrategy performs hybrid RSA and AES operations", "[crypto][asymmetric]") {
    chat::CryptoService receiver;
    const auto keys = receiver.generateKeyPair();
    REQUIRE_FALSE(keys.publicKey.empty());
    REQUIRE_FALSE(keys.privateKey.empty());

    chat::AsymmetricEncryptionStrategy sender(keys.publicKey, {});
    chat::AsymmetricEncryptionStrategy recipient({}, keys.privateKey);

    const auto encrypted = sender.encrypt("secret");
    REQUIRE_FALSE(encrypted.empty());
    REQUIRE(encrypted.find("hybrid:") == 0);
    REQUIRE(recipient.decrypt(encrypted) == "secret");

    REQUIRE(recipient.decrypt(sender.encrypt("привет")) == "привет");
    REQUIRE(recipient.decrypt(sender.encrypt("line\nwith|chars")) == "line\nwith|chars");
    REQUIRE(recipient.decrypt(sender.encrypt(std::string(512, 'a'))) == std::string(512, 'a'));
    REQUIRE(sender.encrypt("") != "");
    REQUIRE(recipient.decrypt("bad-packet") == "");

    chat::CryptoService wrongReceiver;
    const auto wrongKeys = wrongReceiver.generateKeyPair();
    chat::AsymmetricEncryptionStrategy wrongRecipient({}, wrongKeys.privateKey);
    REQUIRE(wrongRecipient.decrypt(encrypted) == "");
}

TEST_CASE("AsymmetricEncryptionStrategy rejects missing or mismatched keys", "[crypto][asymmetric]") {
    chat::AsymmetricEncryptionStrategy noPublicKey({}, {});
    REQUIRE(noPublicKey.encrypt("message") == "");

    chat::CryptoService receiver;
    const auto keys = receiver.generateKeyPair();
    chat::AsymmetricEncryptionStrategy sender(keys.publicKey, {});
    const auto encrypted = sender.encrypt("payload");
    REQUIRE_FALSE(encrypted.empty());

    chat::AsymmetricEncryptionStrategy noPrivateKey({}, {});
    REQUIRE(noPrivateKey.decrypt(encrypted) == "");

    chat::AsymmetricEncryptionStrategy malformedPublicKey("not a pem", {});
    REQUIRE(malformedPublicKey.encrypt("payload") == "");

    chat::AsymmetricEncryptionStrategy malformedPrivateKey({}, "not a pem");
    REQUIRE(malformedPrivateKey.decrypt(encrypted) == "");
}

TEST_CASE("CryptoService switches modes and manages keys", "[crypto][service]") {
    chat::CryptoService service;
    REQUIRE(service.encryptionMode() == chat::EncryptionMode::Symmetric);

    service.setPreSharedKey("k1");
    const auto encrypted = service.encryptMessage("message");
    REQUIRE(service.decryptMessage(encrypted) == "message");

    service.setPreSharedKey("k2");
    REQUIRE(service.decryptMessage(encrypted) == "");

    service.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    REQUIRE(service.encryptionMode() == chat::EncryptionMode::Asymmetric);

    const auto keys = service.generateKeyPair();
    REQUIRE(keys.publicKey.find("BEGIN PUBLIC KEY") != std::string::npos);
    REQUIRE(keys.privateKey.find("BEGIN PRIVATE KEY") != std::string::npos);

    chat::CryptoService sender;
    sender.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    sender.setAsymmetricKeys(keys.publicKey, {});

    chat::CryptoService recipient;
    recipient.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    recipient.setAsymmetricKeys({}, keys.privateKey);
    const auto hybrid = sender.encryptMessage("through service");
    REQUIRE(recipient.decryptMessage(hybrid) == "through service");

    const test_support::TempDirectory tempDir("crypto-key");
    const auto keyPath = tempDir / "private.pem";
    std::ofstream keyFile(keyPath);
    keyFile << keys.privateKey;
    keyFile.close();
    recipient.loadPrivateKey(keyPath.string());
    REQUIRE(recipient.decryptMessage(hybrid) == "through service");
}

TEST_CASE("CryptoService supports custom strategies and invalid asymmetric setup", "[crypto][service]") {
    chat::CryptoService service;
    service.setStrategy(std::make_unique<PrefixStrategy>());
    REQUIRE(service.encryptMessage("abc") == "prefix:abc");
    REQUIRE(service.decryptMessage("prefix:abc") == "abc");
    REQUIRE(service.decryptMessage("bad") == "");

    service.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    REQUIRE(service.encryptMessage("without keys") == "");

    service.setEncryptionMode(chat::EncryptionMode::Symmetric);
    const auto encrypted = service.encryptMessage("back to symmetric");
    REQUIRE(service.decryptMessage(encrypted) == "back to symmetric");

    const auto missingPath = std::filesystem::temp_directory_path() / ("missing-" + chat::randomHex(4) + ".pem");
    service.setEncryptionMode(chat::EncryptionMode::Asymmetric);
    service.loadPrivateKey(missingPath.string());
    REQUIRE(service.decryptMessage("hybrid:not-real") == "");
}
