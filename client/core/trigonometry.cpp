#include "core/trigonometry.hpp"

#include <cmath>

namespace florr::client::core {

double scale_binary(double value, std::int32_t exponent) noexcept {
  return std::scalbn(value, exponent);
}

double sine(double angle) noexcept {
  return std::sin(angle);
}

double cosine(double angle) noexcept {
  return std::cos(angle);
}

float sine_float(float angle) noexcept {
  return std::sin(angle);
}

float cosine_float(float angle) noexcept {
  return std::cos(angle);
}

float atan_float(float value) noexcept {
  return std::atan(value);
}

double atan_double(double value) noexcept {
  return std::atan(value);
}

float atan2_float(float y, float x) noexcept {
  return std::atan2(y, x);
}

double kernel_cosine(double angle, double tail) noexcept {
  return std::cos(angle + tail);
}

double kernel_sine(double angle, double tail,
                   std::uint32_t has_tail) noexcept {
  return std::sin(angle + (has_tail != 0 ? tail : 0.0));
}

float kernel_cosine_float(double angle) noexcept {
  return static_cast<float>(std::cos(angle));
}

float kernel_sine_float(double angle) noexcept {
  return static_cast<float>(std::sin(angle));
}

void initialize_trigonometry_data() noexcept {}

}  // namespace florr::client::core
