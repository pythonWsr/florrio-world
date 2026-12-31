#include "ui/petal_card_layer_owner.hpp"

#include "ui/rarity_palette.hpp"

namespace florr::client::ui {
namespace {

void place_live_petal(PetalCardBackgroundPaint& paint, bool show_title) noexcept {
  if (!show_title) return;
  const auto [a, b, c, d, x, y] = paint.local;
  const float zero_x = x * 0.0f, zero_y = y * 0.0f;
  paint.local = {
      zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
      zero_x + (a * 0.0f + c), zero_y + (b * 0.0f + d),
      x + (a * 0.0f + c * -5.0f),
      y + (b * 0.0f + d * -5.0f)};
  paint.affine_dirty = true;
}

CheckboxCanvasState canvas_state(const PetalCardBackgroundPaint& paint) noexcept {
  return {paint.round_join_cached, paint.round_cap_cached};
}

}  // namespace

PetalCardLayerDrawing render_petal_card_layers(
    render::CanvasCommands& commands, PetalCard& card,
    PetalCardBackgroundRenderer& backgrounds,
    PetalCardBackgroundPaint& background_paint,
    PetalCardLayerDependencies dependencies, bool direct_background,
    bool renderer_mode, double delta_ms,
    const core::TranslationContext& context) {
  const auto rarity = rarity_color(card.descriptor.rarity);
  if (background_paint.compose || !rarity) return {.supported = false};
  PetalCardLayerDrawing result;
  const auto frame = begin_petal_card_frame(commands, background_paint, card.side);

  const auto background = backgrounds.draw(
      commands, background_paint, card.descriptor, card.show_background,
      direct_background, renderer_mode);
  result.background_visible = background.drawable;
  result.transformed = background.drawable;

  place_live_petal(background_paint, card.show_title);
  if (card.descriptor.type && dependencies.live_petal.draw) {
    result.live_petal_visible = dependencies.live_petal.draw(
        dependencies.live_petal.user, commands, card, background_paint, delta_ms);
    result.transformed |= result.live_petal_visible;
  }

  // A live renderer may use a temporary transform, so restore the centered
  // semantic frame before title/badge/quantity/tooltip.
  background_paint.local = frame.centered;
  background_paint.affine_dirty = true;
  const auto overlay_parent = petal_card_canvas_transform(background_paint);

  if (dependencies.catalog && dependencies.measurer && dependencies.title_paint) {
    auto& paint = *dependencies.title_paint;
    paint.canvas = background_paint.canvas;
    paint.synchronized_transform = background_paint.synchronized_transform;
    paint.text_state = canvas_state(background_paint);
    paint.palette.transform = background_paint.color_transform;
    const auto title = render_petal_card_title(
        commands, card.title.text, card.title_dirty, *dependencies.catalog,
        *dependencies.measurer,
        {.type = card.descriptor.type, .rarity = card.descriptor.rarity,
         .show_title = card.show_title, .side = card.side,
         .outline_ratio = card.title.outline_ratio, .parent = overlay_parent},
        paint, context);
    result.title_visible = title.placement.has_value();
    result.title_cache_invalidated = title.draw_cache_invalidated;
    if (title.draw_cache_invalidated) card.title.draw_cached = false;
  }

  if (dependencies.badge_formatter && dependencies.measurer &&
      dependencies.badge_paint) {
    const auto badge_rarity = rarity_color(card.descriptor.rarity);
    if (!badge_rarity) {
      result.supported = false;
      restore_petal_card_frame(background_paint, frame);
      return result;
    }
    auto& paint = *dependencies.badge_paint;
    paint.canvas = background_paint.canvas;
    paint.parent = overlay_parent;
    paint.synchronized_transform = background_paint.synchronized_transform;
    paint.state = canvas_state(background_paint);
    paint.palette.transform = background_paint.color_transform;
    const auto badge = render_petal_card_badge(
        commands, card.badge_label.text, card.badge_label.draw_cached,
        card.motion, *dependencies.badge_formatter, *dependencies.measurer,
        {.enabled = card.badge_enabled,
         .quantity = card.badge_quantity,
         .side = card.side, .outline_ratio = card.badge_label.outline_ratio,
         .rarity_color = *badge_rarity},
        paint, delta_ms, context);
    result.badge_visible = badge.visible;
    result.badge_cache_invalidated = badge.draw_cache_invalidated;
    if (badge.visible) {
      background_paint.synchronized_transform = paint.synchronized_transform;
      background_paint.round_cap_cached = paint.state.round_cap_cached;
      background_paint.stroke = paint.path_stroke;
      background_paint.line_width = paint.line_width;
    }
  } else {
    (void)card.motion.step_badge(card.badge_enabled, delta_ms);
  }

  if (dependencies.quantity_formatter && dependencies.measurer &&
      dependencies.quantity_paint) {
    auto& paint = *dependencies.quantity_paint;
    paint.text.context = background_paint.canvas;
    paint.text.parent = overlay_parent;
    paint.text.synchronized_transform = background_paint.synchronized_transform;
    paint.text.palette.transform = background_paint.color_transform;
    paint.state = canvas_state(background_paint);
    paint.alpha = background_paint.alpha;
    const auto quantity = render_petal_card_quantity(
        commands, card, *dependencies.quantity_formatter, *dependencies.measurer,
        paint, delta_ms, context);
    result.quantity_visible = quantity.visible;
    result.quantity_cache_invalidated = quantity.draw_cache_invalidated;
    if (quantity.visible) background_paint.alpha = paint.alpha;
  } else {
    (void)card.motion.step_quantity(
        card.quantity, card.secondary_quantity, delta_ms);
  }

  const bool tooltip_visible =
      card.motion.step_tooltip(card.tooltip_active, delta_ms);
  if (card.descriptor.type && tooltip_visible && dependencies.tooltip.draw) {
    result.tooltip_visible = dependencies.tooltip.draw(
        dependencies.tooltip.user, commands, card, background_paint, delta_ms);
  }

  restore_petal_card_frame(background_paint, frame);
  return result;
}

}  // namespace florr::client::ui
