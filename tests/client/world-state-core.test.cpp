#include "world/world_state.hpp"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace {

using florr::client::net::PacketReader;
using florr::client::net::PlayerByteState;
using florr::client::world::EntityHandle;
using florr::client::world::WorldMutation;
using florr::client::world::WorldState;

using Bytes = std::vector<std::byte>;

void variable(Bytes& bytes, std::uint32_t value) {
  do {
    const auto part = value & 127u;
    value >>= 7;
    bytes.push_back(static_cast<std::byte>(part | (value ? 128u : 0u)));
  } while (value);
}

Bytes sparse(std::uint8_t gaze, std::uint8_t byte, std::uint32_t flags) {
  Bytes bytes;
  variable(bytes, 7);
  bytes.push_back(static_cast<std::byte>(gaze));
  variable(bytes, 0);
  bytes.push_back(static_cast<std::byte>(byte));
  variable(bytes, 0);
  variable(bytes, flags);
  variable(bytes, 1);
  return bytes;
}

void handle_identity() {
  const EntityHandle first{32769};
  const EntityHandle next{65537};
  assert(first.valid() && next.valid());
  assert(first.slot() == 1 && next.slot() == 1);
  assert(first.generation() == 1 && next.generation() == 2);
  assert(first != next);
  assert(!EntityHandle{32767}.valid());
}

void install_remove_reuse() {
  WorldState world;
  const EntityHandle first{32769};
  const EntityHandle replacement{65537};
  assert(world.install_player(first) == WorldMutation::installed);
  assert(world.entity_count() == 1);
  assert(world.resolve(first) && world.resolve(first)->has_player());
  assert(world.remove(replacement) == WorldMutation::ignored);
  assert(world.remove(first) == WorldMutation::removed);
  assert(!world.contains(first));
  assert(world.install_player(replacement) == WorldMutation::installed);
  assert(!world.contains(first) && world.contains(replacement));
  assert(world.resolve(replacement)->player->state.byte == 0);
  assert(world.resolve(replacement)->player->state.type == 1);
  assert(world.remove(first) == WorldMutation::ignored);
  world.reset();
  assert(world.entity_count() == 0);
}

void sparse_updates_and_absence() {
  WorldState world;
  const EntityHandle handle{32769};
  assert(world.install_player(handle) == WorldMutation::installed);
  const auto packet = sparse(91, 173, 0x123456u);
  const auto result = world.apply_player_sparse(handle, packet);
  assert(result.mutation == WorldMutation::updated);
  assert(result.unknown_field == 0 && !result.packet_failed);
  const auto* state = world.resolve(handle);
  assert(state && state->player);
  assert(state->player->state.gaze == 91 && state->player->state.byte == 173 &&
         state->player->state.flags == 0x123456u);

  const auto absent = sparse(17, 0, 0);
  const auto ignored = world.apply_player_sparse(EntityHandle{65537}, absent);
  assert(ignored.mutation == WorldMutation::ignored);
  assert(world.resolve(handle)->player->state.byte == 173);

  const std::array unknown{std::byte{7}, std::byte{1}, std::byte{2}};
  PacketReader reader(unknown);
  const auto unknown_result = world.apply_player_sparse(handle, reader);
  assert(unknown_result.mutation == WorldMutation::updated);
  assert(unknown_result.unknown_field == 9);
  assert(!unknown_result.packet_failed);
}

void selection_and_frame_projection() {
  WorldState world;
  const std::array handles{EntityHandle{32769}, EntityHandle{32770},
                           EntityHandle{32771}, EntityHandle{32772}};
  for (const auto handle : handles) {
    assert(world.install(handle) == WorldMutation::installed);
  }
  const std::array selected{handles[0], handles[1], handles[1]};
  assert(world.set_selection(handles[0], selected));
  assert(world.primary() == handles[0]);
  assert(world.selection().size() == 2);
  assert(world.selected(handles[1]));
  const std::array collection{handles[2], handles[0], handles[2]};
  assert(world.set_collection(collection));
  assert(world.collection().size() == 2);
  assert(world.set_group(0, handles[3], true));
  assert(world.group_active(0) && world.group(0) == handles[3]);
  assert(world.set_current_map(handles[0], true));
  assert(world.current_map_ready());

  const auto frame = world.frame_entities();
  assert((frame == std::vector{handles[2], handles[0], handles[3], handles[1]}));
  assert(world.remove(handles[0]) == WorldMutation::removed);
  assert(!world.primary() && !world.selected(handles[0]));
  assert(!world.current_map_ready());
  assert(world.selection().size() == 1 && world.collection().size() == 1);
  const auto after = world.frame_entities();
  assert((after == std::vector{handles[2], handles[3], handles[1]}));
}

}  // namespace

int main() {
  handle_identity();
  install_remove_reuse();
  sparse_updates_and_absence();
  selection_and_frame_projection();
}
