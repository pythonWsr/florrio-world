#include "input/gameplay_controls.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::input {
namespace {

bool held(const Keyboard& keyboard, std::uint32_t value) noexcept {
  return keyboard.state(NativeKey{value}).held;
}

float axis(const Keyboard& keyboard, std::uint32_t negative,
           std::uint32_t negative_arrow, std::uint32_t positive,
           std::uint32_t positive_arrow) noexcept {
  float value =
      held(keyboard, negative) || held(keyboard, negative_arrow) ? -1.0f : 0.0f;
  if (held(keyboard, positive) || held(keyboard, positive_arrow)) value += 1.0f;
  return value;
}

std::uint32_t apply_extra_button(
    std::uint32_t buttons, const GameplayExtraButtonGate& gate) noexcept {
  if (!gate.current_scene_available || !gate.current_scene_entry_available ||
      gate.warp_active)
    return buttons;
  const bool scene_allows = gate.primary_connection_scene_available
                                ? !gate.followed_entity_blocks
                                : gate.fallback_scene_flag;
  if (scene_allows && gate.mode == 3 && gate.mode_gate) buttons |= 8u;
  return buttons;
}

std::uint32_t apply_inversions(std::uint32_t buttons,
                               const GameplaySamplingContext& context) noexcept {
  if (!context.settings_initialized) return buttons;
  if ((buttons & 2u) == 0 && context.invert_attack) buttons ^= 1u;
  if (context.invert_defend) buttons ^= 2u;
  return buttons;
}

void pointer_movement(const GameplayMovementSurface& movement, float& angle,
                      float& distance) noexcept {
  const float height_ratio =
      static_cast<float>(movement.viewport_height) / 1080.0f;
  const float width_ratio = static_cast<float>(movement.viewport_width) / 1920.0f;
  const float viewport_ratio =
      height_ratio > width_ratio ? height_ratio : width_ratio;
  const float screen_scale = movement.zoom_scale * viewport_ratio;

  const double y_delta =
      static_cast<double>(static_cast<float>(movement.pointer_y)) -
      static_cast<double>(movement.viewport_height) * 0.5;
  const double x_delta =
      static_cast<double>(static_cast<float>(movement.pointer_x)) -
      static_cast<double>(movement.viewport_width) * 0.5;
  const float world_y =
      movement.camera_y + static_cast<float>(y_delta) / screen_scale;
  const float world_x =
      movement.camera_x + static_cast<float>(x_delta) / screen_scale;
  const float player_y = static_cast<float>(movement.player_y);
  const float player_x = static_cast<float>(movement.player_x);

  angle = std::atan2(world_y - player_y, world_x - player_x);
  const double dx = static_cast<double>(player_x) - world_x;
  const double dy = static_cast<double>(player_y) - world_y;
  const float radial = static_cast<float>(std::sqrt(dx * dx + dy * dy));
  const float uncaptured_distance = std::max(radial - 5.0f, 0.0f);
  distance = movement.pointer_captured ? 0.0f : uncaptured_distance;
}

void movement_sample(const Keyboard& keyboard,
                     const GameplaySamplingContext& context, float& angle,
                     float& distance) noexcept {
  const auto& movement = context.movement;
  angle = 0.0f;
  distance = 0.0f;
  if (!movement.entity_present) return;

  const bool keyboard_mode =
      context.settings_initialized &&
      gameplay_keyboard_mode(context.device, context.keyboard_movement_setting);
  if (keyboard_mode) {
    const bool ui_blocked = context.ui.blocked();
    const float x = ui_blocked ? 0.0f : axis(keyboard, 4, 80, 7, 79);
    const float y = ui_blocked ? 0.0f : axis(keyboard, 26, 82, 22, 81);
    const float magnitude =
        static_cast<float>(std::sqrt(static_cast<double>(x) * x +
                                     static_cast<double>(y) * y));
    if (magnitude == 0.0f) {
      angle = movement.previous_angle;
      return;
    }
    angle = std::atan2(y, x);
    distance = 1000.0f;
    return;
  }

  if (gameplay_analog_mode(context.device)) {
    angle = movement.analog_scene_active ? movement.analog_angle
                                         : movement.fallback_analog_angle;
    const float magnitude = movement.analog_scene_active
                                ? movement.analog_magnitude
                                : movement.fallback_analog_magnitude;
    distance = magnitude * 200.0f;
    return;
  }

  pointer_movement(movement, angle, distance);
}

}  // namespace

bool gameplay_analog_mode(const GameplayDeviceState& device) noexcept {
  return device.mobile_detector ||
         ((device.touch_available || device.active_touch_count > 0) &&
          !device.mouse_override);
}

bool gameplay_keyboard_mode(const GameplayDeviceState& device,
                            bool keyboard_movement_setting) noexcept {
  if (device.mobile_detector) return false;
  if (!(device.mouse_override ||
        (!device.touch_available && device.active_touch_count <= 0)))
    return false;
  return keyboard_movement_setting;
}

std::uint32_t gameplay_buttons(
    const Keyboard& keyboard, const GameplaySamplingContext& context) noexcept {
  std::uint32_t buttons =
      static_cast<std::uint32_t>(context.tutorial_buttons) << 2;
  const bool analog = gameplay_analog_mode(context.device);
  const bool ui_blocked = context.ui.blocked();

  if (analog) {
    const auto& actions = context.actions;
    const std::uint8_t primary =
        actions.scene_active ? actions.active_primary : actions.fallback_primary;
    const std::uint8_t secondary = actions.scene_active
                                       ? actions.active_secondary
                                       : actions.fallback_secondary;
    buttons |= primary;
    if (secondary) buttons |= 2u;
  } else if (!context.movement.pointer_captured) {
    buttons |= context.actions.mouse_primary;
    if (context.actions.mouse_secondary) buttons |= 2u;
  }

  if (!ui_blocked && !context.movement.pointer_captured) {
    if (held(keyboard, 44)) buttons |= 1u;
    if (held(keyboard, 225) || held(keyboard, 229)) buttons |= 2u;
  }

  buttons = apply_extra_button(buttons, context.extra);
  return apply_inversions(buttons, context);
}

GameplayInputSample sample_gameplay_input(
    const Keyboard& keyboard, const GameplaySamplingContext& context) noexcept {
  GameplayInputSample sample;
  sample.buttons = gameplay_buttons(keyboard, context);
  sample.rotation_control = gameplay_rotation_control(context.rotation_setting);
  sample.zoom = context.zoom;
  movement_sample(keyboard, context, sample.angle, sample.distance);
  return sample;
}

std::optional<GameplayInputSample> try_sample_gameplay_input(
    const Keyboard& keyboard,
    const GameplaySamplingContext& context) noexcept {
  if (!context.connection_ready || !context.player_view_ready) return std::nullopt;
  return sample_gameplay_input(keyboard, context);
}

}  // namespace florr::client::input
