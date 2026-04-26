#pragma once

#include "storage/IContactRepository.hpp"

#include <string>

namespace chat {

class SqliteContactRepository final : public IContactRepository {
public:
    explicit SqliteContactRepository(std::string databasePath = {});

    [[nodiscard]] bool addContact(const std::string& ownerLogin, const Contact& contact) override;
    [[nodiscard]] bool deleteContact(const std::string& ownerLogin, const std::string& contactLogin) override;
    [[nodiscard]] std::optional<Contact> findContact(const std::string& ownerLogin, const std::string& contactLogin) const override;
    [[nodiscard]] std::vector<Contact> listContacts(const std::string& ownerLogin) const override;

private:
    std::string databasePath_;
};

}
