#include "client/ClientApp.hpp"

#include "common/Encoding.hpp"
#include "common/Logger.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <utility>

namespace chat {
namespace {

constexpr const char* kReset = "\x1b[0m";
constexpr const char* kBold = "\x1b[1m";
constexpr const char* kDim = "\x1b[2m";
constexpr const char* kBlue = "\x1b[38;5;39m";
constexpr const char* kCyan = "\x1b[38;5;45m";
constexpr const char* kGreen = "\x1b[38;5;78m";
constexpr const char* kYellow = "\x1b[38;5;221m";
constexpr const char* kRed = "\x1b[38;5;203m";
constexpr const char* kGray = "\x1b[38;5;246m";

ProtocolPacket makeRequest(
    const std::string& command,
    const std::string& sender,
    const std::string& receiver,
    const std::string& payload,
    bool encrypted = false
) {
    return ProtocolPacket{
        makeMessageId(),
        command,
        sender,
        receiver,
        payload,
        nowTimestamp(),
        encrypted
    };
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string value;
    std::getline(std::cin, value);
    return value;
}

std::string trim(std::string value) {
    auto notSpace = [](unsigned char c) {
        return std::isspace(c) == 0;
    };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), notSpace));
    value.erase(std::find_if(value.rbegin(), value.rend(), notSpace).base(), value.end());
    return value;
}

std::uint16_t readPort() {
    const auto raw = readLine("Port [5555]: ");
    if (raw.empty()) {
        return 5555;
    }
    try {
        const auto parsed = std::stoul(raw);
        if (parsed == 0 || parsed > 65535) {
            return 5555;
        }
        return static_cast<std::uint16_t>(parsed);
    } catch (...) {
        return 5555;
    }
}

}

ClientApp::ClientApp()
    : ClientApp("chat_data") {}

ClientApp::ClientApp(std::filesystem::path dataDirectory)
    : messageRepository_((dataDirectory / "messages.sqlite").string()),
      dataDirectory_(std::move(dataDirectory)),
      currentMode_(EncryptionMode::Symmetric) {}

void ClientApp::run() {
    Logger::info("Client application started");
    printBanner("SecureChat", "console chat with contacts, settings and live dialogs");
    const auto hostInput = readLine("Server host [127.0.0.1]: ");
    const auto host = hostInput.empty() ? "127.0.0.1" : hostInput;
    const auto port = readPort();

    if (!connectToServer(host, port)) {
        printStatus("error", "Cannot connect to server");
        return;
    }

    printStatus("ok", "Connected to " + host + ":" + std::to_string(port));

    while (currentLogin_.empty()) {
        printSection("Account");
        std::cout
            << "  [1] Register\n"
            << "  [2] Login\n"
            << "  [0] Exit\n"
            << "> ";
        std::string command;
        std::getline(std::cin, command);
        if (command == "0") {
            return;
        }

        UserCredentials credentials{
            readLine("Login: "),
            readLine("Password: ")
        };

        const bool ok = command == "1" ? registerUser(credentials) : loginUser(credentials);
        printStatus(ok ? "ok" : "error", ok ? "Request completed" : "Operation failed");
    }

    refreshContacts();
    runMainMenu();
    disconnectFromServer();
}

bool ClientApp::connectToServer(const std::string& host, std::uint16_t port) {
    return tcpClient_.connect(host, port);
}

void ClientApp::disconnectFromServer() {
    tcpClient_.disconnect();
}

bool ClientApp::registerUser(const UserCredentials& credentials) {
    const auto response = request(makeRequest("REGISTER", credentials.login, {}, credentials.password));
    return response && response->command == "OK";
}

bool ClientApp::loginUser(const UserCredentials& credentials) {
    const auto response = request(makeRequest("LOGIN", credentials.login, {}, credentials.password));
    if (response && response->command == "OK") {
        currentLogin_ = credentials.login;
        sessionToken_ = response->payload;
        refreshContacts();
        return true;
    }
    return false;
}

std::vector<Contact> ClientApp::listContacts() const {
    return contacts_;
}

std::optional<Contact> ClientApp::findContact(const std::string& contactId) {
    const auto local = std::find_if(contacts_.begin(), contacts_.end(), [&](const Contact& contact) {
        return contact.login == contactId || contact.contactId == contactId;
    });
    if (local != contacts_.end()) {
        return *local;
    }
    return contactFromServer(contactId);
}

bool ClientApp::addContact(const std::string& contactId) {
    const auto target = trim(contactId);
    if (target.empty() || target == currentLogin_) {
        lastOperationMessage_ = target == currentLogin_
            ? "You cannot add yourself"
            : "Contact login cannot be empty";
        return false;
    }

    const auto response = request(makeRequest("ADD_CONTACT", currentLogin_, target, authorizedPayload()));
    if (!response || response->command != "OK") {
        lastOperationMessage_ = response ? response->payload : "Server did not answer";
        return false;
    }
    if (const auto contact = contactFromServer(target)) {
        contacts_.push_back(*contact);
    } else {
        contacts_.push_back(Contact{target, target, downloadContactPublicKey(target)});
    }
    return true;
}

bool ClientApp::deleteContact(const std::string& contactId) {
    const auto response = request(makeRequest("DELETE_CONTACT", currentLogin_, contactId, authorizedPayload()));
    if (!response || response->command != "OK") {
        lastOperationMessage_ = response ? response->payload : "Server did not answer";
        return false;
    }
    std::erase_if(contacts_, [&](const Contact& contact) {
        return contact.login == contactId || contact.contactId == contactId;
    });
    return true;
}

void ClientApp::setEncryptionMode(EncryptionMode mode) {
    currentMode_ = mode;
    cryptoService_.setEncryptionMode(mode);
}

KeyPair ClientApp::generateKeyPair() {
    auto keys = cryptoService_.generateKeyPair();
    publicKey_ = keys.publicKey;
    privateKey_ = keys.privateKey;

    if (!currentLogin_.empty() && !keys.privateKey.empty()) {
        std::filesystem::create_directories(dataDirectory_);
        const auto path = dataDirectory_ / (currentLogin_ + "_private_key.pem");
        std::ofstream output(path);
        output << keys.privateKey;
        output.close();
        std::error_code error;
        std::filesystem::permissions(
            path,
            std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
            std::filesystem::perm_options::replace,
            error
        );
    }

    cryptoService_.setAsymmetricKeys({}, privateKey_);
    return keys;
}

bool ClientApp::uploadPublicKeyToServer(const std::string& publicKey) {
    const auto response = request(makeRequest("UPLOAD_KEY", currentLogin_, {}, authorizedPayload(publicKey)));
    if (!response || response->command != "OK") {
        lastOperationMessage_ = response ? response->payload : "Server did not answer";
        return false;
    }
    refreshContacts();
    lastOperationMessage_ = "Public key uploaded";
    return true;
}

std::string ClientApp::downloadContactPublicKey(const std::string& contactId) {
    const auto response = request(makeRequest("GET_KEY", currentLogin_, contactId, authorizedPayload()));
    if (response && response->command == "PUBLIC_KEY") {
        return response->payload;
    }
    return {};
}

bool ClientApp::sendMessage(const std::string& contactId, const std::string& text) {
    if (currentMode_ == EncryptionMode::Asymmetric) {
        std::string reason;
        if (!ensureAsymmetricReady(contactId, &reason)) {
            lastOperationMessage_ = std::move(reason);
            return false;
        }
    }

    const auto cipherText = cryptoService_.encryptMessage(text);
    if (cipherText.empty()) {
        lastOperationMessage_ = currentMode_ == EncryptionMode::Asymmetric
            ? "Encryption failed. Make sure both users have valid RSA keys and try /refresh."
            : "Encryption failed. Check the shared key.";
        return false;
    }

    const auto packet = makeRequest("SEND", currentLogin_, contactId, authorizedPayload(cipherText), true);
    const auto response = request(packet);
    if (!response || response->command != "OK") {
        lastOperationMessage_ = response ? response->payload : "Server did not answer";
        return false;
    }

    lastOperationMessage_ = "Message sent";
    return saveMessageToLocalHistory(Message{
        packet.messageId,
        currentLogin_,
        contactId,
        text,
        packet.timestamp,
        false
    });
}

std::optional<Message> ClientApp::receiveMessage() {
    const auto response = request(makeRequest("POLL", currentLogin_, {}, authorizedPayload()));
    if (!response || response->command != "MESSAGE") {
        return std::nullopt;
    }

    const auto plainText = response->encrypted
        ? cryptoService_.decryptMessage(response->payload)
        : response->payload;
    if (plainText.empty() && !response->payload.empty()) {
        return std::nullopt;
    }

    Message message{
        response->messageId,
        response->senderId,
        response->receiverId,
        plainText,
        response->timestamp,
        false
    };
    (void)saveMessageToLocalHistory(message);
    return message;
}

std::vector<Message> ClientApp::viewHistory(const std::string& contactId) const {
    return messageRepository_.loadHistory(contactId);
}

bool ClientApp::saveMessageToLocalHistory(const Message& message) {
    return messageRepository_.saveMessage(message);
}

bool ClientApp::exportHistory(const std::string& contactId, ExportFormat format, const std::string& path) const {
    return messageRepository_.exportHistory(contactId, format, path);
}

std::optional<ProtocolPacket> ClientApp::request(const ProtocolPacket& packet) {
    if (!tcpClient_.isConnected() || !tcpClient_.sendPacket(packet)) {
        return std::nullopt;
    }
    return tcpClient_.receivePacket();
}

std::string ClientApp::authorizedPayload(const std::string& body) const {
    return sessionToken_ + "\n" + body;
}

void ClientApp::runMainMenu() {
    bool running = true;
    while (running) {
        drainIncomingMessages();
        showHome();
        std::cout << "> ";

        std::string command;
        std::getline(std::cin, command);
        command = trim(command);

        if (command == "0" || command == "quit" || command == "exit") {
            running = false;
        } else if (command == "1" || command == "contacts") {
            contactsMenu();
        } else if (command == "2" || command == "messages") {
            contactsMenu();
        } else if (command == "3" || command == "settings") {
            settingsMenu();
        } else if (command == "4" || command == "refresh") {
            refreshContacts();
            printStatus("ok", "Contacts and inbox refreshed");
        } else {
            printStatus("warn", "Unknown command");
        }
    }
}

void ClientApp::showHome() const {
    printBanner("SecureChat", "logged in as " + currentLogin_);
    std::cout
        << kBold << kCyan << "[Messages]" << kReset << ' '
        << kGray << "open a contact and work inside one dialog at a time" << kReset << "\n";
    if (contacts_.empty()) {
        std::cout << "  no contacts yet\n";
    } else {
        const auto count = std::min<std::size_t>(contacts_.size(), 5);
        for (std::size_t i = 0; i < count; ++i) {
            const auto history = recentHistory(contacts_[i].login, 1);
            std::cout << "  [" << (i + 1) << "] " << contacts_[i].login;
            if (!history.empty()) {
                std::cout << kGray << "  last: " << history.back().text << kReset;
            }
            std::cout << '\n';
        }
    }

    std::cout
        << "\n" << kBold << kBlue << "[Blocks]" << kReset << "\n"
        << "  [1] Contacts\n"
        << "  [2] Messages\n"
        << "  [3] Settings\n"
        << "  [4] Refresh\n"
        << "  [0] Exit\n";
}

void ClientApp::contactsMenu() {
    bool open = true;
    while (open) {
        refreshContacts();
        printBanner("Contacts", "manage contact list and open dialogs");
        if (contacts_.empty()) {
            std::cout << "  no contacts available\n";
        } else {
            for (std::size_t i = 0; i < contacts_.size(); ++i) {
                std::cout << "  [" << (i + 1) << "] " << contacts_[i].login << '\n';
            }
        }

        std::cout
            << "\n  [a] add contact\n"
            << "  [d] delete contact\n"
            << "  [f] find among my contacts\n"
            << "  [o] open chat\n"
            << "  [b] back\n"
            << "> ";

        std::string command;
        std::getline(std::cin, command);
        command = trim(command);

        if (command == "b" || command == "0") {
            open = false;
        } else if (command == "a") {
            const auto login = trim(readLine("Contact login: "));
            if (login == currentLogin_) {
                printStatus("error", "You cannot add yourself");
            } else {
                const bool added = addContact(login);
                printStatus(added ? "ok" : "error", added ? "Contact added" : "Unable to add contact");
            }
            refreshContacts();
        } else if (command == "d") {
            const auto login = trim(readLine("Contact login: "));
            const bool removed = deleteContact(login);
            printStatus(removed ? "ok" : "error", removed ? "Contact removed" : "Contact was not removed");
            refreshContacts();
        } else if (command == "f") {
            const auto login = trim(readLine("Find login: "));
            const auto contact = findContact(login);
            printStatus(contact ? "ok" : "warn", contact ? "Found contact: " + contact->login : "Only your own contacts are searchable here");
        } else if (command == "o") {
            std::string value = trim(readLine("Open by index or login: "));
            std::optional<Contact> contact;
            if (!value.empty() && std::all_of(value.begin(), value.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
                const auto index = static_cast<std::size_t>(std::stoul(value));
                if (index > 0 && index <= contacts_.size()) {
                    contact = contacts_[index - 1];
                }
            } else {
                contact = findContact(value);
            }

            if (contact) {
                openChat(*contact);
            } else {
                printStatus("warn", "Contact not found in your list");
            }
        } else if (!command.empty() && std::all_of(command.begin(), command.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) {
            const auto index = static_cast<std::size_t>(std::stoul(command));
            if (index > 0 && index <= contacts_.size()) {
                openChat(contacts_[index - 1]);
            } else {
                printStatus("warn", "No contact with this index");
            }
        } else {
            printStatus("warn", "Unknown command");
        }
    }
}

void ClientApp::settingsMenu() {
    bool open = true;
    while (open) {
        printBanner("Settings", currentMode_ == EncryptionMode::Symmetric ? "current mode: symmetric" : "current mode: asymmetric");
        std::cout
            << "  [1] Symmetric mode and shared key\n"
            << "  [2] Asymmetric mode and upload public key\n"
            << "  [3] Refresh contacts\n"
            << "  [b] back\n"
            << "> ";

        std::string command;
        std::getline(std::cin, command);
        command = trim(command);

        if (command == "b" || command == "0") {
            open = false;
        } else if (command == "1") {
            setEncryptionMode(EncryptionMode::Symmetric);
            cryptoService_.setPreSharedKey(readLine("Shared key: "));
            printStatus("ok", "Symmetric mode enabled");
        } else if (command == "2") {
            setEncryptionMode(EncryptionMode::Asymmetric);
            if (privateKey_.empty() || publicKey_.empty()) {
                const auto keys = generateKeyPair();
                const bool uploaded = uploadPublicKeyToServer(keys.publicKey);
                printStatus(uploaded ? "ok" : "error", uploaded ? "RSA key pair generated and public key uploaded" : "RSA key pair generated, but public key upload failed");
            } else {
                const bool uploaded = uploadPublicKeyToServer(publicKey_);
                printStatus(uploaded ? "ok" : "error", uploaded ? "Asymmetric mode enabled and existing public key uploaded again" : "Asymmetric mode enabled, but public key upload failed");
            }
        } else if (command == "3") {
            refreshContacts();
            printStatus("ok", "Contacts refreshed");
        } else {
            printStatus("warn", "Unknown command");
        }
    }
}

void ClientApp::openChat(const Contact& contact) {
    auto history = recentHistory(contact.login, 12);
    std::string notice;
    bool active = true;
    while (active) {
        drainIncomingMessages(&history, contact.login);
        renderChat(contact, history, notice);
        notice.clear();
        std::cout << "> ";

        std::string command;
        std::getline(std::cin, command);
        command = trim(command);

        if (command == "/back" || command == "/b") {
            active = false;
        } else if (command == "/mode") {
            notice = currentMode_ == EncryptionMode::Symmetric
                ? "Current mode: symmetric. Shared key must match on both clients."
                : "Current mode: asymmetric. Both users need RSA keys; if messages fail, use Settings and ask the contact to upload their public key.";
        } else if (command == "/refresh") {
            history = recentHistory(contact.login, 12);
            if (currentMode_ == EncryptionMode::Asymmetric) {
                std::string reason;
                notice = ensureAsymmetricReady(contact.login, &reason)
                    ? "History refreshed and asymmetric keys look ready"
                    : reason;
            } else {
                notice = "History refreshed";
            }
        } else if (command == "/receive") {
            const auto before = history.size();
            drainIncomingMessages(&history, contact.login);
            notice = history.size() == before ? "No new messages for this dialog" : "Incoming messages loaded";
        } else if (command == "/export") {
            const auto path = trim(readLine("CSV path: "));
            notice = exportHistory(contact.login, ExportFormat::Csv, path) ? "History exported" : "Export failed";
        } else if (command.empty()) {
            notice = "Enter a message or command";
        } else {
            const bool sent = sendMessage(contact.login, command);
            notice = sent ? lastOperationMessage_ : "Send failed: " + lastOperationMessage_;
            history = recentHistory(contact.login, 12);
        }
    }
}

void ClientApp::renderChat(const Contact& contact, const std::vector<Message>& history, const std::string& notice) const {
    printBanner("Chat: " + contact.login, currentMode_ == EncryptionMode::Symmetric ? "mode: symmetric" : "mode: asymmetric");
    std::cout << kDim << "  type text to send | /refresh | /receive | /export | /mode | /back" << kReset << "\n";
    if (currentMode_ == EncryptionMode::Asymmetric && (privateKey_.empty() || publicKey_.empty())) {
        std::cout << kYellow
                  << "  asymmetric mode needs your RSA key pair. Open Settings -> Asymmetric mode first."
                  << kReset << "\n";
    }
    std::cout << "\n";

    if (history.empty()) {
        std::cout << "  no messages yet\n";
    } else {
        for (const auto& message : history) {
            const bool mine = message.senderId == currentLogin_;
            std::cout << "  "
                      << (mine ? kGreen : kBlue)
                      << (mine ? "You" : message.senderId)
                      << kReset
                      << kGray << " [" << message.timestamp << "]" << kReset
                      << ": " << message.text << '\n';
        }
    }

    if (!notice.empty()) {
        std::cout << "\n";
        printStatus("info", notice);
    }
}

void ClientApp::printBanner(const std::string& title, const std::string& subtitle) const {
    std::cout
        << "\n" << kBold << kCyan
        << "============================================================\n"
        << " " << title << "\n"
        << "============================================================"
        << kReset << "\n";
    if (!subtitle.empty()) {
        std::cout << kGray << "  " << subtitle << kReset << "\n";
    }
}

void ClientApp::printSection(const std::string& title) const {
    std::cout << "\n" << kBold << kBlue << "[" << title << "]" << kReset << "\n";
}

void ClientApp::printStatus(const std::string& label, const std::string& message) const {
    const char* color = kGray;
    if (label == "ok") {
        color = kGreen;
    } else if (label == "error") {
        color = kRed;
    } else if (label == "warn") {
        color = kYellow;
    } else if (label == "info") {
        color = kBlue;
    }
    std::cout << color << "[" << label << "] " << kReset << message << "\n";
}

void ClientApp::refreshContacts() {
    contacts_.clear();
    if (currentLogin_.empty() || sessionToken_.empty()) {
        return;
    }

    const auto response = request(makeRequest("LIST_CONTACTS", currentLogin_, {}, authorizedPayload()));
    if (!response || response->command != "CONTACT_LIST" || response->payload.empty()) {
        return;
    }

    std::istringstream input(response->payload);
    std::string line;
    while (std::getline(input, line)) {
        const auto separator = line.find('\t');
        const auto login = separator == std::string::npos ? line : line.substr(0, separator);
        const auto publicKey = separator == std::string::npos ? std::string{} : line.substr(separator + 1);
        if (!login.empty()) {
            contacts_.push_back(Contact{login, login, publicKey});
        }
    }
}

void ClientApp::drainIncomingMessages(std::vector<Message>* activeConversation, const std::string& activeContact) {
    while (true) {
        const auto response = request(makeRequest("POLL", currentLogin_, {}, authorizedPayload()));
        if (!response || response->command != "MESSAGE") {
            break;
        }

        const auto plainText = response->encrypted
            ? cryptoService_.decryptMessage(response->payload)
            : response->payload;
        if (plainText.empty() && !response->payload.empty()) {
            continue;
        }

        Message message{
            response->messageId,
            response->senderId,
            response->receiverId,
            plainText,
            response->timestamp,
            false
        };
        (void)saveMessageToLocalHistory(message);

        if (activeConversation != nullptr &&
            (message.senderId == activeContact || message.receiverId == activeContact)) {
            activeConversation->push_back(message);
            if (activeConversation->size() > 12) {
                activeConversation->erase(activeConversation->begin(), activeConversation->end() - 12);
            }
        }
    }
}

std::vector<Message> ClientApp::recentHistory(const std::string& contactId, std::size_t limit) const {
    auto history = viewHistory(contactId);
    if (history.size() > limit) {
        history.erase(history.begin(), history.end() - static_cast<std::ptrdiff_t>(limit));
    }
    return history;
}

std::optional<Contact> ClientApp::contactFromServer(const std::string& contactId) {
    const auto response = request(makeRequest("FIND_CONTACT", currentLogin_, contactId, authorizedPayload()));
    if (!response || response->command != "CONTACT") {
        return std::nullopt;
    }
    const auto separator = response->payload.find('\n');
    const auto login = separator == std::string::npos ? response->payload : response->payload.substr(0, separator);
    const auto publicKey = separator == std::string::npos ? std::string{} : response->payload.substr(separator + 1);
    return Contact{login, login, publicKey};
}

bool ClientApp::ensureAsymmetricReady(const std::string& contactId, std::string* reason) {
    if (privateKey_.empty() || publicKey_.empty()) {
        if (reason != nullptr) {
            *reason = "Asymmetric mode is enabled, but your RSA key pair is not ready. Open Settings -> Asymmetric mode to generate and upload it.";
        }
        return false;
    }

    const auto publicKey = downloadContactPublicKey(contactId);
    if (publicKey.empty()) {
        if (reason != nullptr) {
            *reason = "Contact \"" + contactId + "\" has no uploaded public key yet. Ask them to enable asymmetric mode in Settings, then use /refresh.";
        }
        return false;
    }

    cryptoService_.setAsymmetricKeys(publicKey, privateKey_);
    if (reason != nullptr) {
        *reason = "Asymmetric keys are ready";
    }
    return true;
}

}
