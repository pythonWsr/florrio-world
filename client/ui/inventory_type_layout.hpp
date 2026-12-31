#pragma once

#include "ui/inventory_content.hpp"
#include "ui/inventory_grid_layout.hpp"

#include <span>

namespace florr::client::ui {

[[nodiscard]] bool inventory_type_backdrop_visible(
    std::uint8_t type, InventoryCellSource& source);

[[nodiscard]] CheckboxSizeRange measure_inventory_type_group(
    const InventoryTypeGroup& group, InventoryCellSource& source);

class InventoryTypeGridLayout {
 public:
  // The page invalidates this cache before updating its persistent content.
  const InventoryGridMetrics& measure(
      std::span<const std::unique_ptr<InventoryTypeGroup>> groups,
      CheckboxConstraints constraints, InventoryCellSource& source);
  void invalidate() noexcept { valid_ = false; }
  [[nodiscard]] bool valid() const noexcept { return valid_; }
  [[nodiscard]] const InventoryGridMetrics& metrics() const noexcept {
    return metrics_;
  }

 private:
  InventoryGridMetrics metrics_;
  bool valid_{};
};

}  // namespace florr::client::ui
