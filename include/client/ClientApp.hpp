#pragma once

#include "common/Types.hpp"
#include "crypto/CryptoService.hpp"
#include "network/TcpClient.hpp"
#include "storage/SqliteMessageRepository.hpp"

#include <optional>
#include <filesystem>
#include <string>
#include <vector>

namespace chat {

class ClientApp {
public:
    ClientApp();
    explicit ClientApp(std::filesystem::path dataDirectory);

    void run();
    [[nodiscard]] bool connectToServer(const std::string& host, std::uint16_t port);
    void disconnectFromServer();

    [[nodiscard]] bool registerUser(const UserCredentials& credentials);
    [[nodiscard]] bool loginUser(const UserCredentials& credentials);

    [[nodiscard]] std::vector<Contact> listContacts() const;
    [[nodiscard]] std::optional<Contact> findContact(const std::string& contactId);
    [[nodiscard]] bool addContact(const std::string& contactId);
    [[nodiscard]] bool deleteContact(const std::string& contactId);

    void setEncryptionMode(EncryptionMode mode);
    [[nodiscard]] KeyPair generateKeyPair();
    [[nodiscard]] bool uploadPublicKeyToServer(const std::string& publicKey);
    [[nodiscard]] std::string downloadContactPublicKey(const std::string& contactId);

    [[nodiscard]] bool sendMessage(const std::string& contactId, const std::string& text);
    [[nodiscard]] std::optional<Message> receiveMessage();

    [[nodiscard]] std::vector<Message> viewHistory(const std::string& contactId) const;
    [[nodiscard]] bool saveMessageToLocalHistory(const Message& message);
    [[nodiscard]] bool exportHistory(const std::string& contactId, ExportFormat format, const std::string& path) const;

private:
    void runMainMenu();
    void showHome() const;
    void contactsMenu();
    void settingsMenu();
    void openChat(const Contact& contact);
    void renderChat(const Contact& contact, const std::vector<Message>& history, const std::string& notice = {}) const;
    void printBanner(const std::string& title, const std::string& subtitle = {}) const;
    void printSection(const std::string& title) const;
    void printStatus(const std::string& label, const std::string& message) const;
    void refreshContacts();
    void drainIncomingMessages(std::vector<Message>* activeConversation = nullptr, const std::string& activeContact = {});
    [[nodiscard]] std::vector<Message> recentHistory(const std::string& contactId, std::size_t limit = 12) const;
    [[nodiscard]] std::optional<Contact> contactFromServer(const std::string& contactId);
    [[nodiscard]] bool ensureAsymmetricReady(const std::string& contactId, std::string* reason = nullptr);
    [[nodiscard]] std::optional<ProtocolPacket> request(const ProtocolPacket& packet);
    [[nodiscard]] std::string authorizedPayload(const std::string& body = {}) const;

    CryptoService cryptoService_;
    TcpClient tcpClient_;
    SqliteMessageRepository messageRepository_;
    std::filesystem::path dataDirectory_;
    std::vector<Contact> contacts_;
    std::string currentLogin_;
    std::string sessionToken_;
    std::string publicKey_;
    std::string privateKey_;
    std::string lastOperationMessage_;
    EncryptionMode currentMode_;
};

}
