#include "storage/SqliteMessageRepository.hpp"
#include "tests/test_helpers.hpp"

#include <filesystem>
#include <iostream>

int main() {
    const test_support::TempDirectory tempDir("scenario-export");
    const auto dir = tempDir.path();
    chat::SqliteMessageRepository repository((dir / "messages.sqlite").string());

    if (!repository.saveMessage({"s1", "alice", "bob", "first", "1", false})) {
        return 1;
    }
    if (!repository.saveMessage({"s2", "bob", "alice", "second", "2", false})) {
        return 2;
    }
    if (repository.loadHistory("bob").size() != 2) {
        return 3;
    }

    const auto csv = dir / "history.csv";
    if (!repository.exportHistory("bob", chat::ExportFormat::Csv, csv.string()) || !std::filesystem::exists(csv)) {
        return 4;
    }

    std::cout << "history export scenario passed\n";
}
