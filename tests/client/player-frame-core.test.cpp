#include "world/player_frame.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>

namespace {

using florr::client::net::PlayerByteState;
using florr::client::world::EntityHandle;
using florr::client::world::PlayerByteDrawRequest;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;
using florr::client::world::project_player_byte_frame;

constexpr EntityHandle component_a{32769};
constexpr EntityHandle component_b{32770};
constexpr EntityHandle component_c{32771};
constexpr EntityHandle component_d{32772};
constexpr EntityHandle owner_a{32773};
constexpr EntityHandle owner_b{32774};
constexpr EntityHandle owner_c{32775};
constexpr EntityHandle owner_d{32776};

void install_fixture(WorldState& world) {
  for (const auto handle : std::array{owner_a, owner_b, owner_c, owner_d}) {
    assert(world.install(handle) == WorldMutation::installed);
  }
  assert(world.install_player(component_a, PlayerByteState{.byte = 7},
                              owner_a) == WorldMutation::installed);
  assert(world.install_player(component_b, PlayerByteState{.byte = 8},
                              owner_b) == WorldMutation::installed);
  assert(world.install_player(component_c, PlayerByteState{.byte = 9},
                              owner_c) == WorldMutation::installed);
  assert(world.install_player(component_d, PlayerByteState{.byte = 10},
                              owner_d) == WorldMutation::installed);
  assert(world.set_current_map(owner_a, true));
}

void readiness_gate_and_missing_player() {
  WorldState world;
  assert(world.install(owner_a) == WorldMutation::installed);
  assert(world.install(component_a) == WorldMutation::installed);
  assert(world.set_collection(std::array{component_a}));
  assert(project_player_byte_frame(world).empty());

  assert(world.set_current_map(owner_a, true));
  assert(project_player_byte_frame(world).empty());
  assert(world.remove(component_a) == WorldMutation::removed);
  assert(world.install_player(component_a, PlayerByteState{.byte = 7}, owner_a) ==
         WorldMutation::installed);
  assert(world.set_collection(std::array{component_a}));
  const auto requests = project_player_byte_frame(world);
  assert((requests == std::vector<PlayerByteDrawRequest>{
                           {.owner = owner_a, .value = 7}}));
}

void source_order_and_selected_exclusion() {
  WorldState world;
  install_fixture(world);
  assert(world.set_collection(std::array{component_a, component_b}));
  assert(world.set_group(0, component_b, true));
  assert(world.set_group(1, component_c, true));
  assert(world.set_selection(component_a, std::array{component_d}));

  // Collection/group owner_a is excluded because it is selected.  The group
  // owner_b is retained once, while selected routes always emit their values.
  const auto requests = project_player_byte_frame(world);
  assert((requests == std::vector<PlayerByteDrawRequest>{
                           {.owner = owner_b, .value = 8},
                           {.owner = owner_b, .value = 8},
                           {.owner = owner_c, .value = 9},
                           {.owner = owner_a, .value = 7},
                           {.owner = owner_d, .value = 10}}));
}

void selected_routes_keep_duplicates_and_missing_components() {
  WorldState world;
  install_fixture(world);
  assert(world.set_group(0, component_a, true));
  assert(world.set_group(1, component_a, true));
  assert(world.set_primary(component_a));
  assert(world.set_selection(component_a, std::array{component_a, component_b}));

  const auto requests = project_player_byte_frame(world);
  assert((requests == std::vector<PlayerByteDrawRequest>{
                           {.owner = owner_a, .value = 7},
                           {.owner = owner_a, .value = 7},
                           {.owner = owner_b, .value = 8}}));

  assert(world.remove(component_b) == WorldMutation::removed);
  const auto after = project_player_byte_frame(world);
  assert((after == std::vector<PlayerByteDrawRequest>{
                           {.owner = owner_a, .value = 7},
                           {.owner = owner_a, .value = 7}}));
}

void stale_generation_group_is_absent() {
  WorldState world;
  install_fixture(world);
  const EntityHandle replacement{65539};
  assert(world.set_group(0, component_c, true));
  assert(world.install(replacement) == WorldMutation::installed);
  assert(!world.group_active(0));
  assert(project_player_byte_frame(world).empty());
}

}  // namespace

int main() {
  readiness_gate_and_missing_player();
  source_order_and_selected_exclusion();
  selected_routes_keep_duplicates_and_missing_components();
  stale_generation_group_is_absent();
}
