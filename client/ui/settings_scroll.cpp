#include "ui/settings_scroll.hpp"

#include <algorithm>
#include <cmath>

namespace florr::client::ui {
namespace {

constexpr double boundary_rate = -0x1.b6b7d3a7ff01ep-7;
constexpr double friction_rate = -0x1.9e4b5e24748fcp-8;

double weight(double exponent) noexcept {
  const double raw = std::expm1(exponent);
  return raw > 0.0 ? 0.0 : std::min(-raw, 1.0);
}

float approach(float previous, double target, double amount) noexcept {
  const double start = previous;
  double next = (target - start) * amount + start;
  if (amount > 0.0 && next == start)
    next = std::nextafter(start, target);
  return static_cast<float>(next);
}

float nonnegative(float value) noexcept {
  if (std::isnan(value)) return value;
  return value > 0.0f ? value : 0.0f;
}

float rebound(float& target, float maximum, double amount) noexcept {
  if (maximum < target) target = approach(target, maximum, amount);
  if (target < 0.0f) target = approach(target, 0.0, amount);
  return target;
}

float rubber_band(float value, float maximum) noexcept {
  if (value > maximum)
    value = maximum + std::pow(value - maximum, 0.8f);
  if (value < 0.0f) value = -std::pow(-value, 0.8f);
  return value;
}

void hard_bounds(float& target, float& displayed, float maximum) noexcept {
  if (target > maximum) target = maximum;
  if (displayed > maximum) displayed = maximum;
  if (target < 0.0f) target = 0.0f;
  if (displayed < 0.0f) displayed = 0.0f;
}

void activity(SettingsScrollMotion& motion, core::ScalarClock clock) noexcept {
  motion.last_activity = clock.now();
  motion.activity_pending = true;
}

}  // namespace

bool settings_scroll_direct_interaction(
    const input::PointerTargetState& pointer,
    input::InputGeneration generation) noexcept {
  return pointer.generation == generation &&
         (pointer.primary_down || pointer.active_touches != 0 ||
          pointer.keyboard_down);
}

void advance_settings_scroll(SettingsScrollMotion& motion,
                             const SettingsScrollFrame& frame) noexcept {
  if (!frame.current_input) {
    motion.activity_pending = false;
  }

  if (frame.pointer_movement) {
    const auto delta = *frame.pointer_movement;
    motion.target.x += delta.x;
    motion.target.y += delta.y;
    if (frame.touch_physics) {
      const double amount = weight(frame.elapsed_ms * boundary_rate);
      motion.velocity.x =
          approach(motion.velocity.x,
                   static_cast<double>(delta.x) / frame.elapsed_ms, amount);
      motion.velocity.y =
          approach(motion.velocity.y,
                   static_cast<double>(delta.y) / frame.elapsed_ms, amount);
    }
    activity(motion, frame.clock);
  } else if (frame.touch_physics) {
    motion.target.x = static_cast<float>(
        static_cast<double>(motion.velocity.x) * frame.elapsed_ms +
        static_cast<double>(motion.target.x));
    motion.target.y = static_cast<float>(
        static_cast<double>(motion.velocity.y) * frame.elapsed_ms +
        static_cast<double>(motion.target.y));
    const double amount = weight(frame.elapsed_ms * friction_rate);
    motion.velocity.x = approach(motion.velocity.x, 0.0, amount);
    motion.velocity.y = approach(motion.velocity.y, 0.0, amount);
  }

  const float fit_scale = frame.viewport.width / frame.content.width;
  if (frame.touch_physics) {
    motion.scale = fit_scale;
  } else {
    if (frame.wheel_target &&
        !(frame.current_input && frame.direct_pointer_interaction)) {
      const float distance = static_cast<float>(
          frame.wheel_delta * 75.0 * static_cast<double>(motion.scale));
      if (frame.wheel_delta != 0.0) activity(motion, frame.clock);
      if (frame.viewport.width / frame.content.width <
          frame.viewport.height / frame.content.height) {
        motion.target.x += distance;
      } else {
        motion.target.y += distance;
      }
    }
    motion.maximum_scale = fit_scale;
    motion.scale = fit_scale;
    motion.target_scale = fit_scale;
  }

  motion.maximum_offset = {
      nonnegative(frame.content.width * motion.scale - frame.viewport.width),
      nonnegative(frame.content.height * motion.scale - frame.viewport.height),
  };

  auto target = motion.target;
  if (frame.touch_physics) {
    if (!frame.pointer_movement) {
      const double amount = weight(frame.elapsed_ms * boundary_rate);
      target.x = rebound(motion.target.x, motion.maximum_offset.x, amount);
      target.y = rebound(motion.target.y, motion.maximum_offset.y, amount);
    }
    target.x = rubber_band(target.x, motion.maximum_offset.x);
    target.y = rubber_band(target.y, motion.maximum_offset.y);
  } else {
    hard_bounds(motion.target.x, motion.displayed.x, motion.maximum_offset.x);
    hard_bounds(motion.target.y, motion.displayed.y, motion.maximum_offset.y);
    target = motion.target;
  }

  const bool direct =
      frame.current_input && frame.direct_pointer_interaction;
  const double horizontal =
      direct || frame.horizontal_scrollbar_dragged ? 0.5 : 0.2;
  const double vertical =
      direct || frame.vertical_scrollbar_dragged ? 0.5 : 0.8;
  motion.displayed.x =
      approach(motion.displayed.x, target.x,
               weight(std::log(1.0 - horizontal) * 0.06 * frame.elapsed_ms));
  motion.displayed.y =
      approach(motion.displayed.y, target.y,
               weight(std::log(vertical) * 0.06 * frame.elapsed_ms));

  if (motion.displayed.x > motion.maximum_offset.x)
    motion.displayed.x = motion.maximum_offset.x;
  if (motion.displayed.x < 0.0f) motion.displayed.x = 0.0f;
}

}  // namespace florr::client::ui
