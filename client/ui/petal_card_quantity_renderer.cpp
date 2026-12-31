#include "ui/petal_card_quantity_renderer.hpp"

#include "ui/petal_card_quantity.hpp"

#include <algorithm>

namespace florr::client::ui {
namespace {

double bounded_alpha(double value) noexcept {
  return value < 0.0 ? 0.0 : std::min(value, 1.0);
}

}  // namespace

PetalCardQuantityDrawing render_petal_card_quantity(
    render::CanvasCommands& commands, PetalCard& card,
    TooltipQuantityFormatter& formatter, render::TextMeasurer& measurer,
    PetalCardQuantityPaint& paint, double delta_ms,
    const core::TranslationContext& context) {
  auto quantity = card.quantity;
  auto secondary = card.secondary_quantity;
  if (!card.motion.step_quantity(quantity, secondary, delta_ms)) return {};

  const double saved_alpha = paint.alpha;
  if (card.motion.quantity_alpha != 1.0f) {
    paint.alpha = bounded_alpha(
        saved_alpha * static_cast<double>(card.motion.quantity_alpha));
    commands.set_global_alpha(paint.text.context, static_cast<float>(paint.alpha));
    quantity = card.quantity;
    secondary = card.secondary_quantity;
  }
  const float side = card.side;
  const bool invalidated = update_petal_card_quantity(
      card.quantity_label.text, formatter, quantity, secondary, context);
  if (invalidated) card.quantity_label.draw_cached = false;

  auto text = paint.text;
  const auto placement = petal_card_quantity_placement(side);
  text.outline_ratio = card.quantity_label.outline_ratio;
  text.center = {placement.x, placement.y};
  text.rotation = placement.rotation;
  render_rotated_measured_text(
      commands, paint.state, measurer, card.quantity_label.text, text);

  paint.alpha = bounded_alpha(saved_alpha);
  commands.set_global_alpha(paint.text.context, static_cast<float>(paint.alpha));
  return {.visible = true, .draw_cache_invalidated = invalidated};
}

}  // namespace florr::client::ui
