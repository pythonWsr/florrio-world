#include "world/web_arrival.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace florr::client::world {

float advance_web_arrival(float progress, float elapsed_ms,
                          bool style_visible, bool arriving) noexcept {
  if (style_visible && !arriving) return 1.0f;

  constexpr double rate_per_ms = -0x1.5ea0304af4705p-6;
  const double previous = progress;
  const double exponential_delta = std::expm1(static_cast<double>(elapsed_ms) * rate_per_ms);
  // Argument order preserves the original min's NaN propagation.
  const double weight = exponential_delta > 0.0
      ? 0.0 : std::min(-exponential_delta, 1.0);
  double next = previous + (1.0 - previous) * weight;
  if (weight > 0.0 && previous == next) {
    next = std::nextafter(previous, 1.0);
  }
  return static_cast<float>(next);
}

}  // namespace florr::client::world

extern "C" __attribute__((export_name("web_arrival_step")))
float web_arrival_step(float progress, float elapsed_ms,
                       std::uint32_t style_visible, std::uint32_t arriving) {
  return florr::client::world::advance_web_arrival(
      progress, elapsed_ms, style_visible != 0, arriving != 0);
}
