#pragma once

#include <bit>
#include <cstdint>

namespace florr::client::core {

enum class IntegerParity : std::uint32_t {
  non_integer = 0,
  odd = 1,
  even = 2,
};

// Classify the binary64 exponent encoding as an integer (and, if so, its
// parity). This is useful when applying the sign of a negative base; NaN and
// infinity encodings intentionally follow the even-exponent path.
IntegerParity classify_integer_exponent(std::uint64_t bits) noexcept;

inline IntegerParity classify_integer_exponent(double exponent) noexcept {
  return classify_integer_exponent(std::bit_cast<std::uint64_t>(exponent));
}

double power_value(double base, double exponent) noexcept;

// Value-semantic compatibility name for callers migrating from the old
// table-backed entry point.
double table_power(double base, double exponent) noexcept;

}  // namespace florr::client::core
