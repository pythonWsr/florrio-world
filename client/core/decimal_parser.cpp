#include "core/decimal_parser.hpp"

namespace florr::client::core {

namespace {

bool is_decimal_digit(std::uint8_t byte) noexcept {
  return ((static_cast<std::uint32_t>(byte) - 48) & 255) < 10;
}

void store_result(LinearMemory memory, std::uint32_t result,
                  std::uint32_t end, DecimalParseError error) noexcept {
  memory.store<std::uint32_t>(result, 4, static_cast<std::uint32_t>(error));
  memory.store<std::uint32_t>(result, 0, end);
}

void store_value(LinearMemory memory, std::uint32_t result,
                 std::uint32_t destination, std::uint32_t end,
                 std::uint32_t value) noexcept {
  memory.store<std::uint32_t>(destination, 0, value);
  store_result(memory, result, end, DecimalParseError::None);
}

}  // namespace

void parse_signed_decimal32(LinearMemory memory, std::uint32_t result,
                            std::uint32_t first, std::uint32_t last,
                            std::uint32_t value, std::uint32_t stack_pointer) noexcept {
  const auto scratch = stack_pointer - 48;
  const bool negative = first != last && memory.load<std::uint8_t>(first) == 45;
  const auto digits_begin = first + static_cast<std::uint32_t>(negative);
  if (digits_begin == last) {
    store_result(memory, result, first, DecimalParseError::InvalidArgument);
    return;
  }

  auto cursor = digits_begin;
  while (memory.load<std::uint8_t>(cursor) == 48) {
    ++cursor;
    if (cursor == last) {
      store_value(memory, result, value, last, 0);
      return;
    }
  }
  if (!is_decimal_digit(memory.load<std::uint8_t>(cursor))) {
    if (cursor == digits_begin) {
      store_result(memory, result, first, DecimalParseError::InvalidArgument);
    } else {
      store_value(memory, result, value, cursor, 0);
    }
    return;
  }

  // The first ten non-leading-zero digits are stored in reverse scratch slots.
  std::uint32_t digit_index = 10;
  std::uint32_t suffix;
  for (;;) {
    const auto digit = static_cast<std::uint32_t>(memory.load<std::uint8_t>(cursor)) - 48;
    if ((digit & 255) >= 10) {
      suffix = memory.load<std::uint32_t>(scratch + (digit_index << 2));
      break;
    }
    --digit_index;
    memory.store<std::uint32_t>(scratch + (digit_index << 2), 0, digit);
    ++cursor;
    suffix = digit;
    if (cursor == last || !digit_index) break;
  }

  std::uint32_t place = 10;
  for (auto slot = digit_index + 1; slot <= 8; ++slot) {
    const auto digit = !digit_index && slot == 8
                           ? memory.load<std::uint32_t>(scratch + (digit_index << 2), 32)
                           : memory.load<std::uint32_t>(scratch + (slot << 2));
    suffix += digit * place;
    place *= 10;
  }

  const auto leading = memory.load<std::uint32_t>(scratch, 36);
  const auto scale_address = kDecimalLeadingScaleAddress + ((9 - digit_index) << 2);
  const auto scale = memory.load<std::uint32_t>(scale_address);
  const auto product = static_cast<std::uint64_t>(leading) * scale;
  const auto leading_part = static_cast<std::uint32_t>(product);
  cursor -= static_cast<std::uint32_t>((product >> 32) != 0);

  const bool sum_fits = leading_part <= ~suffix;
  if (cursor != last) {
    const bool next_is_digit = is_decimal_digit(memory.load<std::uint8_t>(cursor));
    if (!sum_fits || next_is_digit) {
      for (;;) {
        if (!is_decimal_digit(memory.load<std::uint8_t>(cursor))) break;
        ++cursor;
        if (cursor == last) break;
      }
      store_result(memory, result, cursor, DecimalParseError::ResultOutOfRange);
      return;
    }
  } else if (!sum_fits) {
    store_result(memory, result, cursor, DecimalParseError::ResultOutOfRange);
    return;
  }

  const auto magnitude = leading_part + suffix;
  if (negative ? magnitude > 0x80000000u : (magnitude & 0x80000000u) != 0) {
    store_result(memory, result, cursor, DecimalParseError::ResultOutOfRange);
    return;
  }
  store_value(memory, result, value, cursor, negative ? 0u - magnitude : magnitude);
}

}  // namespace florr::client::core
