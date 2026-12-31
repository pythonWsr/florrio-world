#include "ui/inventory_owned_types.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>

int main() {
  using namespace florr::client::ui;
  std::size_t cursor{};
  while (std::cin >> cursor) {
    std::array<std::uint8_t, 118> sorted{};
    for (auto& type : sorted) {
      unsigned value{};
      std::cin >> value;
      assert(value >= 1 && value <= 118);
      type = static_cast<std::uint8_t>(value);
    }
    std::array<InventoryOwnedQuantities, 119> quantities{};
    for (auto& type : quantities)
      for (auto& quantity : type) std::cin >> quantity;
    assert(std::cin);
    InventoryOwnedTypeCursor state{cursor};
    advance_inventory_owned_type(state, sorted, quantities);
    std::cout << state.position << '\n';
  }
}
