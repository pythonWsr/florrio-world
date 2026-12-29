#include "ui/home_toolbar_icons.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace florr::client::ui {
namespace {

constexpr double kRotationEaseRate = 0x1.b6b7d3a7ff01ep-7;

constexpr std::array<SettingsIconPathCommand, 56> kSettingsPath{{
    {SettingsIconPathVerb::move, {15.0f, 6.0f}},
    {SettingsIconPathVerb::line, {13.657f, 6.0f}},
    {SettingsIconPathVerb::cubic,
     {13.586f, 5.801f, 13.505f, 5.606f, 13.413f, 5.415f}},
    {SettingsIconPathVerb::line, {14.364f, 4.464f}},
    {SettingsIconPathVerb::cubic,
     {14.755f, 4.073f, 14.755f, 3.441f, 14.364f, 3.05f}},
    {SettingsIconPathVerb::line, {12.95f, 1.636f}},
    {SettingsIconPathVerb::cubic,
     {12.559f, 1.245f, 11.927f, 1.245f, 11.536f, 1.636f}},
    {SettingsIconPathVerb::line, {10.585f, 2.587f}},
    {SettingsIconPathVerb::cubic,
     {10.394f, 2.495f, 10.199f, 2.414f, 10.0f, 2.343f}},
    {SettingsIconPathVerb::line, {10.0f, 1.0f}},
    {SettingsIconPathVerb::cubic,
     {10.0f, 0.448f, 9.552f, 0.0f, 9.0f, 0.0f}},
    {SettingsIconPathVerb::line, {7.0f, 0.0f}},
    {SettingsIconPathVerb::cubic,
     {6.448f, 0.0f, 6.0f, 0.448f, 6.0f, 1.0f}},
    {SettingsIconPathVerb::line, {6.0f, 2.343f}},
    {SettingsIconPathVerb::cubic,
     {5.801f, 2.414f, 5.606f, 2.495f, 5.415f, 2.587f}},
    {SettingsIconPathVerb::line, {4.464f, 1.636f}},
    {SettingsIconPathVerb::cubic,
     {4.073f, 1.245f, 3.441f, 1.245f, 3.05f, 1.636f}},
    {SettingsIconPathVerb::line, {1.636f, 3.05f}},
    {SettingsIconPathVerb::cubic,
     {1.245f, 3.441f, 1.245f, 4.073f, 1.636f, 4.464f}},
    {SettingsIconPathVerb::line, {2.587f, 5.415f}},
    {SettingsIconPathVerb::cubic,
     {2.495f, 5.606f, 2.414f, 5.801f, 2.343f, 6.0f}},
    {SettingsIconPathVerb::line, {1.0f, 6.0f}},
    {SettingsIconPathVerb::cubic,
     {0.448f, 6.0f, 0.0f, 6.448f, 0.0f, 7.0f}},
    {SettingsIconPathVerb::line, {0.0f, 9.0f}},
    {SettingsIconPathVerb::cubic,
     {0.0f, 9.552f, 0.448f, 10.0f, 1.0f, 10.0f}},
    {SettingsIconPathVerb::line, {2.343f, 10.0f}},
    {SettingsIconPathVerb::cubic,
     {2.414f, 10.199f, 2.495f, 10.394f, 2.587f, 10.584f}},
    {SettingsIconPathVerb::line, {1.636f, 11.535f}},
    {SettingsIconPathVerb::cubic,
     {1.245f, 11.926f, 1.245f, 12.558f, 1.636f, 12.949f}},
    {SettingsIconPathVerb::line, {3.05f, 14.363f}},
    {SettingsIconPathVerb::cubic,
     {3.441f, 14.754f, 4.073f, 14.754f, 4.464f, 14.363f}},
    {SettingsIconPathVerb::line, {5.415f, 13.412f}},
    {SettingsIconPathVerb::cubic,
     {5.606f, 13.505f, 5.801f, 13.586f, 6.0f, 13.657f}},
    {SettingsIconPathVerb::line, {6.0f, 15.0f}},
    {SettingsIconPathVerb::cubic,
     {6.0f, 15.552f, 6.448f, 16.0f, 7.0f, 16.0f}},
    {SettingsIconPathVerb::line, {9.0f, 16.0f}},
    {SettingsIconPathVerb::cubic,
     {9.552f, 16.0f, 10.0f, 15.552f, 10.0f, 15.0f}},
    {SettingsIconPathVerb::line, {10.0f, 13.657f}},
    {SettingsIconPathVerb::cubic,
     {10.199f, 13.586f, 10.394f, 13.505f, 10.584f, 13.413f}},
    {SettingsIconPathVerb::line, {11.535f, 14.364f}},
    {SettingsIconPathVerb::cubic,
     {11.926f, 14.755f, 12.558f, 14.755f, 12.949f, 14.364f}},
    {SettingsIconPathVerb::line, {14.363f, 12.95f}},
    {SettingsIconPathVerb::cubic,
     {14.754f, 12.559f, 14.754f, 11.927f, 14.363f, 11.536f}},
    {SettingsIconPathVerb::line, {13.412f, 10.585f}},
    {SettingsIconPathVerb::cubic,
     {13.504f, 10.394f, 13.585f, 10.199f, 13.656f, 10.001f}},
    {SettingsIconPathVerb::line, {15.0f, 10.001f}},
    {SettingsIconPathVerb::cubic,
     {15.552f, 10.001f, 16.0f, 9.553f, 16.0f, 9.001f}},
    {SettingsIconPathVerb::line, {16.0f, 7.0f}},
    {SettingsIconPathVerb::cubic,
     {16.0f, 6.448f, 15.552f, 6.0f, 15.0f, 6.0f}},
    {SettingsIconPathVerb::close, {}},
    {SettingsIconPathVerb::move, {6.0f, 8.0f}},
    {SettingsIconPathVerb::cubic,
     {6.0f, 6.897f, 6.897f, 6.0f, 8.0f, 6.0f}},
    {SettingsIconPathVerb::cubic,
     {9.103f, 6.0f, 10.0f, 6.897f, 10.0f, 8.0f}},
    {SettingsIconPathVerb::cubic,
     {10.0f, 9.103f, 9.103f, 10.0f, 8.0f, 10.0f}},
    {SettingsIconPathVerb::cubic,
     {6.897f, 10.0f, 6.0f, 9.103f, 6.0f, 8.0f}},
    {SettingsIconPathVerb::close, {}},
}};

std::uint8_t channel(double value) noexcept {
  if (!(value >= 0.0 && value < 0x1p32)) return 0;
  return static_cast<std::uint8_t>(static_cast<std::uint32_t>(value));
}

std::array<std::uint8_t, 3> apply_icon_color(
    const ToolbarIconColorState& state) noexcept {
  std::array<std::uint8_t, 3> color{255, 255, 255};
  if (state.grayscale) {
    const double brightness =
        color[2] * 0x1.27bb2fec56d5dp-4 +
        (color[0] * 0x1.b367a0f9096bcp-3 +
         color[1] * 0x1.6e2eb1c432ca5p-1);
    color.fill(channel(brightness));
  }
  if (state.tint_strength != 0) {
    const float remaining =
        1.0f - static_cast<float>(
                   static_cast<double>(state.tint_strength) / 255.0);
    for (std::size_t index = 0; index < color.size(); ++index) {
      const float source = static_cast<float>(
          static_cast<double>(color[index]) / 255.0);
      const float tint = static_cast<float>(
          static_cast<double>(state.tint[index]) / 255.0);
      color[index] = channel((remaining * source + tint) * 255.0f);
    }
  }
  return color;
}

void update_rotation(SettingsIconState& state, double delta_ms,
                     bool hovered) noexcept {
  const double current = state.rotation_radians;
  if (hovered) {
    state.rotation_radians = current + delta_ms / 1000.0;
    return;
  }
  const double raw = std::expm1(delta_ms * -kRotationEaseRate);
  const double weight = raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
  double next = (0.0 - current) * weight + current;
  if (weight > 0.0 && next == current) {
    next = std::nextafter(current, 0.0);
  }
  state.rotation_radians = next;
}

input::Affine scaled(const input::Affine& matrix, float scale) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  return {zero_x + a * scale + c * 0.0f,
          zero_y + b * scale + d * 0.0f,
          zero_x + a * 0.0f + c * scale,
          zero_y + b * 0.0f + d * scale,
          x + a * 0.0f + c * 0.0f,
          y + b * 0.0f + d * 0.0f};
}

input::Affine rotated(const input::Affine& matrix,
                      double rotation) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  const float cosine = static_cast<float>(std::cos(rotation));
  const float sine = static_cast<float>(std::sin(rotation));
  return {zero_x + a * cosine + c * sine,
          zero_y + b * cosine + d * sine,
          zero_x + c * cosine - a * sine,
          zero_y + d * cosine - b * sine,
          x + a * 0.0f + c * 0.0f,
          y + b * 0.0f + d * 0.0f};
}

input::Affine centered(const input::Affine& matrix) noexcept {
  const auto [a, b, c, d, x, y] = matrix;
  const float zero_x = x * 0.0f;
  const float zero_y = y * 0.0f;
  return {zero_x + a + c * 0.0f,
          zero_y + b + d * 0.0f,
          zero_x + a * 0.0f + c,
          zero_y + b * 0.0f + d,
          x + a * -8.0f + c * -8.0f,
          y + b * -8.0f + d * -8.0f};
}

void prepare_matrix(render::CanvasCommands& commands,
                    ToolbarIconContext& context) noexcept {
  if (!context.matrix_dirty) return;
  context.matrix_dirty = false;
  auto matrix = context.local_matrix;
  if (context.compose) {
    const auto [a, b, c, d, x, y] = context.parent_matrix;
    const auto& local = context.local_matrix;
    const float zero_x = x * 0.0f;
    const float zero_y = y * 0.0f;
    matrix = {zero_x + a * local[0] + c * local[1],
              zero_y + b * local[0] + d * local[1],
              zero_x + a * local[2] + c * local[3],
              zero_y + b * local[2] + d * local[3],
              x + a * local[4] + c * local[5],
              y + b * local[4] + d * local[5]};
  }
  for (std::size_t index = 0; index < matrix.size(); ++index) {
    if (std::bit_cast<std::uint32_t>(matrix[index]) !=
        std::bit_cast<std::uint32_t>(context.cached_matrix[index])) {
      context.cached_matrix = matrix;
      commands.set_transform(context.id, matrix);
      return;
    }
  }
}

input::Affine settings_transform(const input::Affine& local, float size,
                                 double rotation) noexcept {
  const float scale =
      static_cast<float>(static_cast<double>(size) * 2.55 / 60.0);
  return rotated(scaled(local, scale), rotation);
}

void append_settings_path(render::CanvasCommands& commands,
                          std::uint32_t path) noexcept {
  for (const auto& command : kSettingsPath) {
    switch (command.verb) {
      case SettingsIconPathVerb::move:
        commands.path_move_to(path, command.coordinates[0],
                              command.coordinates[1]);
        break;
      case SettingsIconPathVerb::line:
        commands.path_line_to(path, command.coordinates[0],
                              command.coordinates[1]);
        break;
      case SettingsIconPathVerb::cubic:
        commands.path_bezier_to(path, command.coordinates);
        break;
      case SettingsIconPathVerb::close:
        commands.path_close(path);
        break;
    }
  }
}

}  // namespace

std::span<const SettingsIconPathCommand> settings_icon_path() noexcept {
  return kSettingsPath;
}

std::array<std::uint8_t, 3> toolbar_icon_white_color(
    const ToolbarIconColorState& state) noexcept {
  return apply_icon_color(state);
}

void render_settings_toolbar_icon(
    render::CanvasCommands& commands, ToolbarIconContext& context,
    SettingsIconState& state,
    const SettingsIconInput& input) noexcept {
  update_rotation(state, input.delta_ms, input.hovered);
  const auto local =
      settings_transform(context.local_matrix, input.size,
                         state.rotation_radians);
  context.local_matrix = local;
  context.matrix_dirty = true;
  context.fill_color = apply_icon_color(context.color);
  context.fill_dirty = 0;
  commands.set_fill_color(context.id, context.fill_color[0],
                          context.fill_color[1], context.fill_color[2]);
  if (!state.path_emitted) {
    state.path_id = commands.create_path();
    append_settings_path(commands, state.path_id);
    state.path_emitted = true;
  }
  context.local_matrix = centered(local);
  context.matrix_dirty = true;
  prepare_matrix(commands, context);
  commands.fill_path(context.id, state.path_id, render::FillRule::nonzero);
  context.local_matrix = local;
  context.matrix_dirty = true;
}

void release_settings_toolbar_icon(
    render::CanvasCommands& commands, SettingsIconState& state) noexcept {
  if (state.path_emitted) commands.release_path(state.path_id);
  state.reset();
}

}  // namespace florr::client::ui
