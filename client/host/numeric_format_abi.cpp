#include "core/numeric_format.hpp"

#include <cstdint>
#include <span>
#include <string_view>

#define CLIENT_EXPORT(name) __attribute__((export_name(name)))

namespace {

std::string_view input_view(const char* input,
                            std::uint32_t length) noexcept {
  if (input == nullptr && length != 0) __builtin_trap();
  return {input, static_cast<std::size_t>(length)};
}

florr::client::core::UnsignedParseResult parse(const char* input,
                                               std::uint32_t length,
                                               std::uint32_t base) noexcept {
  return florr::client::core::parse_unsigned(input_view(input, length), base);
}

}  // namespace

extern "C" {

CLIENT_EXPORT("numeric_format_four") std::uint32_t numeric_format_four(
    std::uint32_t value) {
  const auto digits = florr::client::core::format_four_decimal_digits(value);
  return static_cast<std::uint32_t>(static_cast<std::uint8_t>(digits[0])) |
         (static_cast<std::uint32_t>(static_cast<std::uint8_t>(digits[1]))
          << 8) |
         (static_cast<std::uint32_t>(static_cast<std::uint8_t>(digits[2]))
          << 16) |
         (static_cast<std::uint32_t>(static_cast<std::uint8_t>(digits[3]))
          << 24);
}

CLIENT_EXPORT("numeric_stream_base") std::uint32_t numeric_stream_base(
    std::uint32_t flags) {
  return florr::client::core::stream_base_value(flags);
}

CLIENT_EXPORT("numeric_parse_value") std::uint64_t numeric_parse_value(
    const char* input, std::uint32_t length, std::uint32_t base) {
  return parse(input, length, base).value;
}

CLIENT_EXPORT("numeric_parse_end") std::uint32_t numeric_parse_end(
    const char* input, std::uint32_t length, std::uint32_t base) {
  return static_cast<std::uint32_t>(parse(input, length, base).end);
}

CLIENT_EXPORT("numeric_parse_status") std::uint32_t numeric_parse_status(
    const char* input, std::uint32_t length, std::uint32_t base) {
  const auto result = parse(input, length, base);
  return (result.recognized ? 1u : 0u) | (result.overflow ? 2u : 0u);
}

CLIENT_EXPORT("numeric_shift_left") std::uint64_t numeric_shift_left(
    std::uint64_t value, std::uint32_t distance) {
  const auto shifted = florr::client::core::shift_word_pair_left(
      {static_cast<std::uint32_t>(value),
       static_cast<std::uint32_t>(value >> 32)},
      distance);
  return static_cast<std::uint64_t>(shifted.low) |
         (static_cast<std::uint64_t>(shifted.high) << 32);
}

CLIENT_EXPORT("numeric_shift_right") std::uint64_t numeric_shift_right(
    std::uint64_t value, std::uint32_t distance) {
  const auto shifted = florr::client::core::shift_word_pair_right(
      {static_cast<std::uint32_t>(value),
       static_cast<std::uint32_t>(value >> 32)},
      distance);
  return static_cast<std::uint64_t>(shifted.low) |
         (static_cast<std::uint64_t>(shifted.high) << 32);
}

CLIENT_EXPORT("numeric_scan_first_different") std::uint32_t
numeric_scan_first_different(const std::uint8_t* input, std::uint32_t length,
                             std::uint32_t expected) {
  if (input == nullptr && length != 0) __builtin_trap();
  const auto bytes = std::span<const std::uint8_t>(
      input, static_cast<std::size_t>(length));
  return static_cast<std::uint32_t>(
      florr::client::core::scan_first_different(
          bytes, static_cast<std::uint8_t>(expected)));
}

}  // extern "C"
