#include "world/player_frame.hpp"

#include <algorithm>

namespace florr::client::world {

std::vector<PlayerByteDrawRequest> project_player_byte_frame(
    const WorldState& world) {
  std::vector<PlayerByteDrawRequest> result;
  if (!world.current_map_ready()) return result;

  // Build the selected-owner set once.  A frame can contain thousands of
  // selected references, so checking every reference for every draw would
  // turn the projection into a quadratic scan.
  std::vector<EntityHandle> selected_owners;
  const auto add_selected = [&](EntityHandle reference) {
    if (!reference.valid() || !world.contains(reference)) return;
    selected_owners.push_back(reference);
    const auto* state = world.resolve(reference);
    if (state && state->player) selected_owners.push_back(state->player->owner);
  };
  if (const auto primary = world.primary()) add_selected(*primary);
  for (const auto reference : world.selection()) add_selected(reference);
  std::sort(selected_owners.begin(), selected_owners.end());
  selected_owners.erase(
      std::unique(selected_owners.begin(), selected_owners.end()),
      selected_owners.end());
  const auto selected_owner = [&](EntityHandle owner) {
    return std::binary_search(selected_owners.begin(), selected_owners.end(),
                              owner);
  };

  const auto emit = [&](EntityHandle entity, bool exclude_selected) {
    const auto* state = world.resolve(entity);
    if (!state || !state->player) return;
    const auto owner = state->player->owner;
    if (!owner.valid() || !world.contains(owner)) return;
    if (exclude_selected && selected_owner(owner)) return;
    result.push_back(
        {.owner = owner, .value = state->player->state.byte});
  };

  for (const auto entity : world.collection()) emit(entity, true);
  for (std::size_t index = 0; index < WorldState::group_capacity; ++index) {
    if (world.group_active(index)) emit(*world.group(index), true);
  }
  if (const auto primary = world.primary()) emit(*primary, false);
  for (const auto entity : world.selection()) emit(entity, false);
  return result;
}

}  // namespace florr::client::world
