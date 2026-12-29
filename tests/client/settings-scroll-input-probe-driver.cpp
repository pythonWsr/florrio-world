#include "ui/settings_scroll_input.hpp"

#include <bit>
#include <cstdint>
#include <iostream>
#include <vector>

namespace ui = florr::client::ui;

namespace {

float read_float() {
  std::uint32_t bits{};
  std::cin >> bits;
  return std::bit_cast<float>(bits);
}

double read_double() {
  std::uint64_t bits{};
  std::cin >> bits;
  return std::bit_cast<double>(bits);
}

void write_float(float value) {
  std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
}

ui::SettingsScrollPointerId id(std::int64_t value) {
  return {value == -1 ? ui::SettingsScrollPointerId::Kind::mouse
                     : ui::SettingsScrollPointerId::Kind::touch,
          value == -1 ? 0 : value};
}

std::int64_t number(ui::SettingsScrollPointerId value) {
  return value.kind == ui::SettingsScrollPointerId::Kind::mouse ? -1
                                                              : value.touch_id;
}

double now(void*) noexcept { return 1000; }

bool run_capture() {
  bool touch{}, current{};
  std::cin >> touch >> current;
  const auto elapsed = read_double();
  std::int64_t selected{};
  std::size_t count{};
  std::cin >> selected >> count;
  std::vector<ui::SettingsScrollPointer> pointers;
  std::optional<ui::SettingsScrollPointer> active;
  for (std::size_t i = 0; i < count; ++i) {
    std::int64_t pointer{};
    std::cin >> pointer;
    pointers.push_back({id(pointer), {read_float(), read_float()}});
    if (pointer == selected) active = pointers.back();
  }
  if (selected != -2 && !active) return false;
  std::int64_t captured{};
  std::cin >> captured;
  ui::SettingsScrollCapture capture{
      captured == -2 ? std::nullopt
                     : std::optional<ui::SettingsScrollPointerId>{id(captured)},
      {read_float(), read_float()}};
  ui::SettingsScrollMotion motion{
      .displayed = {read_float(), read_float()},
      .target = {read_float(), read_float()},
      .velocity = {read_float(), read_float()},
      .maximum_offset = {},
      .scale = read_float(),
      .maximum_scale = read_float(),
      .target_scale = read_float(),
      .last_activity = 123,
      .activity_pending = true};
  const auto movement = ui::advance_settings_scroll_capture(
      capture, motion, {active, pointers});
  ui::advance_settings_scroll(
      motion, {.viewport = {300, 200},
               .content = {400, 900},
               .elapsed_ms = elapsed,
               .touch_physics = touch,
               .current_input = current,
               .direct_pointer_interaction = selected != -2,
               .pointer_movement = movement,
               .clock = {nullptr, now}});
  std::cout << (capture.pointer ? number(*capture.pointer) : -2) << ' ';
  write_float(capture.previous.x);
  write_float(capture.previous.y);
  for (const float value :
       {motion.displayed.x, motion.displayed.y, motion.target.x,
        motion.target.y, motion.velocity.x, motion.velocity.y,
        motion.maximum_offset.x, motion.maximum_offset.y, motion.scale,
        motion.maximum_scale, motion.target_scale})
    write_float(value);
  std::cout << std::bit_cast<std::uint64_t>(motion.last_activity) << ' '
            << motion.activity_pending << '\n';
  return true;
}

void run_geometry() {
  const florr::client::input::Point origin{read_float(), read_float()};
  const ui::CheckboxExtent viewport{read_float(), read_float()};
  const ui::SettingsScrollMotion motion{.displayed = {read_float(), read_float()},
                                      .scale = read_float()};
  const auto result =
      ui::settings_scroll_content_geometry(origin, viewport, motion);
  for (const auto value : result.transform) write_float(value);
  for (const auto value :
       {result.local_clip.left, result.local_clip.top,
        result.local_clip.width, result.local_clip.height})
    write_float(value);
  std::cout << '\n';
}

}  // namespace

int main() {
  char mode{};
  while (std::cin >> mode) {
    if (mode == 'C') {
      if (!run_capture()) return 1;
    } else if (mode == 'G') {
      run_geometry();
    } else {
      return 1;
    }
    if (!std::cin) return 1;
  }
}
