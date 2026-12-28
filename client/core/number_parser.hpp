#pragma once

#include <cstddef>
#include <string_view>

namespace florr::client::core {

// A bounded number parse never reads past the supplied view. `end` is the
// first unconsumed byte index, and is zero when no token is recognized.
struct NumberParseResult {
  double value{};
  std::size_t end{};
  bool recognized{};
  bool range_error{};

  [[nodiscard]] bool ok() const noexcept {
    return recognized && !range_error;
  }
};

// Parse the C-family floating-point grammar used by the client. The Emscripten
// libc implementation supplies decimal and hexadecimal forms, signs,
// infinity, and NaN payload syntax; parsing stops at the first unconsumed byte.
[[nodiscard]] NumberParseResult parse_number(std::string_view input) noexcept;

// Narrow the Emscripten binary128 long double with the compiler-rt conversion
// used by the generated client.
[[nodiscard]] double narrow_extended(long double value) noexcept;

}  // namespace florr::client::core
