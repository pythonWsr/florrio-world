#include "ui/settings_dropdown.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

using namespace florr::client;

namespace {

struct Metrics {
  double factor{};
  render::CanvasCommands* commands{};
};

double text_width(void* context, std::string_view text, float font) noexcept {
  auto& metrics = *static_cast<Metrics*>(context);
  metrics.commands->set_font_size(1, font);
  std::size_t count{};
  for (const auto byte : text)
    if ((static_cast<unsigned char>(byte) & 0xc0) != 0x80) ++count;
  return static_cast<double>(count) * font * metrics.factor;
}

bool read(float& value) {
  std::uint32_t bits{};
  if (!(std::cin >> bits)) return false;
  value = std::bit_cast<float>(bits);
  return true;
}

bool read(double& value) {
  std::uint64_t bits{};
  if (!(std::cin >> bits)) return false;
  value = std::bit_cast<double>(bits);
  return true;
}

bool read(input::Point& value) { return read(value.x) && read(value.y); }

bool read(bool& value) {
  unsigned bit{};
  if (!(std::cin >> bit)) return false;
  value = bit != 0;
  return true;
}

ui::SettingsScrollPointerId pointer_id(std::int64_t value) {
  return {value == -1 ? ui::SettingsScrollPointerId::Kind::mouse
                     : ui::SettingsScrollPointerId::Kind::touch,
          value == -1 ? 0 : value};
}

double clock_now(void* context) noexcept {
  return *static_cast<const double*>(context);
}

bool carried_clip(void* context, input::Point point) noexcept {
  return input::contains(*static_cast<const input::Rectangle*>(context), point);
}

void write_commands(const render::CanvasCommands& commands) {
  constexpr std::string_view digits{"0123456789abcdef"};
  std::cout << '"';
  for (const auto byte : commands.command_bytes()) {
    const auto value = std::to_integer<unsigned>(byte);
    std::cout << digits[value >> 4] << digits[value & 15];
  }
  std::cout << '"';
}

void write_floats(std::span<const float> values) {
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index) std::cout << ',';
    std::cout << std::bit_cast<std::uint32_t>(values[index]);
  }
}

int observe(ui::SettingsDropdownOwner& owner,
            render::CanvasCommands& commands) {
  ui::SettingsDropdownState state;
  ui::SettingsDropdownSizing sizing;
  ui::SettingsDropdownPopupView view;
  ui::SettingsDropdownPopupRuntime runtime;
  ui::SettingsDropdownPaintContext context{.canvas = 77};
  unsigned focus{}, device{};
  double now{};
  if (!(std::cin >> state.selected >> state.hover) ||
      !read(state.hover_initialized) || !(std::cin >> focus) ||
      !read(view.up) || !read(view.down) || !read(sizing.height) ||
      !read(sizing.fill_width) || !read(sizing.fit_options) ||
      !read(view.anchor.origin) || !read(view.anchor.scale) ||
      !read(view.anchor.allocated_width)) return 2;
  for (auto& value : context.transform)
    if (!read(value)) return 2;
  for (auto& channel : view.style.fill) {
    unsigned value{};
    if (!(std::cin >> value) || value > 255) return 2;
    channel = static_cast<std::uint8_t>(value);
  }
  if (!read(view.scroll.elapsed_ms) || !read(now) ||
      !(std::cin >> view.scrollbars.surface_pixels.width >>
        view.scrollbars.surface_pixels.height) ||
      !read(view.scrollbars.render_scale) || !(std::cin >> device) ||
      !read(view.scrollbars.desktop_pointer_available) ||
      !read(context.alpha) || !read(context.text_state.round_join_cached) ||
      !read(context.text_state.round_cap_cached) ||
      !read(runtime.motion.displayed) || !read(runtime.motion.target) ||
      !read(runtime.motion.velocity) || !read(runtime.motion.scale) ||
      !read(runtime.motion.maximum_scale) || !read(runtime.motion.target_scale) ||
      !read(runtime.motion.last_activity) ||
      !read(runtime.motion.activity_pending) ||
      !read(runtime.scrollbars.horizontal.opacity) ||
      !read(runtime.scrollbars.vertical.opacity) ||
      !read(view.scroll.touch_physics) || !read(view.scroll.current_input) ||
      !read(view.scroll.direct_pointer_interaction) ||
      !read(view.scroll.wheel_target) || !read(view.scroll.wheel_delta)) return 2;
  bool movement{}, held{}, activate_mouse{}, has_clip{};
  input::Point delta{};
  if (!read(movement) || !read(delta) ||
      !read(view.scroll.horizontal_scrollbar_dragged) ||
      !read(view.scroll.vertical_scrollbar_dragged) ||
      !read(view.input.mouse) || !read(held) || !read(activate_mouse)) return 2;
  unsigned touch_count{};
  if (!(std::cin >> touch_count) || touch_count > 16) return 2;
  std::vector<ui::SettingsScrollPointer> pointers;
  std::vector<std::int64_t> active_touches;
  for (unsigned index = 0; index < touch_count; ++index) {
    std::int64_t id{};
    input::Point point{};
    bool active{};
    if (!(std::cin >> id) || !read(point) || !read(active)) return 2;
    pointers.push_back({pointer_id(id), point});
    if (active) active_touches.push_back(id);
  }
  unsigned activated_count{};
  if (!(std::cin >> activated_count) || activated_count > 16) return 2;
  std::vector<ui::SettingsScrollPointerId> activated;
  if (activate_mouse && view.scroll.current_input)
    activated.push_back(pointer_id(-1));
  for (unsigned index = 0; index < activated_count; ++index) {
    std::int64_t id{};
    if (!(std::cin >> id)) return 2;
    for (const auto current : active_touches)
      if (current == id) {
        activated.push_back(pointer_id(id));
        break;
      }
  }
  std::array<float, 4> clip{};
  if (!read(has_clip)) return 2;
  for (auto& value : clip)
    if (!read(value)) return 2;
  auto clip_polygon = input::rectangle(
      {1, 0, 0, 1, 0, 0}, clip[0], clip[1], clip[2], clip[3]);
  if (has_clip) {
    view.input.clip_context = &clip_polygon;
    view.input.inside_carried_clip = carried_clip;
  }
  view.focus = static_cast<ui::SettingsDropdownFocus>(focus);
  view.input.mouse_held = held;
  view.input.activated = activated;
  view.input.pointers = pointers;
  if (movement) view.scroll.pointer_movement = delta;
  view.scroll.clock = {&now, clock_now};
  view.scrollbars.clock = view.scroll.clock;
  const bool touch_device = view.scroll.touch_physics || device != 0;
  view.scroll.touch_physics =
      touch_device ||
      (!view.scrollbars.desktop_pointer_available && !pointers.empty());
  view.scrollbars.device = static_cast<ui::UiDevice>(
      touch_device ? (device == 2 ? 2 : 1) : 0);
  view.scrollbars.desktop_pointer_available = !view.scroll.touch_physics;
  view.scrollbars.elapsed_ms = view.scroll.elapsed_ms;
  if (held) pointers.push_back({pointer_id(-1), view.input.mouse});
  view.input.pointers = pointers;
  view.scrollbars.pointers = pointers;
  if (view.scroll.horizontal_scrollbar_dragged) {
    runtime.scrollbars.horizontal.captured = pointer_id(-1);
    runtime.scrollbars.horizontal.previous_pointer = view.input.mouse;
  }
  if (view.scroll.vertical_scrollbar_dragged) {
    runtime.scrollbars.vertical.captured = pointer_id(-1);
    runtime.scrollbars.vertical.previous_pointer = view.input.mouse;
  }
  owner.set_sizing(sizing);
  owner.restore_state(state);
  commands.clear();
  const auto result = owner.render_popup(commands, context, runtime, view);
  state = owner.state();
  std::cout << "{\"commandsHex\":";
  write_commands(commands);
  std::cout << ",\"after\":{\"selected\":" << state.selected
            << ",\"hover\":" << state.hover
            << ",\"hoverInitialized\":" << (state.hover_initialized ? "true" : "false")
            << ",\"focus\":" << static_cast<unsigned>(result.focus)
            << "},\"layoutBits\":";
  if (result.geometry) {
    const auto& geometry = *result.geometry;
    const std::array values{
        geometry.origin.x, geometry.origin.y, geometry.viewport.width,
        geometry.viewport.height, geometry.content.width, geometry.content.height,
        runtime.motion.displayed.x, runtime.motion.displayed.y,
        runtime.motion.maximum_offset.x, runtime.motion.maximum_offset.y,
        runtime.motion.scale, runtime.motion.maximum_scale};
    std::cout << '[';
    write_floats(values);
    std::cout << ']';
  } else {
    std::cout << "null";
  }
  const auto& motion = runtime.motion;
  const std::array values{
      motion.displayed.x, motion.displayed.y, motion.target.x, motion.target.y,
      motion.velocity.x, motion.velocity.y, motion.maximum_offset.x,
      motion.maximum_offset.y, motion.scale, motion.maximum_scale,
      motion.target_scale};
  std::cout << ",\"motionBits\":[";
  write_floats(values);
  std::cout << ",\"" << std::bit_cast<std::uint64_t>(motion.last_activity)
            << "\"," << static_cast<unsigned>(motion.activity_pending)
            << "],\"scrollbarBits\":[";
  const std::array opacities{runtime.scrollbars.horizontal.opacity,
                            runtime.scrollbars.vertical.opacity};
  write_floats(opacities);
  std::cout << "],\"contextBits\":[";
  write_floats(context.transform);
  std::cout << "]}\n";
  return 0;
}

}  // namespace

int main() {
  static render::CanvasCommands commands;
  Metrics metrics{.commands = &commands};
  if (!(std::cin >> metrics.factor)) return 2;
  render::TextMeasurer measurer({&metrics, text_width, nullptr, nullptr, false, true});
  const ui::SettingsDropdownLabels labels{
      "Title", "Automatic", {"Low", "Medium", "High"}};
  ui::SettingsDropdownOwner realm(measurer, ui::SettingsDropdown::realm, labels, 0);
  ui::SettingsDropdownOwner quality(measurer, ui::SettingsDropdown::quality, labels, 2);
  ui::SettingsDropdownOwner language(measurer, ui::SettingsDropdown::language, labels, 0);
  unsigned kind{};
  while (std::cin >> kind) {
    auto& owner = kind == 0 ? realm : kind == 1 ? quality : language;
    if (const auto result = observe(owner, commands)) return result;
  }
}
