#include "ui/inventory_cell.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace florr::client::ui {
namespace {

std::int32_t signed_quantity(std::uint32_t value) noexcept {
  return std::bit_cast<std::int32_t>(value);
}

}  // namespace

bool inventory_cell_available(
    net::TypeRarity descriptor, InventoryCellSource& source) {
  if (!source.matches(descriptor) || !source.profile_present()) return false;
  const auto quantity = source.owned(descriptor);
  return signed_quantity(quantity) > 0 &&
         signed_quantity(quantity - source.used(descriptor)) > 0;
}

InventoryCellScaleStep update_inventory_cell_scale(
    InventoryCellState& cell, InventoryCellSource& source, double delta_ms) {
  if (!inventory_cell_available(cell.descriptor, source)) return {};
  bool higher_available{};
  if (cell.stacked) {
    for (unsigned rarity = cell.descriptor.rarity + 1; rarity < 10; ++rarity) {
      const net::TypeRarity higher{
          cell.descriptor.type, static_cast<std::uint8_t>(rarity)};
      const auto owned = source.profile_present() ? source.owned(higher) : 0;
      if (signed_quantity(source.used(higher)) < signed_quantity(owned) &&
          source.matches(higher)) {
        higher_available = true;
        break;
      }
    }
  }
  const double target = higher_available ? 0.8 : 1.0;
  const double raw = std::expm1(delta_ms * -0x1.b6b7d3a7ff01ep-7);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (target - cell.scale) * weight + cell.scale;
  if (weight > 0.0 && next == cell.scale)
    next = std::nextafter(cell.scale, target);
  cell.scale = next;
  return {true, higher_available, !(cell.scale <= 0.8001)};
}

}  // namespace florr::client::ui
