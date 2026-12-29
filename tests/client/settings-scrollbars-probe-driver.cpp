#include "ui/settings_scrollbars.hpp"

#include "render/canvas_commands.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <vector>

namespace ui = florr::client::ui;
namespace input = florr::client::input;
namespace render = florr::client::render;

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

struct Clock {
  double value{};
  unsigned reads{};
};

double now(void* context) noexcept {
  auto& clock = *static_cast<Clock*>(context);
  ++clock.reads;
  return clock.value;
}

ui::SettingsScrollPointerId pointer_id(std::int64_t value) {
  return value == -1
             ? ui::SettingsScrollPointerId{}
             : ui::SettingsScrollPointerId{
                   ui::SettingsScrollPointerId::Kind::touch, value};
}

std::optional<ui::SettingsScrollPointerId> read_id() {
  std::int64_t value{};
  std::cin >> value;
  return value == -2 ? std::nullopt
                    : std::optional(pointer_id(value));
}

void write(const ui::SettingsScrollbar& scrollbar) {
  std::cout << std::bit_cast<std::uint32_t>(scrollbar.opacity) << ' '
            << scrollbar.captured.has_value() << ' ';
  const auto id = scrollbar.captured.value_or(ui::SettingsScrollPointerId{});
  std::cout << (id.kind == ui::SettingsScrollPointerId::Kind::mouse
                    ? -1 : id.touch_id)
            << ' ' << std::bit_cast<std::uint32_t>(scrollbar.previous_pointer.x)
            << ' ' << std::bit_cast<std::uint32_t>(scrollbar.previous_pointer.y)
            << ' ';
}

void write(const ui::SettingsScrollbarThumb& thumb,
           const input::Affine& transform) {
  if (!thumb.visible || !thumb.interactive) {
    std::cout << "- ";
    return;
  }
  const auto bounds = thumb.bounds;
  const auto polygon = input::rectangle(
      transform, bounds.left, bounds.top, bounds.width, bounds.height);
  std::cout << std::hex << std::setfill('0');
  for (const auto point : polygon)
    for (const auto value : {point.x, point.y}) {
      const auto bits = std::bit_cast<std::array<std::uint8_t, 4>>(value);
      for (const auto byte : bits)
        std::cout << std::setw(2) << static_cast<unsigned>(byte);
    }
  std::cout << std::dec << ' ';
}

}  // namespace

int main() {
  int device{};
  auto commands = std::make_unique<render::CanvasCommands>();
  while (std::cin >> device) {
    bool desktop{};
    std::cin >> desktop;
    ui::SettingsScrollMotion motion{};
    ui::SettingsScrollbarFrame frame{};
    frame.device = static_cast<ui::UiDevice>(device);
    frame.desktop_pointer_available = desktop;
    frame.origin = {read_float(), read_float()};
    frame.viewport = {read_float(), read_float()};
    frame.content = {read_float(), read_float()};
    std::cin >> frame.surface_pixels.width >> frame.surface_pixels.height;
    frame.render_scale = read_float();
    frame.padding = read_float();
    motion.displayed = {read_float(), read_float()};
    motion.target = {read_float(), read_float()};
    motion.maximum_offset = {read_float(), read_float()};
    motion.scale = read_float();
    motion.last_activity = read_double();
    std::cin >> motion.activity_pending;
    frame.elapsed_ms = read_double();
    Clock clock{read_double()};
    frame.clock = {&clock, now};
    ui::SettingsScrollbars scrollbars{};
    for (auto* bar : {&scrollbars.horizontal, &scrollbars.vertical}) {
      bar->opacity = read_float();
      bar->captured = read_id();
      bar->previous_pointer = {read_float(), read_float()};
    }
    std::size_t pointer_count{};
    std::cin >> pointer_count;
    std::vector<ui::SettingsScrollPointer> pointers;
    for (std::size_t index = 0; index < pointer_count; ++index) {
      std::int64_t id{};
      std::cin >> id;
      pointers.push_back({pointer_id(id), {read_float(), read_float()}});
    }
    frame.pointers = pointers;
    frame.activated_horizontal = read_id();
    frame.activated_vertical = read_id();
    ui::SettingsScrollbarPaint paint{.surface = 77};
    for (auto& value : paint.transform) value = read_float();
    for (auto& value : paint.synchronized_transform) value = read_float();
    paint.alpha = read_double();
    std::cin >> paint.round_cap_cached;
    unsigned grayscale{}, red{}, green{}, blue{}, alpha{};
    std::cin >> grayscale >> red >> green >> blue >> alpha;
    paint.palette.transform.grayscale = grayscale != 0;
    paint.palette.transform.premultiplied_tint = {
        static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
        static_cast<std::uint8_t>(blue), static_cast<std::uint8_t>(alpha)};
    if (!std::cin) return 1;
    const auto layout = ui::advance_settings_scrollbars(scrollbars, motion, frame);
    commands->clear();
    ui::render_settings_scrollbars(*commands, layout, paint);
    write(scrollbars.horizontal);
    write(scrollbars.vertical);
    std::cout << std::bit_cast<std::uint32_t>(motion.target.x) << ' '
              << std::bit_cast<std::uint32_t>(motion.target.y) << ' ';
    write(layout.horizontal, paint.transform);
    write(layout.vertical, paint.transform);
    if (commands->command_bytes().empty()) std::cout << '-';
    else {
      std::cout << std::hex << std::setfill('0');
      for (const auto value : commands->command_bytes())
        std::cout << std::setw(2) << std::to_integer<unsigned>(value);
      std::cout << std::dec;
    }
    std::cout << '\n';
  }
}
