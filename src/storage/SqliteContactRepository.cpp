#include "storage/SqliteContactRepository.hpp"

#include <utility>

namespace chat {

SqliteContactRepository::SqliteContactRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteContactRepository::addContact(const std::string& ownerLogin, const Contact& contact) {
    (void)ownerLogin;
    (void)contact;
    return false;
}

bool SqliteContactRepository::deleteContact(const std::string& ownerLogin, const std::string& contactLogin) {
    (void)ownerLogin;
    (void)contactLogin;
    return false;
}

std::optional<Contact> SqliteContactRepository::findContact(const std::string& ownerLogin, const std::string& contactLogin) const {
    (void)ownerLogin;
    (void)contactLogin;
    return std::nullopt;
}

std::vector<Contact> SqliteContactRepository::listContacts(const std::string& ownerLogin) const {
    (void)ownerLogin;
    return {};
}

}