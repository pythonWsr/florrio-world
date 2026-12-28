#include "core/aux_math.hpp"

#include <cmath>

namespace florr::client::core {

float kernel_f924(double value, std::uint32_t reciprocal) noexcept {
  const auto result = std::tan(value);
  return static_cast<float>(reciprocal != 0 ? -1.0 / result : result);
}

double kernel_f1335(double value) noexcept {
  if (value == 0.0) return 0.0;
  const auto root = std::sqrt(value);
  return std::asin(root) / root - 1.0;
}

}  // namespace florr::client::core
