#pragma once

#include "ui/inventory_cell.hpp"
#include "ui/inventory_owned_types.hpp"

#include <array>
#include <memory>
#include <span>
#include <vector>

namespace florr::client::ui {

struct InventoryRarityGroup {
  std::uint8_t rarity{};
  std::vector<std::unique_ptr<InventoryCellState>> cells;
};

struct InventoryTypeGroup {
  explicit InventoryTypeGroup(std::uint8_t type);
  std::uint8_t type{};
  std::array<InventoryCellState, 10> cells;
};

class InventoryContent {
 public:
  InventoryContent();
  void update(bool profile_present, std::span<const std::uint8_t> sorted_types,
              std::span<const InventoryOwnedQuantities> quantities);
  [[nodiscard]] std::span<const InventoryRarityGroup> rarity_groups() const noexcept {
    return rarity_groups_;
  }
  [[nodiscard]] std::span<const std::unique_ptr<InventoryTypeGroup>>
  type_groups() const noexcept { return type_groups_; }

 private:
  std::array<InventoryRarityGroup, 10> rarity_groups_;
  std::vector<std::unique_ptr<InventoryTypeGroup>> type_groups_;
};

}  // namespace florr::client::ui
