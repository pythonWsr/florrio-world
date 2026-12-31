#include "ui/petal_card_badge_renderer.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

namespace florr::client::ui {
namespace {

bool same_transform(const input::Affine& left,
                    const input::Affine& right) noexcept {
  return std::bit_cast<std::array<std::uint32_t, 6>>(left) ==
      std::bit_cast<std::array<std::uint32_t, 6>>(right);
}

struct AffineRow {
  float x;
  float y;
  float origin;
};

AffineRow badge_row(AffineRow row, float card_scale, float scale) noexcept {
  // These successive scale/translation compositions retain the original
  // grouping, including zero products for nonfinite affine inputs.
  const float zero_x = row.x * 0.0f;
  const float zero_y = row.y * 0.0f;
  const float origin = row.origin + (zero_x + zero_y);
  const float origin_zero = row.origin * 0.0f;
  const float scaled_x = origin_zero + (row.x * card_scale + zero_y);
  const float scaled_y = origin_zero + (zero_x + card_scale * row.y);
  const float translated_x = origin * 0.0f + (scaled_x + scaled_y * 0.0f);
  const float translated_y = origin * 0.0f + (scaled_x * 0.0f + scaled_y);
  const float translated_origin =
      origin + (scaled_x * 0.0f + scaled_y * -0x1.00aaaap+5f);
  const float translated_zero = translated_origin * 0.0f;
  return {
      translated_zero + (translated_x * scale + translated_y * 0.0f),
      translated_zero + (translated_x * 0.0f + translated_y * scale),
      translated_origin + (translated_x * 0.0f + translated_y * 0.0f)};
}

input::Affine badge_transform(const input::Affine& parent, float side,
                              float scale) noexcept {
  const float card_scale = side / 70.0f;
  const auto horizontal = badge_row(
      {parent[0], parent[2], parent[4]}, card_scale, scale);
  const auto vertical = badge_row(
      {parent[1], parent[3], parent[5]}, card_scale, scale);
  return {horizontal.x, vertical.x, horizontal.y, vertical.y,
          horizontal.origin, vertical.origin};
}

input::Affine text_transform(const input::Affine& parent,
                             input::Point origin) noexcept {
  const auto [a, b, c, d, left, top] = parent;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {
      zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
      zero_x + (a * 0.0f + c), zero_y + (b * 0.0f + d),
      left + (a * origin.x + c * origin.y),
      top + (b * origin.x + d * origin.y)};
}

CheckboxColor badge_color(CheckboxColor source) noexcept {
  for (auto& channel : source) {
    const double attenuated =
        std::sqrt(static_cast<double>(channel) / 255.0) * 0x1.cccccccp-1;
    const double rounded = std::round(attenuated * attenuated * 255.0);
    channel = rounded >= 0.0 && rounded < 0x1p32
        ? static_cast<std::uint8_t>(static_cast<std::uint32_t>(rounded)) : 0;
  }
  return source;
}

}  // namespace

PetalCardBadgeDrawing render_petal_card_badge(
    render::CanvasCommands& commands, render::MeasuredText& text,
    bool& draw_cached, PetalCardMotion& motion,
    GroupedQuantityFormatter& formatter, render::TextMeasurer& measurer,
    const PetalCardBadgeFrame& frame, PetalCardBadgePaint& paint,
    double delta_ms, const core::TranslationContext& context) {
  if (!motion.step_badge(frame.enabled, delta_ms)) return {};

  const auto transform = badge_transform(paint.parent, frame.side, motion.badge_scale);
  const auto prepared = prepare_petal_card_badge(
      text, formatter, measurer, frame.enabled, frame.quantity,
      frame.outline_ratio, context);
  if (prepared.draw_cache_invalidated) draw_cached = false;

  paint.path_stroke = paint.palette.apply(badge_color(frame.rarity_color));
  commands.set_stroke_color(
      paint.canvas, paint.path_stroke[0], paint.path_stroke[1], paint.path_stroke[2]);
  paint.line_width = 16.0f;
  commands.set_line_width(paint.canvas, paint.line_width);
  if (!paint.state.round_cap_cached) {
    paint.state.round_cap_cached = true;
    commands.set_line_cap(paint.canvas, render::LineCap::round);
  }
  commands.begin_path(paint.canvas);
  if (!same_transform(transform, paint.synchronized_transform))
    commands.set_transform(paint.canvas, transform);
  paint.synchronized_transform = transform;
  const float half_width = prepared.width * 0.5f;
  commands.move_to(paint.canvas, 4.0f - half_width, 0.0f);
  commands.line_to(paint.canvas, half_width + -4.0f, 0.0f);
  commands.stroke(paint.canvas);

  const float width = measurer.width(text);
  const float padded =
      width + render::text_outline_padding(text.font_size(), frame.outline_ratio);
  const float font_line =
      static_cast<float>(static_cast<double>(text.font_size()) * -1.4);
  const input::Point origin{
      static_cast<float>(0.0 - static_cast<double>(padded) * 0.5),
      static_cast<float>(static_cast<double>(font_line) * 0.5 + 0.0)};
  const auto placed = text_transform(transform, origin);
  std::optional<input::Affine> pending;
  if (!same_transform(placed, paint.synchronized_transform)) pending = placed;
  render_measured_checkbox_text(
      commands, paint.state, measurer, text,
      {.context = paint.canvas, .outline_ratio = frame.outline_ratio,
       .fill = paint.fill, .stroke = paint.stroke, .palette = paint.palette,
       .pending_transform = pending});
  paint.affine_dirty = true;
  return {.visible = true,
          .draw_cache_invalidated = prepared.draw_cache_invalidated};
}

}  // namespace florr::client::ui
