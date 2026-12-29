#pragma once

#include <cstddef>
#include <string_view>

namespace florr::client::core {

inline constexpr std::size_t nickname_minimum_bytes = 3;
inline constexpr std::size_t nickname_maximum_bytes = 13;

enum class NicknameRejection {
  none,
  raw_length,
  invalid_character,
  adjacent_separators,
  banned_word,
  reserved_name,
  normalized_length,
};

// Validation uses the raw byte length; normalization never changes the request.
[[nodiscard]] NicknameRejection validate_nickname(std::string_view raw);

}  // namespace florr::client::core
