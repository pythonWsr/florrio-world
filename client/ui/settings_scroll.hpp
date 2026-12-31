#pragma once

#include "core/scalar_animation.hpp"
#include "input/rectangle.hpp"
#include "ui/checkbox.hpp"

#include <optional>

namespace florr::client::ui {

struct SettingsScrollMotion {
  input::Point displayed{};
  input::Point target{};
  input::Point velocity{};
  input::Point maximum_offset{};
  float scale{1.0f};
  float maximum_scale{1.0f};
  float target_scale{1.0f};
  double last_activity{};
  bool activity_pending{};
};

// Settings fits its content width and disables zoom. Input routing supplies
// previous-minus-current movement for one captured pointer, including a zero
// movement on acquisition. Capturing multiple pointers is a separate stage.
struct SettingsScrollFrame {
  CheckboxExtent viewport{};
  CheckboxExtent content{};
  double elapsed_ms{};
  bool touch_physics{};
  bool current_input{};
  bool direct_pointer_interaction{};
  bool wheel_target{};
  double wheel_delta{};
  std::optional<input::Point> pointer_movement{};
  bool horizontal_scrollbar_dragged{};
  bool vertical_scrollbar_dragged{};
  core::ScalarClock clock{};
};

bool settings_scroll_direct_interaction(
    const input::PointerTargetState& pointer,
    input::InputGeneration generation) noexcept;

// Numerical motion only: this does not register input, clip content, draw
// scrollbars or resolve pointer ownership.
void advance_settings_scroll(SettingsScrollMotion& motion,
                             const SettingsScrollFrame& frame) noexcept;

}  // namespace florr::client::ui
