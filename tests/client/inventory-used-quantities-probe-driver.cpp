#include "ui/inventory_used_quantities.hpp"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

namespace ui = florr::client::ui;
using florr::client::net::TypeRarity;

TypeRarity pair() {
  unsigned type{}, rarity{};
  std::cin >> type >> rarity;
  assert(type <= 255 && rarity <= 255);
  return {static_cast<std::uint8_t>(type), static_cast<std::uint8_t>(rarity)};
}

ui::InventoryPlayerEquipment player() {
  ui::InventoryPlayerEquipment result;
  std::cin >> result.slots.sixth >> result.slots.seventh >>
      result.slots.eighth >> result.slots.ninth >> result.slots.tenth;
  for (auto& descriptor : result.equipment) descriptor = pair();
  return result;
}

int main() {
  char operation{};
  while (std::cin >> operation) {
    if (operation == 'E') {
      const auto equipment = player();
      std::uint32_t index{};
      std::cin >> index;
      const auto result = ui::effective_inventory_equipment(equipment, index);
      std::cout << unsigned(result.type) << ' ' << unsigned(result.rarity) << '\n';
    } else {
      assert(operation == 'C');
      const auto query = pair();
      std::size_t count{};
      std::cin >> count;
      std::vector<ui::InventoryControllerReservation> controllers;
      for (std::size_t index = 0; index < count; ++index) {
        const auto descriptor = pair();
        unsigned use{};
        std::cin >> use;
        assert(use <= 2);
        controllers.push_back(
            {descriptor, static_cast<ui::InventoryReservationUse>(use)});
      }
      bool present{};
      ui::InventoryWorldEquipment world;
      std::cin >> present >> world.active >> world.reference_present >> count;
      std::vector<std::optional<ui::InventoryPlayerEquipment>> players;
      for (std::size_t index = 0; index < count; ++index) {
        bool exists{};
        std::cin >> exists;
        if (exists) players.emplace_back(player());
        else players.emplace_back(std::nullopt);
      }
      world.players = players;
      std::cout << ui::count_inventory_used(
                       query, controllers, present ? &world : nullptr)
                << '\n';
    }
    assert(std::cin);
  }
}
