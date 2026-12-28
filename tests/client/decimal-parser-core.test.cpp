#include "core/decimal_parser.hpp"
#include "host/decimal_parser_abi.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <string_view>

using florr::client::core::DecimalParseError;
using florr::client::core::LinearMemory;
using florr::client::core::parse_signed_decimal32;

namespace {

void typed_parser_stops_at_first_non_digit() {
  const auto parsed = parse_signed_decimal32("000123tail");
  assert(parsed.ok());
  assert(parsed.value == 123);
  assert(parsed.end == 6);

  const auto zero = parse_signed_decimal32("-000x");
  assert(zero.ok());
  assert(zero.value == 0);
  assert(zero.end == 4);

  const auto invalid = parse_signed_decimal32("-x");
  assert(!invalid.ok());
  assert(invalid.error == DecimalParseError::InvalidArgument);
  assert(invalid.end == 0);
}

void typed_parser_enforces_signed_i32_limits() {
  const auto positive = parse_signed_decimal32("2147483647");
  assert(positive.ok() && positive.value == 2147483647);
  const auto negative = parse_signed_decimal32("-2147483648");
  assert(negative.ok() && negative.value == -2147483647 - 1);

  const auto positive_overflow = parse_signed_decimal32("2147483648tail");
  assert(!positive_overflow.ok());
  assert(positive_overflow.error == DecimalParseError::ResultOutOfRange);
  assert(positive_overflow.end == 10);

  const auto negative_overflow = parse_signed_decimal32("-2147483649");
  assert(!negative_overflow.ok());
  assert(negative_overflow.error == DecimalParseError::ResultOutOfRange);
  assert(negative_overflow.end == 11);
}

void standard_parser_keeps_the_bounded_decimal_grammar() {
  for (const auto input : {"", "-", "+1", " 1", "x1", "-x"}) {
    const auto parsed = parse_signed_decimal32(input);
    assert(parsed.error == DecimalParseError::InvalidArgument);
    assert(parsed.end == 0);
  }
  for (const auto input : {"0", "-0", "0000000000000000000000"}) {
    const auto parsed = parse_signed_decimal32(input);
    assert(parsed.ok() && parsed.value == 0);
    assert(parsed.end == std::string_view(input).size());
  }
  const auto zero_prefix = parse_signed_decimal32("000x");
  assert(zero_prefix.ok() && zero_prefix.value == 0 && zero_prefix.end == 3);
  const auto nul = parse_signed_decimal32(std::string_view("12\0tail", 7));
  assert(nul.ok() && nul.value == 12 && nul.end == 2);
  const auto long_overflow =
      parse_signed_decimal32("999999999999999999999999999999tail");
  assert(long_overflow.error == DecimalParseError::ResultOutOfRange);
  assert(long_overflow.end == 30);
}

void memory_adapter_writes_absolute_end_and_preserves_value_on_error() {
  std::array<std::byte, 256> storage{};
  LinearMemory memory(storage);
  constexpr std::uint32_t first = 32;
  constexpr std::uint32_t result = 0;
  constexpr std::uint32_t value = 16;
  constexpr std::string_view text = "12tail";
  for (std::size_t index = 0; index < text.size(); ++index)
    memory.store<std::uint8_t>(first, static_cast<std::uint32_t>(index),
                               static_cast<std::uint8_t>(text[index]));
  memory.store<std::uint32_t>(value, 0, 0xdeadbeefu);
  parse_signed_decimal32(memory, result, first,
                         first + static_cast<std::uint32_t>(text.size()), value,
                         0);
  assert(memory.load<std::uint32_t>(result) == first + 2);
  assert(memory.load<std::uint32_t>(result, 4) == 0);
  assert(memory.load<std::int32_t>(value) == 12);

  constexpr std::string_view overflow = "2147483648";
  for (std::size_t index = 0; index < overflow.size(); ++index)
    memory.store<std::uint8_t>(
        first, static_cast<std::uint32_t>(index),
        static_cast<std::uint8_t>(overflow[index]));
  memory.store<std::int32_t>(value, 0, 0x12345678);
  parse_signed_decimal32(memory, result, first,
                         first + static_cast<std::uint32_t>(overflow.size()),
                         value, 0);
  assert(memory.load<std::uint32_t>(result) ==
         first + static_cast<std::uint32_t>(overflow.size()));
  assert(memory.load<std::uint32_t>(result, 4) ==
         static_cast<std::uint32_t>(DecimalParseError::ResultOutOfRange));
  assert(memory.load<std::int32_t>(value) == 0x12345678);

  memory.store<std::uint8_t>(first, 0, '4');
  memory.store<std::uint8_t>(first, 1, '2');
  parse_signed_decimal32(memory, result, first, first + 2, result, 0);
  assert(memory.load<std::uint32_t>(result) == first + 2);
  assert(memory.load<std::uint32_t>(result, 4) == 0);
}

}  // namespace

int main() {
  typed_parser_stops_at_first_non_digit();
  typed_parser_enforces_signed_i32_limits();
  standard_parser_keeps_the_bounded_decimal_grammar();
  memory_adapter_writes_absolute_end_and_preserves_value_on_error();
}
