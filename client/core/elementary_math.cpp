#include "core/elementary_math.hpp"

#include <cmath>

namespace florr::client::core {

double next_after(double value, double toward) noexcept {
  return std::nextafter(value, toward);
}

double exponential_minus_one(double value) noexcept {
  return std::expm1(value);
}

double natural_logarithm(double value) noexcept {
  return std::log(value);
}

}  // namespace florr::client::core
