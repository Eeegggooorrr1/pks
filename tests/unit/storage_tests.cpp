#include <catch2/catch_test_macros.hpp>

#include "common/Encoding.hpp"
#include "storage/FileMessageRepository.hpp"
#include "storage/SqliteContactRepository.hpp"
#include "storage/SqliteMessageRepository.hpp"
#include "storage/SqliteUserRepository.hpp"
#include "tests/test_helpers.hpp"

#include <filesystem>
#include <fstream>

TEST_CASE("SqliteUserRepository handles registration and authentication cases", "[storage][users]") {
    const test_support::TempDirectory tempDir("users");
    const auto dir = tempDir.path();
    chat::SqliteUserRepository repository((dir / "users.sqlite").string());

    REQUIRE(repository.registerUser({"alice", "pass"}));
    REQUIRE(repository.authenticateUser({"alice", "pass"}));
    REQUIRE_FALSE(repository.authenticateUser({"alice", "wrong"}));
    REQUIRE_FALSE(repository.authenticateUser({"missing", "pass"}));
    REQUIRE_FALSE(repository.registerUser({"alice", "pass"}));
    REQUIRE_FALSE(repository.registerUser({"", "pass"}));
    REQUIRE_FALSE(repository.registerUser({"blank", ""}));

    const auto profile = repository.findUserByLogin("alice");
    REQUIRE(profile.has_value());
    REQUIRE(profile->login == "alice");
    REQUIRE_FALSE(repository.findUserByLogin("missing").has_value());
}

TEST_CASE("SqliteUserRepository persists users across instances", "[storage][users]") {
    const test_support::TempDirectory tempDir("users-persist");
    const auto dir = tempDir.path();
    const auto database = (dir / "users.sqlite").string();

    {
        chat::SqliteUserRepository repository(database);
        REQUIRE(repository.registerUser({"persisted", "pass"}));
    }

    chat::SqliteUserRepository reopened(database);
    REQUIRE(reopened.authenticateUser({"persisted", "pass"}));
    REQUIRE_FALSE(reopened.authenticateUser({"persisted", "bad"}));
    REQUIRE(reopened.findUserByLogin("persisted").has_value());
}

TEST_CASE("SqliteContactRepository manages contact lifecycle", "[storage][contacts]") {
    const test_support::TempDirectory tempDir("contacts");
    const auto dir = tempDir.path();
    chat::SqliteContactRepository repository((dir / "contacts.sqlite").string());

    REQUIRE(repository.listContacts("alice").empty());
    REQUIRE(repository.addContact("alice", {"bob", "bob", "pk1"}));
    REQUIRE(repository.addContact("alice", {"carol", "carol", "pk2"}));
    REQUIRE(repository.listContacts("alice").size() == 2);

    const auto bob = repository.findContact("alice", "bob");
    REQUIRE(bob.has_value());
    REQUIRE(bob->publicKey == "pk1");
    REQUIRE_FALSE(repository.findContact("alice", "missing").has_value());

    REQUIRE(repository.addContact("alice", {"bob", "bob", "updated"}));
    REQUIRE(repository.findContact("alice", "bob")->publicKey == "updated");

    REQUIRE(repository.deleteContact("alice", "bob"));
    REQUIRE_FALSE(repository.findContact("alice", "bob").has_value());
    REQUIRE(repository.deleteContact("alice", "missing"));
}

TEST_CASE("SqliteContactRepository isolates owners and persists updates", "[storage][contacts]") {
    const test_support::TempDirectory tempDir("contacts-persist");
    const auto dir = tempDir.path();
    const auto database = (dir / "contacts.sqlite").string();

    {
        chat::SqliteContactRepository repository(database);
        REQUIRE(repository.addContact("alice", {"bob", "bob", "alice-bob-key"}));
        REQUIRE(repository.addContact("bob", {"alice", "alice", "bob-alice-key"}));
    }

    chat::SqliteContactRepository reopened(database);
    REQUIRE(reopened.listContacts("alice").size() == 1);
    REQUIRE(reopened.listContacts("bob").size() == 1);
    REQUIRE(reopened.findContact("alice", "bob")->publicKey == "alice-bob-key");
    REQUIRE(reopened.findContact("bob", "alice")->publicKey == "bob-alice-key");
    REQUIRE_FALSE(reopened.findContact("carol", "bob").has_value());
}

TEST_CASE("SqliteMessageRepository saves loads and exports histories", "[storage][messages][sqlite]") {
    const test_support::TempDirectory tempDir("sqlite-messages");
    const auto dir = tempDir.path();
    chat::SqliteMessageRepository repository((dir / "messages.sqlite").string());

    REQUIRE(repository.loadHistory("bob").empty());
    REQUIRE(repository.saveMessage({"m1", "alice", "bob", "hello", "100", false}));
    REQUIRE(repository.saveMessage({"m2", "bob", "alice", "reply", "101", false}));
    REQUIRE(repository.saveMessage({"m3", "carol", "dave", "other", "102", true}));
    REQUIRE(repository.loadHistory("bob").size() == 2);
    REQUIRE(repository.loadHistory("").size() == 3);

    REQUIRE(repository.saveMessage({"m1", "alice", "bob", "updated", "103", false}));
    const auto bobHistory = repository.loadHistory("bob");
    REQUIRE(bobHistory.size() == 2);
    REQUIRE(bobHistory.back().text == "updated");

    const auto csv = dir / "history.csv";
    REQUIRE(repository.exportHistory("bob", chat::ExportFormat::Csv, csv.string()));
    REQUIRE(std::filesystem::exists(csv));

    const auto txt = dir / "history.txt";
    REQUIRE(repository.exportHistory("bob", chat::ExportFormat::Text, txt.string()));
    REQUIRE(std::filesystem::exists(txt));
    REQUIRE_FALSE(repository.exportHistory("bob", chat::ExportFormat::Csv, (dir / "missing" / "x.csv").string()));
}

TEST_CASE("SqliteMessageRepository preserves encrypted and special messages", "[storage][messages][sqlite]") {
    const test_support::TempDirectory tempDir("sqlite-special");
    const auto dir = tempDir.path();
    const auto database = (dir / "messages.sqlite").string();

    {
        chat::SqliteMessageRepository repository(database);
        REQUIRE(repository.saveMessage({"m-special", "alice", "bob", "line1\nline2,quoted", "200", true}));
    }

    chat::SqliteMessageRepository reopened(database);
    const auto history = reopened.loadHistory("bob");
    REQUIRE(history.size() == 1);
    REQUIRE(history.front().encrypted);
    REQUIRE(history.front().text == "line1\nline2,quoted");

    const auto csv = dir / "special.csv";
    REQUIRE(reopened.exportHistory("bob", chat::ExportFormat::Csv, csv.string()));
    std::ifstream input(csv);
    const std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    input.close();
    REQUIRE(content.find("\"line1") != std::string::npos);
}

TEST_CASE("FileMessageRepository keeps a file based history", "[storage][messages][file]") {
    const test_support::TempDirectory tempDir("file-messages");
    const auto dir = tempDir.path();
    chat::FileMessageRepository repository(dir.string());

    REQUIRE(repository.loadHistory("alice").empty());
    REQUIRE(repository.saveMessage({"f1", "alice", "bob", "one", "1", false}));
    REQUIRE(repository.saveMessage({"f2", "bob", "alice", "two", "2", false}));
    REQUIRE(repository.saveMessage({"f3", "carol", "dave", "three", "3", true}));
    REQUIRE(repository.loadHistory("alice").size() == 2);
    REQUIRE(repository.loadHistory("").size() == 3);

    const auto csv = dir / "file.csv";
    REQUIRE(repository.exportHistory("alice", chat::ExportFormat::Csv, csv.string()));
    REQUIRE(std::filesystem::exists(csv));

    const auto text = dir / "file.txt";
    REQUIRE(repository.exportHistory("alice", chat::ExportFormat::Text, text.string()));
    REQUIRE(std::filesystem::exists(text));

    std::ifstream input(csv);
    std::string content((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    input.close();
    REQUIRE(content.find("message_id") != std::string::npos);
    REQUIRE(content.find("one") != std::string::npos);
}

TEST_CASE("FileMessageRepository persists special characters and rejects bad paths", "[storage][messages][file]") {
    const test_support::TempDirectory tempDir("file-special");
    const auto dir = tempDir.path();

    {
        chat::FileMessageRepository repository(dir.string());
        REQUIRE(repository.saveMessage({"f-special", "alice", "bob", "line1\nline2|tab\tcomma,", "1", true}));
    }

    chat::FileMessageRepository reopened(dir.string());
    const auto history = reopened.loadHistory("bob");
    REQUIRE(history.size() == 1);
    REQUIRE(history.front().encrypted);
    REQUIRE(history.front().text == "line1\nline2|tab\tcomma,");
    REQUIRE_FALSE(reopened.exportHistory("bob", chat::ExportFormat::Csv, (dir / "missing" / "x.csv").string()));
}


