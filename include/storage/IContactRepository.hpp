#pragma once

#include "common/Types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace chat {

class IContactRepository {
public:
    virtual ~IContactRepository() = default;

    [[nodiscard]] virtual bool addContact(const std::string& ownerLogin, const Contact& contact) = 0;
    [[nodiscard]] virtual bool deleteContact(const std::string& ownerLogin, const std::string& contactLogin) = 0;
    [[nodiscard]] virtual std::optional<Contact> findContact(const std::string& ownerLogin, const std::string& contactLogin) const = 0;
    [[nodiscard]] virtual std::vector<Contact> listContacts(const std::string& ownerLogin) const = 0;
};

}
