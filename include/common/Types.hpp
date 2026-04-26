#pragma once

#include <string>

namespace chat {

enum class EncryptionMode {
    Symmetric,
    Asymmetric
};

enum class ExportFormat {
    Text,
    Csv
};

struct UserCredentials {
    std::string login;
    std::string password;
};

struct UserProfile {
    std::string userId;
    std::string login;
};

struct Contact {
    std::string contactId;
    std::string login;
    std::string publicKey;
};

struct KeyPair {
    std::string publicKey;
    std::string privateKey;
};

struct Message {
    std::string messageId;
    std::string senderId;
    std::string receiverId;
    std::string text;
    std::string timestamp;
    bool encrypted{false};
};

}
