#include "ui/settings_credits_links.hpp"

namespace florr::client::ui {
namespace {

std::size_t link_index(SettingsCreditsLink kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  if (index >= 2) __builtin_trap();
  return index;
}

input::Affine translated(input::Affine matrix, float x, float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          left + a * x + y * c, top + b * x + y * d};
}

input::Affine centered_label(input::Affine matrix, float width,
                             float text_width) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  const float x = width * 0.5f - text_width * 0.5f;
  const float y = 30.0f * 0.5f +
                  static_cast<float>(static_cast<double>(16.0f) * -1.4) * 0.5f;
  return {zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
          zero_x + (a * 0.0f + c), zero_y + (b * 0.0f + d),
          left + (a * x + c * y), top + (b * x + d * y)};
}

bool visible(CheckboxClip clip, input::Point origin,
             CheckboxExtent extent) noexcept {
  return !(clip.left > origin.x + extent.width ||
           clip.left + clip.width < origin.x ||
           clip.top > origin.y + extent.height ||
           clip.top + clip.height < origin.y);
}

CheckboxExtent clipped_extent(const SettingsCreditsCell& cell) noexcept {
  return {cell.size.minimum.width < cell.constraints.minimum.width
              ? cell.size.minimum.width
              : cell.constraints.minimum.width,
          cell.size.minimum.height < cell.constraints.minimum.height
              ? cell.size.minimum.height
              : cell.constraints.minimum.height};
}

ButtonColor modulate_button(void* context, ButtonColor color) noexcept {
  return static_cast<const CheckboxPalette*>(context)->apply(color);
}

}  // namespace

SettingsCreditsLinksOwner::SettingsCreditsLinksOwner()
    : labels_{render::MeasuredText{"", 16.0f},
              render::MeasuredText{"", 16.0f}} {}

void SettingsCreditsLinksOwner::set_label(SettingsCreditsLink kind,
                                         std::string_view text) {
  labels_[link_index(kind)].set_text(text);
}

void SettingsCreditsLinksOwner::invalidate_measurements() noexcept {
  for (auto& label : labels_) label.invalidate();
}

ButtonControl& SettingsCreditsLinksOwner::control(
    SettingsCreditsLink kind) noexcept {
  return controls_[link_index(kind)];
}

const ButtonControl& SettingsCreditsLinksOwner::control(
    SettingsCreditsLink kind) const noexcept {
  return controls_[link_index(kind)];
}

void SettingsCreditsLinksOwner::render(
    render::CanvasCommands& commands, input::InputRegistry& registry,
    render::TextMeasurer& measurer, const SettingsCreditsLinksMetrics& metrics,
    const SettingsCreditsLinksView& view, SettingsCreditsLinkActions actions) {
  if (!visible(view.clip, view.clip_origin, view.allocated)) return;
  auto transform = translated(view.transform, 5.0f, 5.0f);
  const input::Point inset{view.clip_origin.x + 5.0f,
                           view.clip_origin.y + 5.0f};
  auto palette = view.palette;
  for (const auto& cell : metrics.content.content()) {
    const input::Point origin{cell.origin.x + inset.x, inset.y + cell.origin.y};
    if (!visible(view.clip, origin, clipped_extent(cell))) continue;
    transform = translated(transform, cell.origin.x, cell.origin.y);
    if (cell.kind == SettingsCreditsCellKind::link) {
      const auto kind = static_cast<SettingsCreditsLink>(cell.index);
      auto& button = control(kind);
      if (view.interactive &&
          button.target.pointer.generation == registry.generation() &&
          (button.target.pointer.primary_released ||
           button.released_touch_count() != 0) &&
          actions.open)
        actions.open(actions.context, kind);

      button.target.clip = view.input_clip;
      render_button(
          commands, registry, &button,
          {.context = view.context,
           .transform = transform,
           .width = 290.0f,
           .height = 30.0f,
           .border_width = 4.0f,
           .radius = 4.0f,
           .color = {170, 170, 170},
           .palette = {&palette, modulate_button},
           .interactive = view.interactive});

      auto& label = labels_[link_index(kind)];
      const float width = measurer.width(label);
      const auto extent = measure_checkbox_text({width, 16.0f, 0.12f});
      render_measured_checkbox_text(
          commands, view.canvas_state, measurer, label,
          {.context = view.context,
           .outline_ratio = 0.12f,
           .palette = view.palette,
           .pending_transform = centered_label(transform, 290.0f, extent.width)});
    }
    transform = translated(transform, -cell.origin.x, -cell.origin.y);
  }
}

void SettingsCreditsLinksOwner::release(input::InputRegistry& registry) noexcept {
  for (auto& button : controls_) {
    registry.forget_target(button.target);
    button.interaction_registered = false;
  }
}

}  // namespace florr::client::ui
