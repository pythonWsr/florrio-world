#include "ui/button.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace {

namespace input = florr::client::input;
namespace ui = florr::client::ui;
using florr::client::render::CanvasCommands;

void colors() {
  constexpr ui::ButtonColor color{100, 200, 255};
  constexpr ui::ButtonColor border{81, 162, 207};
  constexpr ui::ButtonColor dark{90, 180, 229};
  constexpr ui::ButtonColor light{115, 205, 255};
  assert((ui::button_colors(color, nullptr, {7}, false) ==
          ui::ButtonColors{border, color}));
  assert((ui::button_colors(color, nullptr, {7}, true) ==
          ui::ButtonColors{border, color}));

  ui::ButtonControl control;
  auto& pointer = control.target.pointer;
  pointer.generation = {7};
  pointer.hovered = true;
  assert(ui::button_colors(color, &control, {7}, false).face == color);
  control.interaction_registered = true;
  assert(ui::button_colors(color, &control, {7}, false).face == light);
  assert(ui::button_colors(color, &control, {8}, false).face == color);
  assert(ui::button_colors(color, &control, {8}, true).face == dark);

  pointer.hovered = false;
  pointer.primary_pressed = true;
  pointer.secondary_pressed = true;
  assert(ui::button_colors(color, &control, {7}, false).face == color);
  pointer.primary_down = true;
  assert(ui::button_colors(color, &control, {7}, false).face == dark);
  pointer.primary_down = false;
  pointer.primary_released = true;
  assert(ui::button_colors(color, &control, {7}, false).face == dark);
  pointer.primary_released = false;
  control.keyboard_activation_down = true;
  assert(ui::button_colors(color, &control, {7}, false).face == dark);
  control.keyboard_activation_down = false;
  pointer.active_touches = 2;
  assert(ui::button_colors(color, &control, {7}, false).face == dark);
  pointer.active_touches = 0;
  pointer.released_touches = 1;
  assert(ui::button_colors(color, &control, {7}, false).face == dark);
  pointer.released_touches = 0;
  assert(ui::button_colors(color, &control, {7}, false).face == color);

  for (unsigned channel = 0; channel < 256; ++channel) {
    const auto byte = static_cast<std::uint8_t>(channel);
    const ui::ButtonColor source{byte, byte, byte};
    const auto idle = ui::button_colors(source, nullptr, {7}, false);
    const double linear = std::sqrt(static_cast<double>(channel) / 255.0) *
                          0x1.cccccccp-1;
    assert(idle.border[0] == std::round((linear * linear) * 255.0));
    assert(idle.face == source);
    pointer.hovered = true;
    const auto hovered = ui::button_colors(source, &control, {7}, false);
    assert(hovered.border == idle.border);
    assert(hovered.face[0] == static_cast<unsigned>(
                                  static_cast<float>(channel) * 0.9f + 25.5f));
  }
}

void commands() {
  static CanvasCommands output;
  static CanvasCommands expected;
  output.reset();
  expected.reset();
  const ui::ButtonView view{
      .context = 9,
      .transform = {2.0f, 1.0f, 3.0f, 4.0f, 10.0f, 20.0f},
      .x = -30.0f,
      .y = -30.0f,
      .width = 60.0f,
      .height = 60.0f,
      .border_width = 4.0f,
      .radius = 4.0f,
      .color = {100, 200, 255},
      .interactive = true,
  };
  ui::render_button(output, view, nullptr, {2});
  expected.begin_path(9);
  expected.set_transform(9, view.transform);
  expected.rounded_rect(9, {-32.0f, -32.0f, 64.0f, 64.0f,
                            8.0f, 8.0f, 8.0f, 8.0f});
  expected.set_fill_color(9, 81, 162, 207);
  expected.fill(9);
  expected.begin_path(9);
  expected.rounded_rect(9, {-28.0f, -28.0f, 56.0f, 56.0f,
                            4.0f, 4.0f, 4.0f, 4.0f});
  expected.set_fill_color(9, 100, 200, 255);
  expected.fill(9);
  assert(output.command_size() == expected.command_size());
  assert(std::memcmp(output.command_data(), expected.command_data(),
                     output.command_size()) == 0);

  unsigned palette_calls = 0;
  auto modulated = view;
  modulated.palette = {
      &palette_calls,
      [](void* context, ui::ButtonColor color) noexcept {
        auto& calls = *static_cast<unsigned*>(context);
        if (calls++ == 0) assert((color == ui::ButtonColor{81, 162, 207}));
        else assert((color == ui::ButtonColor{100, 200, 255}));
        return ui::ButtonColor{1, 2, 3};
      },
  };
  output.clear();
  ui::render_button(output, modulated, nullptr, {2});
  assert(palette_calls == 2);
}

void registration() {
  static CanvasCommands output;
  output.reset();
  input::InputRegistry registry;
  ui::ButtonControl first;
  ui::ButtonControl second;
  first.target.id = {1};
  second.target.id = {2};
  ui::ButtonView view{
      .context = 9,
      .transform = {2.0f, 1.0f, 3.0f, 4.0f, 10.0f, 20.0f},
      .x = -30.0f,
      .y = -30.0f,
      .width = 60.0f,
      .height = 60.0f,
      .border_width = 4.0f,
      .radius = 4.0f,
      .color = {100, 200, 255},
      .interactive = true,
  };
  const auto region = ui::render_button(output, registry, &first, view);
  assert(region && first.interaction_registered);
  assert(input::contains(*region, {10.0f, 20.0f}));
  assert(!input::contains(*region, {1000.0f, 1000.0f}));
  assert(registry.registration_count() == 1);
  assert(ui::render_button(output, registry, &second, view));
  assert(registry.dispatch_frame({{10.0f, 20.0f}, true, true}));
  assert(registry.selected_target() == second.target.id);
  assert(second.target.pointer.primary_down);
  assert(!first.target.pointer.primary_down);
  assert((ui::button_colors(view.color, &second, registry.generation(), false)
              .face == ui::ButtonColor{90, 180, 229}));

  ui::register_button(registry, first, view);
  ui::register_button(registry, second, view);
  assert(registry.dispatch_frame({{10.0f, 20.0f}, false, false, true}));
  assert(second.target.pointer.primary_released);
  assert((ui::button_colors(view.color, &second, registry.generation(), false)
              .face == ui::ButtonColor{90, 180, 229}));

  ui::register_button(registry, second, view);
  assert(registry.dispatch_frame({{10.0f, 20.0f}}));
  assert((ui::button_colors(view.color, &second, registry.generation(), false)
              .face == ui::ButtonColor{115, 205, 255}));
  const auto count = registry.registration_count();
  view.interactive = false;
  assert(!ui::render_button(output, registry, &first, view));
  assert(!ui::render_button(output, registry, nullptr, view));
  assert(registry.registration_count() == count);
  assert(first.interaction_registered);
}

}  // namespace

int main() {
  colors();
  commands();
  registration();
}
