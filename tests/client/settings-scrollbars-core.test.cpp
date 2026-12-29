#include "ui/settings_scrollbars.hpp"

#include "render/canvas_commands.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <memory>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
namespace render = florr::client::render;

namespace {

struct Clock {
  double sample{1000.0};
  unsigned calls{};

  static double now(void* context) noexcept {
    auto& self = *static_cast<Clock*>(context);
    ++self.calls;
    return self.sample;
  }
};

ui::SettingsScrollbarFrame frame(Clock& clock) {
  return {
      .origin = {10.0f, 20.0f},
      .viewport = {300.0f, 200.0f},
      .content = {400.0f, 900.0f},
      .surface_pixels = {1280, 720},
      .clock = {&clock, Clock::now},
  };
}

ui::SettingsScrollMotion motion() {
  return {
      .displayed = {40.0f, 80.0f},
      .target = {50.0f, 100.0f},
      .maximum_offset = {200.0f, 475.0f},
      .scale = 0.75f,
      .last_activity = 1000.0,
      .activity_pending = true,
  };
}

void visibility_and_activity() {
  Clock clock;
  auto input = frame(clock);
  auto state = motion();
  ui::SettingsScrollbars bars;
  input.elapsed_ms = 16.0;
  auto layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(layout.horizontal.visible && layout.vertical.visible);
  assert(layout.horizontal.retain_capture && layout.vertical.retain_capture);
  assert(clock.calls == 2);
  clock.sample = 1500.0;
  bars = {};
  layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(layout.horizontal.visible && layout.vertical.visible);
  clock.sample = 1500.0001;
  bars = {};
  layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(!layout.horizontal.visible && layout.vertical.visible);
  input.desktop_pointer_available = false;
  bars = {};
  layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(!layout.horizontal.visible && !layout.vertical.visible);
  state.activity_pending = false;
  clock.calls = 0;
  ui::advance_settings_scrollbars(bars, state, input);
  assert(clock.calls == 0);
}

void capture_and_drag() {
  Clock clock;
  auto input = frame(clock);
  auto state = motion();
  ui::SettingsScrollbars bars;
  bars.horizontal.opacity = 0.75f;
  bars.vertical.opacity = 0.75f;
  const ui::SettingsScrollPointerId touch{
      ui::SettingsScrollPointerId::Kind::touch, 73};
  std::array pointers{
      ui::SettingsScrollPointer{touch, {50.25f, 100.5f}}};
  input.pointers = pointers;
  input.activated_horizontal = touch;
  input.activated_vertical = touch;
  const auto previous = state.target;
  auto layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(bars.horizontal.captured == touch && bars.vertical.captured == touch);
  assert(bars.horizontal.previous_pointer.x == 50.25f);
  assert(bars.horizontal.previous_pointer.y == 100.5f);
  assert(bars.vertical.previous_pointer.x == 50.25f);
  assert(bars.vertical.previous_pointer.y == 100.5f);
  assert(state.target.x == previous.x && state.target.y == previous.y);

  pointers[0].position = {73.5f, 135.75f};
  const float density =
      ui::ui_viewport_scale(input.surface_pixels, input.render_scale, input.device);
  const float horizontal =
      ((73.5f - 50.25f) / layout.horizontal.track_length) *
          input.content.width * density +
      previous.x;
  const float vertical =
      ((135.75f - 100.5f) / layout.vertical.track_length) *
          input.content.height * density +
      previous.y;
  layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(state.target.x == horizontal && state.target.y == vertical);
  assert(bars.horizontal.previous_pointer.y == 135.75f);
  assert(bars.vertical.previous_pointer.x == 73.5f);
  input.pointers = {};
  ui::advance_settings_scrollbars(bars, state, input);
  assert(!bars.horizontal.captured && !bars.vertical.captured);
  input.pointers = pointers;
  ui::advance_settings_scrollbars(bars, state, input);
  assert(bars.horizontal.captured && bars.vertical.captured);
  input.desktop_pointer_available = false;
  ui::advance_settings_scrollbars(bars, state, input);
  assert(!bars.horizontal.captured && !bars.vertical.captured);
}

void geometry_and_nonfinite_lengths() {
  Clock clock;
  auto input = frame(clock);
  auto state = motion();
  ui::SettingsScrollbars bars;
  bars.horizontal.opacity = 0.75f;
  bars.vertical.opacity = 0.75f;
  input.origin = {100000000.0f, -100000000.0f};
  auto layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(layout.horizontal.bounds.left == layout.horizontal.start.x);
  assert(layout.vertical.bounds.top == layout.vertical.start.y);
  state.displayed = {std::numeric_limits<float>::quiet_NaN(),
                     std::numeric_limits<float>::quiet_NaN()};
  layout = ui::advance_settings_scrollbars(bars, state, input);
  assert(std::isnan(layout.horizontal.start.x));
  assert(std::isnan(layout.vertical.start.y));
  const float horizontal_ratio = input.viewport.width /
                                 (state.scale * input.content.width);
  const float vertical_ratio = input.viewport.height /
                               (state.scale * input.content.height);
  assert(layout.horizontal.bounds.width ==
         layout.horizontal.track_length * horizontal_ratio);
  assert(layout.vertical.bounds.height ==
         layout.vertical.track_length * vertical_ratio);
}

void paint_lifetime() {
  auto commands = std::make_unique<render::CanvasCommands>();
  ui::render_settings_scrollbars(*commands, {}, {});
  assert(commands->command_bytes().empty());
  Clock clock;
  auto input = frame(clock);
  auto state = motion();
  ui::SettingsScrollbars bars;
  bars.horizontal.opacity = 0.75f;
  bars.vertical.opacity = 0.75f;
  const auto layout = ui::advance_settings_scrollbars(bars, state, input);
  ui::render_settings_scrollbars(*commands, layout, {.surface = 77});
  assert(!commands->command_bytes().empty());
  commands->clear();
  assert(commands->command_bytes().empty());
}

}  // namespace

int main() {
  visibility_and_activity();
  capture_and_drag();
  geometry_and_nonfinite_lengths();
  paint_lifetime();
}
