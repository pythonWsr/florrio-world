#include "ui/inventory_owned_types.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>

namespace ui = florr::client::ui;

int main() {
  const std::array<std::uint8_t, 4> order{3, 1, 4, 2};
  std::array<ui::InventoryOwnedQuantities, 5> quantities{};
  ui::InventoryOwnedTypeCursor cursor;
  ui::advance_inventory_owned_type(cursor, order, quantities);
  assert(cursor.position == order.size());

  for (std::size_t rarity = 0; rarity < quantities[1].size(); ++rarity) {
    quantities = {};
    quantities[1][rarity] = 1;
    cursor.position = 0;
    ui::advance_inventory_owned_type(cursor, order, quantities);
    assert(cursor.position == 1);
  }

  quantities = {};
  quantities[3][0] = std::numeric_limits<std::uint32_t>::max();
  quantities[4][9] = 0x80000000u;
  cursor.position = 0;
  ui::advance_inventory_owned_type(cursor, order, quantities);
  assert(cursor.position == 0);
  ++cursor.position;
  ui::advance_inventory_owned_type(cursor, order, quantities);
  assert(cursor.position == 2);
  ++cursor.position;
  ui::advance_inventory_owned_type(cursor, order, quantities);
  assert(cursor.position == order.size());
  ui::advance_inventory_owned_type(cursor, order, quantities);
  assert(cursor.position == order.size());

  // The domain scan also handles empty and incomplete typed inputs safely.
  cursor.position = 0;
  ui::advance_inventory_owned_type(cursor, {}, quantities);
  assert(cursor.position == 0);
  ui::advance_inventory_owned_type(cursor, order, {});
  assert(cursor.position == order.size());
}
