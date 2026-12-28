#include "core/power.hpp"

#include <cmath>

namespace florr::client::core {

IntegerParity classify_integer_exponent(std::uint64_t bits) noexcept {
  const auto exponent = static_cast<std::uint32_t>(bits >> 52) & 2047u;
  if (exponent < 1023u) return IntegerParity::non_integer;
  if (exponent > 1075u) return IntegerParity::even;
  const auto unit_bit = std::uint64_t{1} << (1075u - exponent);
  if ((bits & (unit_bit - 1u)) != 0) return IntegerParity::non_integer;
  return (bits & unit_bit) == 0 ? IntegerParity::even : IntegerParity::odd;
}

double power_value(double base, double exponent) noexcept {
  return std::pow(base, exponent);
}

double table_power(double base, double exponent) noexcept {
  return power_value(base, exponent);
}

}  // namespace florr::client::core
