#include "ui/inventory_type_layout.hpp"

namespace florr::client::ui {

bool inventory_type_backdrop_visible(
    std::uint8_t type, InventoryCellSource& source) {
  for (std::uint8_t rarity = 0; rarity < 10; ++rarity) {
    const net::TypeRarity descriptor{type, rarity};
    if (source.profile_present() && source.owned(descriptor) != 0 &&
        source.matches(descriptor))
      return true;
  }
  return false;
}

CheckboxSizeRange measure_inventory_type_group(
    const InventoryTypeGroup& group, InventoryCellSource& source) {
  float extent = inventory_type_backdrop_visible(group.type, source) ? 70.0f : 0.0f;
  for (const auto& cell : group.cells) {
    const float size = inventory_cell_available(cell.descriptor, source) ? 70.0f : 0.0f;
    extent = extent < size ? size : extent;
  }
  return {{extent, extent}, {extent, extent}, {extent, extent}};
}

const InventoryGridMetrics& InventoryTypeGridLayout::measure(
    std::span<const std::unique_ptr<InventoryTypeGroup>> groups,
    CheckboxConstraints constraints, InventoryCellSource& source) {
  if (valid_) return metrics_;
  inventory_layout_detail::measure_grid(metrics_, groups.size(), constraints,
      [&](std::size_t index) {
        return measure_inventory_type_group(*groups[index], source);
      });
  valid_ = true;
  return metrics_;
}

}  // namespace florr::client::ui
