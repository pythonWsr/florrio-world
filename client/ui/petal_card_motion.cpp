#include "ui/petal_card_motion.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

bool step(float& value, bool enabled, double delta_ms, double rate) noexcept {
  const double target = enabled ? 1.0 : 0.0;
  const double previous = value;
  const double raw = std::expm1(delta_ms * rate);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (target - previous) * weight + previous;
  if (weight > 0.0 && next == previous)
    next = std::nextafter(previous, target);
  value = static_cast<float>(next);
  return static_cast<double>(value) > 0.0001;
}

}  // namespace

bool PetalCardMotion::step_badge(bool enabled, double delta_ms) noexcept {
  return step(badge_scale, enabled, delta_ms, -0x1.b6b7d3a7ff01ep-7);
}

bool PetalCardMotion::step_quantity(std::int32_t quantity,
                                    std::int32_t secondary_quantity,
                                    double delta_ms) noexcept {
  return step(quantity_alpha, quantity > 1 || secondary_quantity > 0,
              delta_ms, -0x1.54b21989e4c18p-5);
}

bool PetalCardMotion::step_tooltip(bool active, double delta_ms) noexcept {
  return step(tooltip_alpha, active, delta_ms, -0x1.5ea0304af4705p-6);
}

}  // namespace florr::client::ui
