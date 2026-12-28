#pragma once

#include "render/canvas_commands.hpp"

#include <array>
#include <cstdint>

namespace florr::client::render {

// Typed state used by the single-player-byte draw.  The host adapter owns the
// translation from the frozen Wasm object layout into this representation.
struct PlayerByteContextState {
  std::uint32_t id{};
  bool matrix_dirty{};
  bool compose{};
  std::array<float, 6> local_matrix{};
  std::array<float, 6> cached_matrix{};
  std::array<float, 6> parent_matrix{};
  bool grayscale{};
  std::array<std::uint8_t, 3> tint{};
  std::uint8_t tint_strength{};
  std::array<std::uint8_t, 3> fill_color{};
  std::uint8_t fill_dirty{};
};

struct PlayerByteGeometry {
  std::array<double, 2> outer_position{};
  std::array<double, 2> inner_position{};
  float outer_scale{};
  float inner_scale{};
};

void render_player_byte_core(
    CanvasCommands& commands, PlayerByteContextState& context,
    const PlayerByteGeometry& geometry, std::uint32_t value,
    std::array<std::uint8_t, 3> color) noexcept;

}  // namespace florr::client::render
