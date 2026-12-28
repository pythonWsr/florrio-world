#include "render/player_byte_core.hpp"

#include <bit>
#include <cmath>

namespace florr::client::render {
namespace {

std::uint8_t channel(float value) noexcept {
  if (!(value >= 0.0f && value < 0x1p32f)) return 0;
  return static_cast<std::uint8_t>(static_cast<std::uint32_t>(value));
}

void prepare_matrix(CanvasCommands& commands,
                    PlayerByteContextState& context) noexcept {
  if (!context.matrix_dirty) return;
  context.matrix_dirty = false;

  std::array<float, 6> matrix{};
  if (context.compose) {
    const auto& local = context.local_matrix;
    const auto& parent = context.parent_matrix;
    matrix[0] = parent[4] * 0.0f +
        (parent[0] * local[0] + parent[2] * local[1]);
    matrix[1] = parent[5] * 0.0f +
        (parent[1] * local[0] + parent[3] * local[1]);
    matrix[2] = parent[4] * 0.0f +
        (parent[0] * local[2] + parent[2] * local[3]);
    matrix[3] = parent[5] * 0.0f +
        (parent[1] * local[2] + parent[3] * local[3]);
    matrix[4] = parent[4] +
        (parent[0] * local[4] + parent[2] * local[5]);
    matrix[5] = parent[5] +
        (parent[1] * local[4] + parent[3] * local[5]);
  } else {
    matrix = context.local_matrix;
  }

  for (std::size_t index = 0; index < matrix.size(); ++index) {
    if (std::bit_cast<std::uint32_t>(context.cached_matrix[index]) !=
        std::bit_cast<std::uint32_t>(matrix[index])) {
      context.cached_matrix = matrix;
      commands.set_transform(context.id, matrix);
      return;
    }
  }
}

void apply_color(CanvasCommands& commands, PlayerByteContextState& context,
                 std::array<std::uint8_t, 3> color) noexcept {
  if (context.grayscale) {
    const double brightness = color[2] * 0x1.27bb2fec56d5dp-4 +
        (color[0] * 0x1.b367a0f9096bcp-3 +
         color[1] * 0x1.6e2eb1c432ca5p-1);
    const auto grey = static_cast<std::uint8_t>(
        static_cast<std::uint32_t>(brightness));
    color.fill(grey);
  }
  if (const auto strength = context.tint_strength) {
    const float remaining =
        1.0f - static_cast<float>(static_cast<double>(strength) / 255.0);
    for (std::size_t index = 0; index < color.size(); ++index) {
      const float source = static_cast<float>(
          static_cast<double>(color[index]) / 255.0);
      const float tint = static_cast<float>(
          static_cast<double>(context.tint[index]) / 255.0);
      color[index] = channel((remaining * source + tint) * 255.0f);
    }
  }
  context.fill_color = color;
  context.fill_dirty = 0;
  commands.set_fill_color(context.id, color[0], color[1], color[2]);
}

}  // namespace

void render_player_byte_core(
    CanvasCommands& commands, PlayerByteContextState& context,
    const PlayerByteGeometry& geometry, std::uint32_t value,
    std::array<std::uint8_t, 3> color) noexcept {
  commands.begin_path(context.id);
  prepare_matrix(commands, context);

  const auto byte = value & 255u;
  const float start =
      byte == 9 ? 0x1.921fb6p+0f : byte == 10 ? -0x1.921fb6p+0f : 0.0f;
  const float end =
      byte == 9 ? 0x1.2d97c8p+2f : byte == 10 ? 0x1.921fb6p+0f
                                               : 0x1.921fb6p+2f;

  commands.arc(
      context.id, static_cast<float>(geometry.outer_position[0]),
      static_cast<float>(geometry.outer_position[1]),
      static_cast<float>(0x1.cccccccccccccp+1 /
                         static_cast<double>(geometry.outer_scale)),
      start, end, false);
  apply_color(commands, context, {0, 0, 0});
  commands.fill(context.id);
  commands.begin_path(context.id);
  prepare_matrix(commands, context);
  commands.arc(context.id, static_cast<float>(geometry.inner_position[0]),
               static_cast<float>(geometry.inner_position[1]),
               3.0f / geometry.inner_scale, start, end, false);
  apply_color(commands, context, color);
  commands.fill(context.id);
}

}  // namespace florr::client::render
