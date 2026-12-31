#include "ui/petal_card_motion.hpp"

#include <cassert>
#include <cmath>
#include <limits>

using florr::client::ui::PetalCardMotion;

int main() {
  PetalCardMotion motion;
  assert(!motion.step_badge(false, 16));
  assert(!motion.step_quantity(1, 0, 16));
  assert(!motion.step_tooltip(false, 16));
  assert(motion.step_badge(true, 16));
  assert(motion.step_quantity(2, 0, 16));
  assert(motion.step_tooltip(true, 16));
  assert(motion.badge_scale < motion.tooltip_alpha);
  assert(motion.tooltip_alpha < motion.quantity_alpha);
  const auto retained_badge = motion.badge_scale;
  const auto retained_tooltip = motion.tooltip_alpha;
  assert(motion.step_quantity(-1, 1, 16));
  assert(motion.badge_scale == retained_badge);
  assert(motion.tooltip_alpha == retained_tooltip);
  for (unsigned frame = 0; frame < 200; ++frame) {
    (void)motion.step_badge(false, 16);
    (void)motion.step_quantity(std::numeric_limits<std::int32_t>::min(), -1, 16);
    (void)motion.step_tooltip(false, 16);
  }
  assert(!motion.step_badge(false, 16));
  assert(!motion.step_quantity(0, 0, 16));
  assert(!motion.step_tooltip(false, 16));
  motion = {1, 1, 1};
  assert(motion.step_badge(false, 1e-30));
  assert(motion.badge_scale == 1.0f);  // Double nextafter rounds back to float.
  assert(motion.step_quantity(0, 0, -1));
  assert(motion.quantity_alpha == 1.0f);
  assert(!motion.step_tooltip(false,
      std::numeric_limits<double>::quiet_NaN()));
  assert(std::isnan(motion.tooltip_alpha));
  motion = {1, 1, 1};
  assert(!motion.step_badge(false, std::numeric_limits<double>::infinity()));
  assert(!motion.step_quantity(1, 0, std::numeric_limits<double>::infinity()));
  assert(!motion.step_tooltip(false, std::numeric_limits<double>::infinity()));
}
