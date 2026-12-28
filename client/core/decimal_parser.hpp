#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace florr::client::core {

enum class DecimalParseError : std::uint32_t {
  None = 0,
  InvalidArgument = 28,
  ResultOutOfRange = 68,
};

// Typed result used by the candidate runtime. `end` is a byte index into the
// supplied view, not a linear-memory address.
struct ParsedDecimal32 {
  std::size_t end{};
  DecimalParseError error{DecimalParseError::InvalidArgument};
  std::int32_t value{};

  [[nodiscard]] bool ok() const noexcept {
    return error == DecimalParseError::None;
  }
};

// Parse one signed decimal i32 value from the bounded view. The accepted
// grammar matches the client parser: optional '-' followed by one or more
// decimal digits; parsing stops at the first non-digit after a valid prefix.
ParsedDecimal32 parse_signed_decimal32(std::string_view input) noexcept;

}  // namespace florr::client::core
