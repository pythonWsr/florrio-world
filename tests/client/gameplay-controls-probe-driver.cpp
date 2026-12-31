#include "input/gameplay_controls.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

template <class Value, class Bits>
Value floating() {
  std::string text;
  std::cin >> text;
  return std::bit_cast<Value>(static_cast<Bits>(std::stoull(text, nullptr, 16)));
}

constexpr std::array<std::uint32_t, 11> physical_keys{
    4, 7, 26, 22, 80, 79, 82, 81, 44, 225, 229};

void print_float(float value) {
  std::cout << std::hex << std::setfill('0') << std::setw(8)
            << std::bit_cast<std::uint32_t>(value) << std::dec;
}

}  // namespace

int main() {
  using namespace florr::client::input;
  std::uint32_t flags;
  while (std::cin >> flags) {
    GameplaySamplingContext context;
    std::uint32_t tutorial, key_mask, extra_flags, ui_role;
    unsigned mouse_primary, mouse_secondary, active_primary, active_secondary;
    unsigned fallback_primary, fallback_secondary, mode_gate;
    std::cin >> context.device.active_touch_count >> tutorial >> key_mask >>
        mouse_primary >> mouse_secondary >> active_primary >> active_secondary >>
        fallback_primary >> fallback_secondary >> extra_flags >>
        context.extra.mode >> mode_gate >> ui_role;
    const auto flag = [flags](unsigned bit) {
      return (flags & (std::uint32_t{1} << bit)) != 0;
    };
    context.connection_ready = flag(0);
    context.player_view_ready = flag(1);
    context.movement.entity_present = flag(2);
    context.settings_initialized = flag(3);
    context.invert_attack = flag(4);
    context.invert_defend = flag(5);
    context.keyboard_movement_setting = flag(6);
    context.movement.analog_scene_active = flag(8);
    context.movement.pointer_captured = flag(9);
    context.actions.scene_active = flag(8);
    context.device.mobile_detector = flag(11);
    context.device.touch_available = flag(12);
    context.device.mouse_override = flag(13);
    context.ui.selected_virtual_block = flag(15);
    context.ui.modal_open = flag(16);
    context.ui.selected_role = static_cast<GameplayUiBlockRole>(ui_role);
    context.tutorial_buttons = static_cast<std::uint8_t>(tutorial);
    context.actions.mouse_primary = static_cast<std::uint8_t>(mouse_primary);
    context.actions.mouse_secondary = static_cast<std::uint8_t>(mouse_secondary);
    context.actions.active_primary = static_cast<std::uint8_t>(active_primary);
    context.actions.active_secondary = static_cast<std::uint8_t>(active_secondary);
    context.actions.fallback_primary = static_cast<std::uint8_t>(fallback_primary);
    context.actions.fallback_secondary = static_cast<std::uint8_t>(fallback_secondary);
    const auto extra = [extra_flags](unsigned bit) {
      return (extra_flags & (std::uint32_t{1} << bit)) != 0;
    };
    context.extra.current_scene_available = extra(0);
    context.extra.current_scene_entry_available = extra(1);
    context.extra.warp_active = extra(2);
    context.extra.primary_connection_scene_available = extra(3) && extra(4);
    context.extra.followed_entity_blocks = extra(5) && extra(6);
    context.extra.fallback_scene_flag = extra(7);
    context.extra.mode_gate = mode_gate != 0;
    context.movement.previous_angle = floating<float, std::uint32_t>();
    context.movement.player_x = floating<double, std::uint64_t>();
    context.movement.player_y = floating<double, std::uint64_t>();
    context.movement.analog_angle = floating<float, std::uint32_t>();
    context.movement.analog_magnitude = floating<float, std::uint32_t>();
    context.movement.fallback_analog_angle = floating<float, std::uint32_t>();
    context.movement.fallback_analog_magnitude = floating<float, std::uint32_t>();
    std::cin >> context.movement.pointer_x >> context.movement.pointer_y >>
        context.movement.viewport_width >> context.movement.viewport_height;
    context.movement.camera_x = floating<float, std::uint32_t>();
    context.movement.camera_y = floating<float, std::uint32_t>();
    context.movement.zoom_scale = floating<float, std::uint32_t>();
    context.rotation_setting = floating<float, std::uint32_t>();
    context.zoom = floating<float, std::uint32_t>();
    const float atan_y = floating<float, std::uint32_t>();
    const float atan_x = floating<float, std::uint32_t>();
    Keyboard keyboard;
    for (unsigned index = 0; index < physical_keys.size(); ++index) {
      if (key_mask & (std::uint32_t{1} << index))
        (void)keyboard.dispatch(KeyEvent{NativeKey{physical_keys[index]}, true});
    }
    const auto sample = sample_gameplay_input(keyboard, context);
    std::cout << bool(try_sample_gameplay_input(keyboard, context)) << ' '
              << context.ui.blocked() << ' '
              << gameplay_keyboard_mode(context.device,
                                         context.keyboard_movement_setting)
              << ' ' << sample.buttons << ' ';
    print_float(sample.angle);
    std::cout << ' ';
    print_float(sample.distance);
    std::cout << ' ' << unsigned(sample.rotation_control) << ' ';
    print_float(sample.zoom);
    std::cout << ' ';
    print_float(std::atan2(atan_y, atan_x));
    std::cout << '\n';
  }
}
