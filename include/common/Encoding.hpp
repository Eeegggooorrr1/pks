#pragma once

#include <string>

namespace chat {

[[nodiscard]] std::string percentEncode(const std::string& value);
[[nodiscard]] std::string percentDecode(const std::string& value);

[[nodiscard]] std::string base64Encode(const std::string& value);
[[nodiscard]] std::string base64Decode(const std::string& value);

[[nodiscard]] std::string randomHex(std::size_t byteCount);
[[nodiscard]] std::string sha256Hex(const std::string& value);
[[nodiscard]] std::string nowTimestamp();
[[nodiscard]] std::string makeMessageId();

}
