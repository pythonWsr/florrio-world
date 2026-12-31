#include "ui/inventory_rarity_layout.hpp"

#include <bit>
#include <cassert>

namespace florr::client::ui {
namespace {

bool quantity_available(net::TypeRarity descriptor, InventoryCellSource& source) {
  if (!source.profile_present()) return false;
  const auto quantity = source.owned(descriptor);
  return std::bit_cast<std::int32_t>(quantity) > 0 &&
      std::bit_cast<std::int32_t>(quantity - source.used(descriptor)) > 0;
}

CheckboxExtent combine(CheckboxExtent header, CheckboxExtent grid) noexcept {
  const float width = header.width > 0.0f ? header.width : 0.0f;
  return {grid.width > width ? grid.width : width,
          (header.height + 0.0f) + grid.height};
}

void accumulate(CheckboxExtent& total, CheckboxExtent child) noexcept {
  total.width = child.width > total.width ? child.width : total.width;
  total.height = child.height + total.height;
}

}  // namespace

bool inventory_rarity_header_visible(
    std::uint8_t rarity, std::span<const std::uint8_t> sorted_types,
    InventoryCellSource& source) {
  for (const auto type : sorted_types) {
    const net::TypeRarity descriptor{type, rarity};
    if (quantity_available(descriptor, source) && source.matches(descriptor) &&
        quantity_available(descriptor, source))
      return true;
  }
  return false;
}

const InventoryRarityGroupMetrics& InventoryRarityGroupLayout::measure(
    const InventoryRarityGroup& group,
    std::span<const std::uint8_t> sorted_types,
    CheckboxConstraints constraints, InventoryCellSource& source) {
  if (valid_) return metrics_;
  using inventory_layout_detail::nonnegative;
  CheckboxSizeRange header{};
  if (inventory_rarity_header_visible(group.rarity, sorted_types, source)) {
    const auto minimum = nonnegative(constraints.minimum.width + -20.0f) + 20.0f;
    const auto maximum = nonnegative(constraints.maximum.width + -20.0f) + 20.0f;
    header = {{minimum, 25.0f}, {minimum, 25.0f}, {maximum, 25.0f}};
  }
  auto remaining = constraints;
  remaining.minimum.height =
      nonnegative(remaining.minimum.height - header.minimum.height);
  remaining.maximum.height =
      nonnegative(remaining.maximum.height - header.maximum.height);
  if (!grid_valid_) {
    inventory_layout_detail::measure_grid(grid_, group.cells.size(), remaining,
        [&](std::size_t index) {
          const float size = inventory_cell_available(
              group.cells[index]->descriptor, source) ? 70.0f : 0.0f;
          return CheckboxSizeRange{{size, size}, {size, size}, {size, size}};
        });
    grid_valid_ = true;
  }
  metrics_.header = {constraints, header};
  metrics_.grid = {remaining, grid_.size};
  metrics_.size = {
    combine(header.minimum, grid_.size.minimum),
    combine(header.preferred, grid_.size.preferred),
    combine(header.maximum, grid_.size.maximum),
  };
  valid_ = true;
  return metrics_;
}

void InventoryRarityGroupLayout::invalidate() noexcept {
  valid_ = false;
  grid_valid_ = false;
}

const InventoryRarityStoreMetrics& InventoryRarityStoreLayout::measure(
    std::span<const InventoryRarityGroup> groups,
    std::span<const std::uint8_t> sorted_types,
    CheckboxConstraints constraints, InventoryCellSource& source) {
  if (valid_) return metrics_;
  assert(groups.size() <= groups_.size());
  metrics_ = {};
  metrics_.count = groups.size();
  auto remaining = constraints;
  for (std::size_t index = 0; index < groups.size(); ++index) {
    const auto& measured = groups_[index].measure(
        groups[index], sorted_types, remaining, source);
    metrics_.groups[index] = {remaining, measured.size};
    accumulate(metrics_.size.minimum, measured.size.minimum);
    accumulate(metrics_.size.preferred, measured.size.preferred);
    accumulate(metrics_.size.maximum, measured.size.maximum);
    remaining.minimum.height = inventory_layout_detail::nonnegative(
        remaining.minimum.height - measured.size.minimum.height);
    remaining.maximum.height = inventory_layout_detail::nonnegative(
        remaining.maximum.height - measured.size.maximum.height);
  }
  valid_ = true;
  return metrics_;
}

void InventoryRarityStoreLayout::invalidate() noexcept {
  valid_ = false;
  for (auto& group : groups_) group.invalidate();
}

}  // namespace florr::client::ui
