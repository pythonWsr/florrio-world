#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace florr::client::core {

struct WordPair {
  std::uint32_t low{};
  std::uint32_t high{};
};

[[nodiscard]] WordPair shift_word_pair_left(WordPair value,
                                            std::uint32_t distance) noexcept;
[[nodiscard]] WordPair shift_word_pair_right(WordPair value,
                                             std::uint32_t distance) noexcept;

struct UnsignedParseResult {
  std::uint64_t value{};
  std::size_t end{};
  bool recognized{};
  bool overflow{};
};

// Emscripten's strtoull provides leading whitespace, an optional sign, base
// autodetection and saturation on overflow. `end` counts consumed bytes and
// remains zero if no token is recognized.
[[nodiscard]] UnsignedParseResult parse_unsigned(
    std::string_view input, std::uint32_t base = 0) noexcept;

// Returns exactly four ASCII decimal digits. Values outside [0, 9999] trap,
// matching the caller contract of the original fixed-width writer.
[[nodiscard]] std::array<char, 4> format_four_decimal_digits(
    std::uint32_t value) noexcept;

// f968's default double insertion into a string stream. The classic locale and
// default precision of six significant digits are supplied by Emscripten's
// standard C++ stream implementation, including its ownership and destruction.
[[nodiscard]] std::string format_stream_number(double value);

// Decode ios_base::basefield flags into a numeric radix.
[[nodiscard]] std::uint32_t stream_base_value(
    std::uint32_t format_flags) noexcept;

// Return the first position whose byte differs from expected, or the span
// length when every byte matches.
[[nodiscard]] std::size_t scan_first_different(
    std::span<const std::uint8_t> bytes, std::uint8_t expected) noexcept;

std::uint32_t stream_base(std::uint32_t format_flags) noexcept;

}  // namespace florr::client::core
