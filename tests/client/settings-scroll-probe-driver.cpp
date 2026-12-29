#include "ui/settings_scroll.hpp"

#include <bit>
#include <cstdint>
#include <iostream>

namespace ui = florr::client::ui;
namespace input = florr::client::input;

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

double now(void*) noexcept { return 1000.0; }

void write(const ui::SettingsScrollMotion& motion) {
  for (const float value : {
           motion.displayed.x, motion.displayed.y,
           motion.target.x, motion.target.y, motion.velocity.x,
           motion.velocity.y, motion.maximum_offset.x,
           motion.maximum_offset.y, motion.scale, motion.maximum_scale,
           motion.target_scale,
       }) {
    std::cout << std::bit_cast<std::uint32_t>(value) << ' ';
  }
  std::cout << std::bit_cast<std::uint64_t>(motion.last_activity) << ' '
            << motion.activity_pending << '\n';
}

}  // namespace

int main() {
  int touch{};
  while (std::cin >> touch) {
    bool current{}, direct{}, wheel_target{}, pointer{}, horizontal{}, vertical{};
    std::cin >> current >> direct >> wheel_target >> pointer >> horizontal >>
        vertical;
    ui::SettingsScrollFrame frame{
        .viewport = {read_float(), read_float()},
        .content = {read_float(), read_float()},
        .elapsed_ms = read_double(),
        .touch_physics = touch != 0,
        .current_input = current,
        .direct_pointer_interaction = direct,
        .wheel_target = wheel_target,
        .wheel_delta = read_double(),
        .pointer_movement = {},
        .horizontal_scrollbar_dragged = horizontal,
        .vertical_scrollbar_dragged = vertical,
        .clock = {nullptr, now},
    };
    const input::Point movement{read_float(), read_float()};
    if (pointer) frame.pointer_movement = movement;
    ui::SettingsScrollMotion motion{
        .displayed = {read_float(), read_float()},
        .target = {read_float(), read_float()},
        .velocity = {read_float(), read_float()},
        .maximum_offset = {},
        .scale = read_float(),
        .maximum_scale = read_float(),
        .target_scale = read_float(),
        .last_activity = read_double(),
        .activity_pending = false,
    };
    std::cin >> motion.activity_pending;
    if (!std::cin) return 1;
    ui::advance_settings_scroll(motion, frame);
    write(motion);
  }
}
