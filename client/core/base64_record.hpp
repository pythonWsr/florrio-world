#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace florr::client::core {

// Shared storage encoding: URL-safe digits are accepted while decoding, and
// the first padding or non-alphabet character ends the readable prefix.
inline std::vector<std::byte> decode_base64_record(std::string_view encoded) {
  const auto digit = [](unsigned char character) noexcept {
    if (character >= 'A' && character <= 'Z') return character - 'A';
    if (character >= 'a' && character <= 'z') return character - 'a' + 26;
    if (character >= '0' && character <= '9') return character - '0' + 52;
    if (character == '+' || character == '-') return 62;
    if (character == '/' || character == '_') return 63;
    return -1;
  };
  std::vector<std::byte> decoded;
  decoded.reserve(encoded.size() / 4 * 3 + 2);
  std::uint32_t pending{};
  unsigned bits{};
  for (const unsigned char character : encoded) {
    const int value = digit(character);
    if (value < 0) break;
    pending = (pending << 6) | static_cast<unsigned>(value);
    bits += 6;
    if (bits < 8) continue;
    bits -= 8;
    decoded.push_back(static_cast<std::byte>((pending >> bits) & 255u));
  }
  return decoded;
}

inline std::string encode_base64_record(std::span<const std::byte> bytes) {
  constexpr std::string_view alphabet =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string encoded;
  const auto groups = bytes.size() / 3 + (bytes.size() % 3 != 0);
  if (groups > encoded.max_size() / 4) std::terminate();
  encoded.reserve(groups * 4);
  for (std::size_t index = 0; index < bytes.size(); index += 3) {
    const auto remaining = bytes.size() - index;
    const auto first = std::to_integer<unsigned>(bytes[index]);
    const auto second =
        remaining > 1 ? std::to_integer<unsigned>(bytes[index + 1]) : 0u;
    const auto third =
        remaining > 2 ? std::to_integer<unsigned>(bytes[index + 2]) : 0u;
    encoded.push_back(alphabet[first >> 2]);
    encoded.push_back(alphabet[((first & 3) << 4) | (second >> 4)]);
    encoded.push_back(remaining > 1
                          ? alphabet[((second & 15) << 2) | (third >> 6)]
                          : '=');
    encoded.push_back(remaining > 2 ? alphabet[third & 63] : '=');
  }
  return encoded;
}

}  // namespace florr::client::core
