#pragma once

#include "common/Types.hpp"
#include "crypto/CryptoService.hpp"
#include "network/TcpClient.hpp"

#include <optional>
#include <string>
#include <vector>

namespace chat {

class ClientApp {
public:
    ClientApp();

    void run();

    [[nodiscard]] bool registerUser(const UserCredentials& credentials);
    [[nodiscard]] bool loginUser(const UserCredentials& credentials);

    [[nodiscard]] std::optional<Contact> findContact(const std::string& contactId) const;
    [[nodiscard]] bool addContact(const std::string& contactId);
    [[nodiscard]] bool deleteContact(const std::string& contactId);

    void setEncryptionMode(EncryptionMode mode);
    [[nodiscard]] KeyPair generateKeyPair();
    void uploadPublicKeyToServer(const std::string& publicKey);
    [[nodiscard]] std::string downloadContactPublicKey(const std::string& contactId);

    [[nodiscard]] bool sendMessage(const std::string& contactId, const std::string& text);
    [[nodiscard]] std::optional<Message> receiveMessage();

    [[nodiscard]] std::vector<Message> viewHistory(const std::string& contactId) const;
    [[nodiscard]] bool saveMessageToLocalHistory(const Message& message);
    [[nodiscard]] bool exportHistory(const std::string& contactId, ExportFormat format, const std::string& path) const;

private:
    CryptoService cryptoService_;
    TcpClient tcpClient_;
    EncryptionMode currentMode_;
};

}
