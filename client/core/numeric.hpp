#pragma once

#include <bit>
#include <cstdint>

namespace florr::client::core {

inline std::int64_t add_wrapped(std::int64_t left, std::int64_t right) noexcept {
  return std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(left) +
                                     std::bit_cast<std::uint64_t>(right));
}

inline std::int64_t subtract_wrapped(std::int64_t left, std::int64_t right) noexcept {
  return std::bit_cast<std::int64_t>(std::bit_cast<std::uint64_t>(left) -
                                     std::bit_cast<std::uint64_t>(right));
}

double round_away(double value) noexcept;
double power(double base, double exponent) noexcept;

}  // namespace florr::client::core
