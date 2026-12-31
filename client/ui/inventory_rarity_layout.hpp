#pragma once

#include "ui/inventory_content.hpp"
#include "ui/inventory_grid_layout.hpp"

#include <array>
#include <span>

namespace florr::client::ui {

[[nodiscard]] bool inventory_rarity_header_visible(
    std::uint8_t rarity, std::span<const std::uint8_t> sorted_types,
    InventoryCellSource& source);

struct InventoryRarityGroupMetrics {
  CheckboxSizeRange size;
  InventoryGridCell header;
  InventoryGridCell grid;
};

class InventoryRarityGroupLayout {
 public:
  const InventoryRarityGroupMetrics& measure(
      const InventoryRarityGroup& group,
      std::span<const std::uint8_t> sorted_types,
      CheckboxConstraints constraints, InventoryCellSource& source);
  void invalidate() noexcept;
  [[nodiscard]] const InventoryGridMetrics& grid_metrics() const noexcept {
    return grid_;
  }
  [[nodiscard]] const InventoryRarityGroupMetrics& metrics() const noexcept {
    return metrics_;
  }

 private:
  InventoryRarityGroupMetrics metrics_;
  InventoryGridMetrics grid_;
  bool valid_{};
  bool grid_valid_{};
};

struct InventoryRarityStoreMetrics {
  CheckboxSizeRange size;
  std::array<InventoryGridCell, 10> groups;
  std::size_t count{};
};

class InventoryRarityStoreLayout {
 public:
  const InventoryRarityStoreMetrics& measure(
      std::span<const InventoryRarityGroup> groups,
      std::span<const std::uint8_t> sorted_types,
      CheckboxConstraints constraints, InventoryCellSource& source);
  void invalidate() noexcept;
  [[nodiscard]] const InventoryRarityGroupLayout& group_layout(
      std::size_t index) const noexcept { return groups_[index]; }

 private:
  InventoryRarityStoreMetrics metrics_;
  std::array<InventoryRarityGroupLayout, 10> groups_;
  bool valid_{};
};

}  // namespace florr::client::ui
