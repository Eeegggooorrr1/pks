#include "storage/SqliteUserRepository.hpp"

#include <utility>

namespace chat {

SqliteUserRepository::SqliteUserRepository(std::string databasePath)
    : databasePath_(std::move(databasePath)) {}

bool SqliteUserRepository::registerUser(const UserCredentials& credentials) {
    (void)credentials;
    return false;
}

bool SqliteUserRepository::authenticateUser(const UserCredentials& credentials) {
    (void)credentials;
    return false;
}

std::optional<UserProfile> SqliteUserRepository::findUserByLogin(const std::string& login) const {
    (void)login;
    return std::nullopt;
}

}
