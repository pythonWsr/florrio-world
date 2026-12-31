#include "ui/rotated_text.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace florr::client::ui {
namespace {

float outlined_width(float width, float font, float ratio) noexcept {
  const float stroke = font * ratio;
  const float doubled = stroke + stroke;
  const auto truncated = std::abs(doubled) < 0x1p31f
      ? static_cast<std::int32_t>(doubled)
      : std::numeric_limits<std::int32_t>::min();
  const auto wrapped = static_cast<std::uint32_t>(truncated) << 1;
  return width + static_cast<float>(std::bit_cast<std::int32_t>(wrapped));
}

input::Affine centered(const input::Affine& parent, input::Point origin) noexcept {
  const auto [a, b, c, d, left, top] = parent;
  const float zero_x = left * 0.0f, zero_y = top * 0.0f;
  return {
      zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
      zero_x + (c + a * 0.0f), zero_y + (d + b * 0.0f),
      left + (a * origin.x + c * origin.y),
      top + (b * origin.x + d * origin.y)};
}

struct AffineRow {
  float x;
  float y;
  float origin;
};

AffineRow rotated_about(AffineRow row, input::Point pivot,
                        float sine, float cosine, bool vertical) noexcept {
  const float zero = row.origin * 0.0f;
  const float x = zero + (row.x + row.y * 0.0f);
  const float y = zero + (row.x * 0.0f + row.y);
  const float pivot_origin = row.origin + (row.x * pivot.x + row.y * pivot.y);
  // Preserve the two original affine composition orders, including signed zero.
  const float origin = vertical ? pivot_origin + (x * 0.0f + y * 0.0f)
                               : (x * 0.0f + y * 0.0f) + pivot_origin;
  const float rotated_x = pivot_origin * 0.0f + (x * cosine + y * sine);
  const float rotated_y = pivot_origin * 0.0f + (y * cosine - x * sine);
  const float origin_zero = origin * 0.0f;
  return {origin_zero + (rotated_x + rotated_y * 0.0f),
          origin_zero + (rotated_x * 0.0f + rotated_y),
          origin + (rotated_x * -pivot.x - rotated_y * pivot.y)};
}

}  // namespace

void render_rotated_measured_text(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    render::TextMeasurer& measurer, render::MeasuredText& text,
    const RotatedTextView& view) noexcept {
  const float width = measurer.width(text);
  const float padded = outlined_width(width, text.font_size(), view.outline_ratio);
  const float font_line = static_cast<float>(
      static_cast<double>(text.font_size()) * -1.4);
  const input::Point origin{
      static_cast<float>(static_cast<double>(view.center.x) -
                         static_cast<double>(padded) * 0.5),
      static_cast<float>(static_cast<double>(view.center.y) +
                         static_cast<double>(font_line) * 0.5)};
  auto transform = centered(view.parent, origin);
  if (std::abs(view.rotation) > 0x1p-23f) {
    const float rotated_width = measurer.width(text);
    const input::Point pivot{
        outlined_width(rotated_width, text.font_size(), view.outline_ratio) * 0.5f,
        static_cast<float>(static_cast<double>(text.font_size()) * 1.4) * 0.5f};
    const double angle = view.rotation;
    const float sine = static_cast<float>(std::sin(angle));
    const float cosine = static_cast<float>(std::cos(angle));
    const auto horizontal = rotated_about(
        {transform[0], transform[2], transform[4]}, pivot, sine, cosine, false);
    const auto vertical = rotated_about(
        {transform[1], transform[3], transform[5]}, pivot, sine, cosine, true);
    transform = {horizontal.x, vertical.x, horizontal.y, vertical.y,
                 horizontal.origin, vertical.origin};
  }
  std::optional<input::Affine> pending;
  if (std::bit_cast<std::array<std::uint32_t, 6>>(transform) !=
      std::bit_cast<std::array<std::uint32_t, 6>>(view.synchronized_transform))
    pending = transform;
  render_measured_checkbox_text(
      commands, state, measurer, text,
      {.context = view.context, .outline_ratio = view.outline_ratio,
       .fill = view.fill, .stroke = view.stroke, .palette = view.palette,
       .pending_transform = pending});
}

}  // namespace florr::client::ui
