#pragma once

#include "storage/IUserRepository.hpp"

#include <string>

namespace chat {

class SqliteUserRepository final : public IUserRepository {
public:
    explicit SqliteUserRepository(std::string databasePath = {});

    [[nodiscard]] bool registerUser(const UserCredentials& credentials) override;
    [[nodiscard]] bool authenticateUser(const UserCredentials& credentials) override;
    [[nodiscard]] std::optional<UserProfile> findUserByLogin(const std::string& login) const override;

private:
    std::string databasePath_;
};

}
