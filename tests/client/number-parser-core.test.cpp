#include "core/number_parser.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string_view>

using florr::client::core::NumberParseResult;
using florr::client::core::narrow_extended;
using florr::client::core::parse_number;

namespace {

void parses_standard_decimal_and_hexadecimal_forms() {
  const auto decimal = parse_number("  -12.5tail");
  assert(decimal.recognized);
  assert(!decimal.range_error);
  assert(decimal.ok());
  assert(decimal.end == 7);
  assert(decimal.value == -12.5);

  const auto hexadecimal = parse_number("+0x1.8p+1rest");
  assert(hexadecimal.recognized);
  assert(hexadecimal.end == 9);
  assert(hexadecimal.value == 3.0);

  const auto exponent = parse_number("1e+");
  assert(exponent.recognized);
  assert(exponent.end == 1);
  assert(exponent.value == 1.0);

  const auto incomplete_hex = parse_number("0x");
  assert(incomplete_hex.recognized);
  assert(incomplete_hex.end == 1);
  assert(incomplete_hex.value == 0.0);
}

void parses_special_values_and_preserves_bounded_views() {
  const auto infinity = parse_number("-INFINITY!");
  assert(infinity.recognized);
  assert(infinity.end == 9);
  assert(std::isinf(infinity.value) && std::signbit(infinity.value));

  const auto nan = parse_number("nan(payload)rest");
  assert(nan.recognized);
  assert(nan.end == 12);
  assert(std::isnan(nan.value));

  const auto embedded_nul =
      parse_number(std::string_view("12\0tail", 7));
  assert(embedded_nul.recognized);
  assert(embedded_nul.end == 2);
  assert(embedded_nul.value == 12.0);

  const auto invalid = parse_number("x1");
  assert(!invalid.recognized);
  assert(!invalid.range_error);
  assert(invalid.end == 0);
  assert(invalid.value == 0.0);

  const auto whitespace = parse_number(" \t\r");
  assert(!whitespace.recognized);
  assert(whitespace.end == 0);
}

void reports_standard_range_boundaries_and_signed_zero() {
  const auto overflow = parse_number("1e9999");
  assert(overflow.recognized);
  assert(overflow.range_error);
  assert(overflow.end == 6);
  assert(std::isinf(overflow.value));
  assert(!overflow.ok());

  const auto underflow = parse_number("-1e-9999");
  assert(underflow.recognized);
  assert(underflow.range_error);
  assert(underflow.end == 8);
  assert(underflow.value == 0.0);
  assert(std::signbit(underflow.value));

  const auto negative_zero = parse_number("-0");
  assert(negative_zero.ok());
  assert(negative_zero.value == 0.0);
  assert(std::signbit(negative_zero.value));
}

void narrows_native_extended_values() {
  assert(narrow_extended(1.5L) == 1.5);
  assert(narrow_extended(std::numeric_limits<long double>::infinity()) ==
         std::numeric_limits<double>::infinity());
  assert(std::isnan(
      narrow_extended(std::numeric_limits<long double>::quiet_NaN())));
}

}  // namespace

int main() {
  static_assert(sizeof(NumberParseResult) >= sizeof(double) + sizeof(std::size_t));
  parses_standard_decimal_and_hexadecimal_forms();
  parses_special_values_and_preserves_bounded_views();
  reports_standard_range_boundaries_and_signed_zero();
  narrows_native_extended_values();
}
