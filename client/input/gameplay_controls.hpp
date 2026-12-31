#pragma once

#include "input/gameplay_input.hpp"
#include "input/keyboard.hpp"

#include <cstdint>
#include <optional>

namespace florr::client::input {

enum class GameplayUiBlockRole : std::uint8_t {
  none,
  primary_global,
  connection_first,
  connection_second,
  secondary_global,
  tertiary_global,
};

struct GameplayUiBlockState {
  GameplayUiBlockRole selected_role{GameplayUiBlockRole::none};
  bool modal_open{};
  bool selected_virtual_block{};

  [[nodiscard]] bool blocked() const noexcept {
    return selected_role != GameplayUiBlockRole::none || modal_open ||
           selected_virtual_block;
  }
};

struct GameplayDeviceState {
  // These values are the cached results of the original browser/device
  // detector. The detector itself remains a browser host concern.
  bool mobile_detector{};
  bool touch_available{};
  std::int32_t active_touch_count{};
  bool mouse_override{};
};

[[nodiscard]] bool gameplay_analog_mode(
    const GameplayDeviceState& device) noexcept;
[[nodiscard]] bool gameplay_keyboard_mode(
    const GameplayDeviceState& device, bool keyboard_movement_setting) noexcept;

struct GameplayActionSurface {
  bool scene_active{};
  std::uint8_t active_primary{};
  std::uint8_t active_secondary{};
  std::uint8_t fallback_primary{};
  std::uint8_t fallback_secondary{};
  std::uint8_t mouse_primary{};
  std::uint8_t mouse_secondary{};
};

struct GameplayExtraButtonGate {
  bool current_scene_available{};
  bool current_scene_entry_available{};
  bool warp_active{};
  bool primary_connection_scene_available{};
  bool followed_entity_blocks{};
  bool fallback_scene_flag{};
  std::int32_t mode{};
  bool mode_gate{};
};

struct GameplayMovementSurface {
  bool entity_present{};
  float previous_angle{};
  double player_x{};
  double player_y{};

  bool analog_scene_active{};
  float analog_angle{};
  float analog_magnitude{};
  float fallback_analog_angle{};
  float fallback_analog_magnitude{};

  std::int32_t pointer_x{};
  std::int32_t pointer_y{};
  std::int32_t viewport_width{};
  std::int32_t viewport_height{};
  float camera_x{};
  float camera_y{};
  float zoom_scale{1.0f};
  bool pointer_captured{};
};

struct GameplaySamplingContext {
  bool connection_ready{};
  bool player_view_ready{};
  std::uint8_t tutorial_buttons{};
  float rotation_setting{};
  float zoom{};

  GameplayUiBlockState ui{};
  GameplayDeviceState device{};
  GameplayActionSurface actions{};
  GameplayExtraButtonGate extra{};

  bool settings_initialized{};
  bool invert_attack{};
  bool invert_defend{};
  bool keyboard_movement_setting{};
  GameplayMovementSurface movement{};
};

[[nodiscard]] std::uint32_t gameplay_buttons(
    const Keyboard& keyboard, const GameplaySamplingContext& context) noexcept;

[[nodiscard]] GameplayInputSample sample_gameplay_input(
    const Keyboard& keyboard, const GameplaySamplingContext& context) noexcept;

// The original f2416 returns before sampling when the active connection or
// current view is unavailable. Keep that lifecycle gate explicit.
[[nodiscard]] std::optional<GameplayInputSample> try_sample_gameplay_input(
    const Keyboard& keyboard,
    const GameplaySamplingContext& context) noexcept;

}  // namespace florr::client::input
