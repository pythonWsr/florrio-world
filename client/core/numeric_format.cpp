#include "core/numeric_format.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <locale>
#include <sstream>
#include <string>
#include <utility>

namespace florr::client::core {
namespace {

constexpr std::uint32_t kIosBasefield = 74u;  // dec | oct | hex.

WordPair from_u64(std::uint64_t value) noexcept {
  return {static_cast<std::uint32_t>(value),
          static_cast<std::uint32_t>(value >> 32)};
}

std::uint64_t to_u64(WordPair value) noexcept {
  return static_cast<std::uint64_t>(value.low) |
         (static_cast<std::uint64_t>(value.high) << 32);
}

}  // namespace

WordPair shift_word_pair_left(WordPair value,
                              std::uint32_t distance) noexcept {
  if (distance >= 64u) return {};
  return from_u64(to_u64(value) << distance);
}

WordPair shift_word_pair_right(WordPair value,
                               std::uint32_t distance) noexcept {
  if (distance >= 64u) return {};
  return from_u64(to_u64(value) >> distance);
}

UnsignedParseResult parse_unsigned(std::string_view input,
                                   std::uint32_t base) noexcept {
  if (base != 0 && (base < 2 || base > 36)) return {};
  const std::string terminated(input);
  char* end = nullptr;
  const auto previous_errno = errno;
  errno = 0;
  const auto value = std::strtoull(terminated.c_str(), &end,
                                   static_cast<int>(base));
  const auto overflow = errno == ERANGE;
  errno = previous_errno;
  const auto consumed = static_cast<std::size_t>(end - terminated.c_str());
  return {value, consumed, consumed != 0, overflow};
}

std::array<char, 4> format_four_decimal_digits(std::uint32_t value) noexcept {
  if (value > 9999u) __builtin_trap();
  std::array<char, 4> result{'0', '0', '0', '0'};
  char buffer[5]{};
  const auto conversion = std::to_chars(buffer, buffer + sizeof(buffer), value);
  if (conversion.ec != std::errc{}) __builtin_trap();
  const auto length = static_cast<std::size_t>(conversion.ptr - buffer);
  std::copy(buffer, conversion.ptr, result.end() - length);
  return result;
}

std::string format_stream_number(double value) {
  std::ostringstream stream;
  stream.imbue(std::locale::classic());
  stream << value;
  return std::move(stream).str();
}

std::uint32_t stream_base_value(std::uint32_t format_flags) noexcept {
  const auto base_flags = format_flags & kIosBasefield;
  if (base_flags == 0) return 0;
  if (base_flags == 64u) return 8;
  if (base_flags == 8u) return 16;
  return 10;
}

std::size_t scan_first_different(std::span<const std::uint8_t> bytes,
                                 std::uint8_t expected) noexcept {
  const auto found = std::find_if(
      bytes.begin(), bytes.end(),
      [expected](std::uint8_t value) { return value != expected; });
  return static_cast<std::size_t>(found - bytes.begin());
}

std::uint32_t stream_base(std::uint32_t format_flags) noexcept {
  return stream_base_value(format_flags);
}

}  // namespace florr::client::core
