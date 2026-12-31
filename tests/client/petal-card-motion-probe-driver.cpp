#include "ui/petal_card_motion.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

using florr::client::ui::PetalCardMotion;

int main() {
  PetalCardMotion motion;
  bool reset, badge, tooltip;
  unsigned mask;
  std::uint32_t badge_bits, quantity_bits, tooltip_bits;
  std::uint64_t delta_bits;
  std::int32_t quantity, secondary_quantity;
  while (std::cin >> reset >> mask >> badge_bits >> quantity_bits >>
         tooltip_bits >> delta_bits >> badge >> quantity >>
         secondary_quantity >> tooltip) {
    if (reset) {
      motion.badge_scale = std::bit_cast<float>(badge_bits);
      motion.quantity_alpha = std::bit_cast<float>(quantity_bits);
      motion.tooltip_alpha = std::bit_cast<float>(tooltip_bits);
    }
    const auto delta = std::bit_cast<double>(delta_bits);
    if (mask & 1) (void)motion.step_badge(badge, delta);
    if (mask & 2)
      (void)motion.step_quantity(quantity, secondary_quantity, delta);
    if (mask & 4) (void)motion.step_tooltip(tooltip, delta);
    std::cout << '[' << std::bit_cast<std::uint32_t>(motion.badge_scale) << ','
              << std::bit_cast<std::uint32_t>(motion.quantity_alpha) << ','
              << std::bit_cast<std::uint32_t>(motion.tooltip_alpha) << ','
              << (static_cast<double>(motion.badge_scale) > 0.0001) << ','
              << (static_cast<double>(motion.quantity_alpha) > 0.0001) << ','
              << (static_cast<double>(motion.tooltip_alpha) > 0.0001) << "]\n";
  }
}
