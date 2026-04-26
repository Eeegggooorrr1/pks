#pragma once

#include "common/Types.hpp"

#include <optional>
#include <string>

namespace chat {

class IUserRepository {
public:
    virtual ~IUserRepository() = default;

    [[nodiscard]] virtual bool registerUser(const UserCredentials& credentials) = 0;
    [[nodiscard]] virtual bool authenticateUser(const UserCredentials& credentials) = 0;
    [[nodiscard]] virtual std::optional<UserProfile> findUserByLogin(const std::string& login) const = 0;
};

}
