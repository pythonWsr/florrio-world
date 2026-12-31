#include "ui/inventory_owned_types.hpp"

namespace florr::client::ui {

void advance_inventory_owned_type(
    InventoryOwnedTypeCursor& cursor,
    std::span<const std::uint8_t> sorted_types,
    std::span<const InventoryOwnedQuantities> quantities) noexcept {
  while (cursor.position < sorted_types.size()) {
    const auto type = sorted_types[cursor.position];
    if (static_cast<std::size_t>(type) < quantities.size()) {
      const auto& cells = quantities[static_cast<std::size_t>(type)];
      for (const auto quantity : cells)
        if (quantity != 0) return;
    }
    ++cursor.position;
  }
}

}  // namespace florr::client::ui
