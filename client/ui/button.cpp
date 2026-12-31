#include "ui/button.hpp"

#include <cmath>

namespace florr::client::ui {
namespace {

std::uint8_t border_channel(std::uint8_t channel) noexcept {
  const double linear = std::sqrt(static_cast<double>(channel) / 255.0) *
                        0x1.cccccccp-1;
  return static_cast<std::uint8_t>(
      static_cast<std::uint32_t>(std::round((linear * linear) * 255.0)));
}

void fill_color(render::CanvasCommands& commands, std::uint32_t context,
                ButtonColor color) noexcept {
  commands.set_fill_color(context, color[0], color[1], color[2]);
}

}  // namespace

ButtonColors button_colors(ButtonColor color, const ButtonControl* control,
                           input::InputGeneration generation,
                           bool active) noexcept {
  ButtonColors result{{border_channel(color[0]), border_channel(color[1]),
                       border_channel(color[2])},
                      color};
  if (!control || (!active && !control->interaction_registered)) return result;

  const auto& pointer = control->target.pointer;
  const bool current = pointer.generation == generation;
  const bool down = current &&
                    (pointer.primary_down || control->keyboard_activation_down ||
                     pointer.primary_released ||
                     control->active_touch_count() != 0 ||
                     control->released_touch_count() != 0);
  if (!active && !down && (!current || !pointer.hovered)) return result;

  const float highlight = active || down ? 0.0f : 25.5f;
  for (auto& channel : result.face) {
    channel = static_cast<std::uint8_t>(static_cast<std::uint32_t>(
        static_cast<float>(channel) * 0x1.ccccccp-1f + highlight));
  }
  return result;
}

void register_button(input::InputRegistry& registry, ButtonControl& control,
                     const ButtonView& view) {
  control.interaction_registered = true;
  control.target.cursor = input::CursorStyle::pointer;
  registry.register_target(
      control.target, input::rectangle(view.transform, view.x, view.y,
                                       view.width, view.height));
}

void render_button(render::CanvasCommands& commands, const ButtonView& view,
                   const ButtonControl* control,
                   input::InputGeneration generation) noexcept {
  const auto colors = button_colors(view.color, control, generation, view.active);
  const float half_border = view.border_width * 0.5f;
  const float outer_radius = view.border_width + view.radius;

  commands.begin_path(view.context);
  commands.set_transform(view.context, view.transform);
  commands.rounded_rect(
      view.context,
      {view.x - half_border, view.y - half_border,
       view.border_width + view.width, view.border_width + view.height,
       outer_radius, outer_radius, outer_radius, outer_radius});
  fill_color(commands, view.context, view.palette.apply(colors.border));
  commands.fill(view.context);

  commands.begin_path(view.context);
  commands.rounded_rect(
      view.context,
      {half_border + view.x, half_border + view.y,
       view.width - view.border_width, view.height - view.border_width,
       view.radius, view.radius, view.radius, view.radius});
  fill_color(commands, view.context, view.palette.apply(colors.face));
  commands.fill(view.context);
}

std::optional<input::Rectangle> render_button(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    ButtonControl* control, const ButtonView& view) {
  std::optional<input::Rectangle> region;
  if (control && view.interactive) {
    register_button(registry, *control, view);
    region = control->target.region;
  }
  render_button(commands, view, control, registry.generation());
  return region;
}

}  // namespace florr::client::ui
