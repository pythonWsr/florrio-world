#pragma once

#include "render/text_measurement.hpp"
#include "ui/text_document.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace florr::client::ui {

class WrappedTextLine {
 public:
  WrappedTextLine(std::string_view text, float font_size);

  std::string_view text() const noexcept { return measured_.text(); }
  float font_size() const noexcept { return measured_.font_size(); }
  TextExtent measure(render::TextMeasurer& measurer) const noexcept;
  void render(render::CanvasCommands& commands, render::TextMeasurer& measurer,
              const CheckboxCanvasState& state,
              const CheckboxMeasuredTextView& view) const noexcept;

 private:
  friend class WrappedText;
  mutable render::MeasuredText measured_;
};

class WrappedText {
 public:
  explicit WrappedText(std::string_view text = {}, float font_size = 16.0f);

  void set_text(std::string_view text);
  void set_font_size(float font_size) noexcept;
  std::string_view text() const noexcept { return text_; }
  float font_size() const noexcept { return font_size_; }
  std::span<const WrappedTextLine> lines() const noexcept { return lines_; }

  // Width decisions use the host's double result, before text-cache narrowing.
  // Returns false when the previous width is within the original tolerance.
  bool layout(float width, const render::TextMeasurementHost& host);
  TextExtent measure(render::TextMeasurer& measurer) const noexcept;
  void invalidate_measurements() noexcept;

 private:
  void append_line(std::size_t& index, std::string_view text);
  void wrap_segment(std::size_t& index, std::string_view segment, float width,
                    const render::TextMeasurementHost& host);

  std::string text_;
  float font_size_;
  std::optional<float> width_;
  std::vector<WrappedTextLine> lines_;
};

struct WrappedTextView {
  std::uint32_t context{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  CheckboxClip clip{};
  input::Point clip_origin{};
  TextExtent allocated{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
};

// The affine is already placed at the text cell. clip_origin is in the
// parent's clipping space and is not another drawing translation.
void render_wrapped_text(render::CanvasCommands& commands,
                         render::TextMeasurer& measurer, WrappedText& text,
                         float width, const render::TextMeasurementHost& host,
                         const WrappedTextView& view);

}  // namespace florr::client::ui
