#include "core/numeric.hpp"

#include "core/power.hpp"

#include <cmath>

namespace florr::client::core {

double round_away(double value) noexcept {
  // Preserve non-finite payloads without passing them through libm.
  const auto bits = std::bit_cast<std::uint64_t>(value);
  if (((bits >> 52) & 2047u) == 2047u) return value;
  return std::round(value);
}

double power(double base, double exponent) noexcept {
  return power_value(base, exponent);
}

}  // namespace florr::client::core
