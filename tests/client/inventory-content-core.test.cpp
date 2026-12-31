#include "ui/inventory_content.hpp"

#include <array>
#include <cassert>

using namespace florr::client;

int main() {
  ui::InventoryContent content;
  std::array<ui::InventoryOwnedQuantities, 119> quantities{};
  constexpr std::array<std::uint8_t, 5> order{3, 1, 2, 4, 5};
  quantities[3][9] = 1;
  quantities[2][9] = 1;
  quantities[5][0] = 1;
  content.update(false, order, quantities);
  assert(content.type_groups().empty());
  content.update(true, order, quantities);
  assert(content.type_groups().size() == 3);
  const auto& rare = content.rarity_groups()[0];
  assert(rare.rarity == 9);
  assert(rare.cells.size() == 2);
  assert(rare.cells[0]->descriptor.type == 3);
  assert(rare.cells[1]->descriptor.type == 2);
  auto* retained = rare.cells[1].get();
  retained->scale = 0.91;
  auto* grouped = content.type_groups()[1].get();
  grouped->cells[0].scale = 0.87;
  constexpr std::array<std::uint8_t, 10> rarities{0, 1, 2, 3, 4, 5, 6, 7, 9, 8};
  for (std::size_t index = 0; index < rarities.size(); ++index) {
    assert(grouped->cells[index].descriptor.type == 2);
    assert(grouped->cells[index].descriptor.rarity == rarities[index]);
    assert(grouped->cells[index].stacked);
  }
  quantities = {};
  content.update(true, order, quantities);
  assert(rare.cells.size() == 2);
  assert(rare.cells[1].get() == retained);
  quantities[2][9] = 0x80000000;
  content.update(true, order, quantities);
  assert(rare.cells.size() == 1);
  assert(rare.cells.front().get() == retained);
  assert(retained->scale == 0.91);
  assert(content.type_groups().size() == 2);
  assert(content.type_groups().front().get() == grouped);
  assert(grouped->cells[0].scale == 0.87);
  assert(content.type_groups().back()->type == 5);
  quantities[1][9] = 1;
  content.update(true, order, quantities);
  assert(rare.cells.front()->descriptor.type == 1);
  assert(rare.cells.back().get() == retained);
  quantities = {};
  quantities[4][9] = 1;
  content.update(true, order, quantities);
  assert(rare.cells.size() == 1 && rare.cells.front()->descriptor.type == 4);
  assert(content.type_groups().size() == 2);
  assert(content.type_groups().front()->type == 4);
  assert(content.type_groups().back()->type == 5);
}
