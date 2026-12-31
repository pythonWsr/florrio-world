#include "ui/inventory_used_quantities.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <limits>
#include <optional>

namespace ui = florr::client::ui;
using florr::client::net::TypeRarity;

namespace {

void expect(TypeRarity actual, std::uint8_t type, std::uint8_t rarity) {
  assert(actual.type == type && actual.rarity == rarity);
}

void slot_capacity_and_aliases() {
  ui::InventoryPlayerEquipment player;
  assert(player.slots.primary_count() == 5);
  player.slots.sixth = true;
  assert(player.slots.primary_count() == 6);
  player.slots.seventh = true;
  assert(player.slots.primary_count() == 7);
  player.slots.eighth = true;
  assert(player.slots.primary_count() == 8);
  player.slots.ninth = true;
  assert(player.slots.primary_count() == 9);
  player.slots.tenth = true;
  assert(player.slots.primary_count() == 10);
  player.slots = {};
  player.equipment[0] = {93, 9};
  player.equipment[4] = {1, 3};
  expect(ui::effective_inventory_equipment(player, 0), 1, 9);
  player.equipment[1] = {93, 5};
  expect(ui::effective_inventory_equipment(player, 1), 0, 0);
  player.equipment[4] = {};
  expect(ui::effective_inventory_equipment(player, 0), 0, 9);
  player.equipment[4] = {255, 2};
  expect(ui::effective_inventory_equipment(player, 0), 255, 9);
  for (const auto type : {80, 93, 103, 108, 115}) {
    player.equipment[4].type = static_cast<std::uint8_t>(type);
    expect(ui::effective_inventory_equipment(player, 0), 0, 0);
  }
  player.equipment[5] = {93, 7};
  expect(ui::effective_inventory_equipment(player, 5), 93, 7);
  player.equipment[19] = {1, 4};
  expect(ui::effective_inventory_equipment(player, 19), 1, 4);
  expect(ui::effective_inventory_equipment(player, 20), 0, 0);
  expect(ui::effective_inventory_equipment(
             player, std::numeric_limits<std::size_t>::max()),
         0, 0);
}

void independent_controller_and_world_usage() {
  const std::array controllers{
      ui::InventoryControllerReservation{
          {1, 2}, ui::InventoryReservationUse::not_reserved},
      ui::InventoryControllerReservation{
          {1, 2}, ui::InventoryReservationUse::reserved},
      ui::InventoryControllerReservation{
          {1, 3}, ui::InventoryReservationUse::reserved},
      ui::InventoryControllerReservation{
          {2, 2}, ui::InventoryReservationUse::unavailable}};
  assert(ui::count_inventory_used({1, 2}, controllers) == 1);
  std::array<std::optional<ui::InventoryPlayerEquipment>, 3> players;
  players[0].emplace();
  players[2].emplace();
  players[0]->equipment[0] = {1, 2};
  players[0]->equipment[5] = {1, 2};
  players[0]->equipment[10] = {1, 2};
  players[2]->equipment[0] = {93, 2};
  players[2]->equipment[4] = {1, 3};
  ui::InventoryWorldEquipment world{
      .active = false, .reference_present = false, .players = players};
  assert(ui::count_inventory_used({1, 2}, controllers, &world) == 1);
  world.active = true;
  assert(ui::count_inventory_used({1, 2}, controllers, &world) == 1);
  world.reference_present = true;
  assert(ui::count_inventory_used({1, 2}, controllers, &world) == 4);
  world.active = false;
  assert(ui::count_inventory_used({1, 2}, controllers, &world) == 1);
  world.active = true;
  players[0]->slots.sixth = true;
  assert(ui::count_inventory_used({1, 2}, controllers, &world) == 5);
  // Empty slots participate when the requested pair itself is zero.
  assert(ui::count_inventory_used({0, 0}, {}, &world) == 17);
}

}  // namespace

int main() {
  slot_capacity_and_aliases();
  independent_controller_and_world_usage();
}
