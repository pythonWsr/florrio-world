#include "core/numeric.hpp"

#include <cmath>

namespace florr::client::core {

// The original round helper preserves non-finite payloads and signed zero.
double round_away(double value) noexcept {
  const auto bits = std::bit_cast<std::uint64_t>(value);
  const auto exponent = (bits >> 52) & 2047;
  if (exponent > 1074) return value;
  if (exponent <= 1021) return value * 0.0;
  const bool negative = (bits >> 63) != 0;
  const double magnitude = negative ? -value : value;
  volatile double intermediate = magnitude + 0x1p52;
  const double difference = (intermediate - 0x1p52) - magnitude;
  double result = magnitude + difference;
  if (difference > 0.5) result -= 1.0;
  else if (difference <= -0.5) result += 1.0;
  return negative ? -result : result;
}

double power(double base, double exponent) noexcept {
  return std::pow(base, exponent);
}

}  // namespace florr::client::core
