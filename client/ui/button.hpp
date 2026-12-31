#pragma once

#include "input/registry.hpp"
#include "render/canvas_commands.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace florr::client::ui {

using ButtonColor = std::array<std::uint8_t, 3>;

struct ButtonPalette {
  void* context{};
  ButtonColor (*modulate)(void*, ButtonColor) noexcept{};

  ButtonColor apply(ButtonColor color) const noexcept {
    return modulate ? modulate(context, color) : color;
  }
};

struct ButtonControl {
  input::PointerTarget target{};
  bool keyboard_activation_down{};
  bool interaction_registered{};

  [[nodiscard]] std::uint32_t active_touch_count() const noexcept {
    return target.pointer.active_touches;
  }

  [[nodiscard]] std::uint32_t released_touch_count() const noexcept {
    return target.pointer.released_touches;
  }
};

struct ButtonColors {
  ButtonColor border{};
  ButtonColor face{};

  bool operator==(const ButtonColors&) const = default;
};

struct ButtonView {
  std::uint32_t context{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  float x{};
  float y{};
  float width{};
  float height{};
  float border_width{};
  float radius{};
  ButtonColor color{};
  ButtonPalette palette{};
  bool interactive{};
  bool active{};
};

ButtonColors button_colors(ButtonColor color, const ButtonControl* control,
                           input::InputGeneration generation,
                           bool active) noexcept;

void register_button(input::InputRegistry& registry, ButtonControl& control,
                     const ButtonView& view);

// Draw the border from the original color and the face from the feedback
// color. The caller owns renderer opacity, focus and non-mouse event routing.
void render_button(render::CanvasCommands& commands, const ButtonView& view,
                   const ButtonControl* control,
                   input::InputGeneration generation) noexcept;

std::optional<input::Rectangle> render_button(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    ButtonControl* control, const ButtonView& view);

}  // namespace florr::client::ui
