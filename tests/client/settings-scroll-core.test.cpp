#include "ui/settings_scroll.hpp"

#include <cassert>
#include <cmath>

namespace ui = florr::client::ui;
namespace input = florr::client::input;

namespace {

struct Clock {
  double sample{1000.0};
  int calls{};

  static double now(void* context) noexcept {
    auto& self = *static_cast<Clock*>(context);
    ++self.calls;
    return self.sample;
  }
};

ui::SettingsScrollFrame frame(Clock& clock) {
  return {
      .viewport = {300.0f, 200.0f},
      .content = {250.0f, 500.0f},
      .elapsed_ms = 16.0,
      .current_input = true,
      .wheel_target = true,
      .clock = {&clock, Clock::now},
  };
}

void wheel_order_and_clock() {
  Clock clock;
  ui::SettingsScrollMotion motion;
  auto input = frame(clock);
  input.wheel_delta = 1.0;
  ui::advance_settings_scroll(motion, input);
  assert(motion.scale == 1.2f);
  assert(motion.maximum_offset.x == 0.0f);
  assert(motion.maximum_offset.y == 400.0f);
  assert(motion.target.y == 75.0f);
  assert(motion.displayed.y > 0.0f && motion.displayed.y < 75.0f);
  assert(motion.last_activity == clock.sample);
  assert(motion.activity_pending && clock.calls == 1);

  input.wheel_delta = 0.0;
  input.current_input = false;
  ui::advance_settings_scroll(motion, input);
  assert(!motion.activity_pending);
  assert(motion.last_activity == clock.sample);
  assert(clock.calls == 1);

  input.current_input = true;
  input.direct_pointer_interaction = true;
  input.wheel_delta = 2.0;
  const float previous = motion.target.y;
  ui::advance_settings_scroll(motion, input);
  assert(motion.target.y == previous);
  assert(clock.calls == 1);
}

void touch_inertia_and_bounds() {
  Clock clock;
  ui::SettingsScrollMotion motion;
  auto input = frame(clock);
  input.touch_physics = true;
  input.direct_pointer_interaction = true;
  input.pointer_movement = input::Point{0.0f, -50.0f};
  ui::advance_settings_scroll(motion, input);
  assert(motion.target.y == -50.0f);
  assert(motion.displayed.y < 0.0f && motion.displayed.y > -50.0f);
  assert(motion.velocity.y < 0.0f);
  assert(motion.maximum_scale == 1.0f && motion.target_scale == 1.0f);
  assert(clock.calls == 1);

  const float velocity = motion.velocity.y;
  input.direct_pointer_interaction = false;
  input.pointer_movement.reset();
  ui::advance_settings_scroll(motion, input);
  assert(motion.velocity.y > velocity && motion.velocity.y < 0.0f);
  assert(clock.calls == 1);
  for (int index = 0; index < 200; ++index)
    ui::advance_settings_scroll(motion, input);
  assert(std::abs(motion.displayed.y) < 0.01f);

  motion.target = {40.0f, 800.0f};
  motion.displayed = {60.0f, 900.0f};
  input.touch_physics = false;
  ui::advance_settings_scroll(motion, input);
  assert(motion.target.x == 0.0f && motion.displayed.x == 0.0f);
  assert(motion.target.y == 400.0f && motion.displayed.y == 400.0f);
}

void pointer_and_scrollbar_smoothing() {
  Clock clock;
  auto input = frame(clock);
  ui::SettingsScrollMotion normal{.target = {0.0f, 200.0f}};
  auto dragged = normal;
  ui::advance_settings_scroll(normal, input);
  input.vertical_scrollbar_dragged = true;
  ui::advance_settings_scroll(dragged, input);
  assert(dragged.displayed.y > normal.displayed.y);
  assert(clock.calls == 0);
  input.pointer_movement = input::Point{};
  ui::advance_settings_scroll(dragged, input);
  assert(clock.calls == 1);
}

}  // namespace

int main() {
  wheel_order_and_clock();
  touch_inertia_and_bounds();
  pointer_and_scrollbar_smoothing();
}
