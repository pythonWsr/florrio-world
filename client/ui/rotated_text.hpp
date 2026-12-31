#pragma once

#include "ui/checkbox.hpp"

namespace florr::client::ui {

struct RotatedTextView {
  std::uint32_t context{};
  float outline_ratio{};
  CheckboxColor fill{255, 255, 255};
  CheckboxColor stroke{};
  CheckboxPalette palette{};
  input::Affine parent{1, 0, 0, 1, 0, 0};
  input::Affine synchronized_transform{1, 0, 0, 1, 0, 0};
  input::Point center{};
  float rotation{};
};

// Centers outlined text, rotates about its measured center and preserves the
// caller's drawing state. Measurement remains owned by the supplied measurer.
void render_rotated_measured_text(
    render::CanvasCommands& commands, const CheckboxCanvasState& state,
    render::TextMeasurer& measurer, render::MeasuredText& text,
    const RotatedTextView& view) noexcept;

}  // namespace florr::client::ui
