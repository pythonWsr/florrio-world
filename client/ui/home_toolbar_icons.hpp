#pragma once

#include "input/rectangle.hpp"
#include "render/canvas_commands.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace florr::client::ui {

enum class SettingsIconPathVerb : std::uint8_t {
  move,
  line,
  cubic,
  close,
};

struct SettingsIconPathCommand {
  SettingsIconPathVerb verb{};
  std::array<float, 6> coordinates{};
};

std::span<const SettingsIconPathCommand> settings_icon_path() noexcept;

struct ToolbarIconColorState {
  bool grayscale{};
  std::array<std::uint8_t, 3> tint{};
  std::uint8_t tint_strength{};
};

std::array<std::uint8_t, 3> toolbar_icon_white_color(
    const ToolbarIconColorState& state) noexcept;

struct SettingsIconInput {
  float size{};
  double delta_ms{};
  bool hovered{};
};

struct ToolbarIconContext {
  std::uint32_t id{};
  input::Affine local_matrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  input::Affine parent_matrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  input::Affine cached_matrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  bool compose{};
  bool matrix_dirty{};
  ToolbarIconColorState color{};
  std::array<std::uint8_t, 3> fill_color{};
  std::uint8_t fill_dirty{};
};

struct SettingsIconState {
  double rotation_radians{};
  std::uint32_t path_id{};
  bool path_emitted{};

  // Pair with CanvasCommands::reset; otherwise release the live resource.
  void reset() noexcept {
    rotation_radians = 0.0;
    path_id = 0;
    path_emitted = false;
  }
};

void render_settings_toolbar_icon(
    render::CanvasCommands& commands, ToolbarIconContext& context,
    SettingsIconState& state,
    const SettingsIconInput& input) noexcept;

void release_settings_toolbar_icon(
    render::CanvasCommands& commands, SettingsIconState& state) noexcept;

}  // namespace florr::client::ui
