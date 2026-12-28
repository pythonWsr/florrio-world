#pragma once

#include "world/world_state.hpp"

#include <cstdint>
#include <vector>

namespace florr::client::world {

// A renderer-facing request contains semantic identity only.  The host ABI
// resolves the owner identity to its transform when it crosses into Wasm.
struct PlayerByteDrawRequest {
  EntityHandle owner{};
  std::uint8_t value{};

  bool operator==(const PlayerByteDrawRequest&) const noexcept = default;
};

// Projects the player-byte frame in native source order:
// collection, active groups, selected primary, then selected entries.
// Collection and group entries exclude already-selected owners; selected
// routes do not.  Requests are intentionally not globally deduplicated.
[[nodiscard]] std::vector<PlayerByteDrawRequest> project_player_byte_frame(
    const WorldState& world);

}  // namespace florr::client::world
