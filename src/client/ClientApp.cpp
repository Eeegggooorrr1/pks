#include "client/ClientApp.hpp"

#include "common/Logger.hpp"

#include <iostream>
#include <utility>

namespace chat {

ClientApp::ClientApp()
    : currentMode_(EncryptionMode::Symmetric) {}

void ClientApp::run() {
    Logger::info("Client application started");
    std::cout << "Client application started\n";
}

bool ClientApp::registerUser(const UserCredentials& credentials) {
    (void)credentials;
    return false;
}

bool ClientApp::loginUser(const UserCredentials& credentials) {
    (void)credentials;
    return false;
}

std::optional<Contact> ClientApp::findContact(const std::string& contactId) const {
    (void)contactId;
    return std::nullopt;
}

bool ClientApp::addContact(const std::string& contactId) {
    (void)contactId;
    return false;
}

bool ClientApp::deleteContact(const std::string& contactId) {
    (void)contactId;
    return false;
}

void ClientApp::setEncryptionMode(EncryptionMode mode) {
    currentMode_ = mode;
    cryptoService_.setEncryptionMode(mode);
}

KeyPair ClientApp::generateKeyPair() {
    return cryptoService_.generateKeyPair();
}

void ClientApp::uploadPublicKeyToServer(const std::string& publicKey) {
    cryptoService_.uploadPublicKeyToServer(publicKey);
}

std::string ClientApp::downloadContactPublicKey(const std::string& contactId) {
    return cryptoService_.downloadContactPublicKey(contactId);
}

bool ClientApp::sendMessage(const std::string& contactId, const std::string& text) {
    (void)contactId;
    (void)text;
    return false;
}

std::optional<Message> ClientApp::receiveMessage() {
    return std::nullopt;
}

std::vector<Message> ClientApp::viewHistory(const std::string& contactId) const {
    (void)contactId;
    return {};
}

bool ClientApp::saveMessageToLocalHistory(const Message& message) {
    (void)message;
    return false;
}

bool ClientApp::exportHistory(const std::string& contactId, ExportFormat format, const std::string& path) const {
    (void)contactId;
    (void)format;
    (void)path;
    return false;
}

}
