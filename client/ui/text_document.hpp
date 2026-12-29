#pragma once

#include "render/text_measurement.hpp"
#include "ui/checkbox.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace florr::client::ui {

struct TextStyle {
  float font_size{16.0f};
  CheckboxColor fill{255, 255, 255};
  float outline_ratio{0.12f};
  CheckboxColor stroke{};
};

struct TextAtom {
  std::string_view text{};
  TextStyle style{};
};

struct TextExtent {
  float width{};
  float height{};

  bool operator==(const TextExtent&) const = default;
};

enum class TextHorizontalAlignment : std::uint8_t {
  start = 0,
  center = 1,
  end = 2,
};

enum class TextVerticalAlignment : std::uint8_t {
  top = 0,
  center = 1,
  font_center = 2,
  bottom = 3,
};

class TextDocumentMeasurementSurface {
 public:
  TextDocumentMeasurementSurface(
      render::CanvasCommands& commands, std::uint32_t context, float font_size,
      std::optional<input::Affine> pending_transform = {}) noexcept;

  render::FontBounds font_bounds(render::TextMeasurer& measurer,
                                  float font_size) noexcept;

 private:
  render::CanvasCommands& commands_;
  std::uint32_t context_;
  float font_size_;
  std::optional<input::Affine> pending_transform_;
};

class TextRun {
 public:
  explicit TextRun(TextAtom atom);

  std::string_view text() const noexcept { return measured_.text(); }
  const TextStyle& style() const noexcept { return style_; }
  float width(render::TextMeasurer& measurer) const noexcept;
  render::FontBounds font_bounds(
      render::TextMeasurer& measurer,
      TextDocumentMeasurementSurface* surface) const noexcept;
  void render(render::CanvasCommands& commands, render::TextMeasurer& measurer,
              const CheckboxCanvasState& state,
              const CheckboxMeasuredTextView& view) const noexcept;

 private:
  friend class TextLine;
  mutable render::MeasuredText measured_;
  mutable std::optional<render::FontBounds> bounds_;
  TextStyle style_;
};

class TextLine {
 public:
  TextLine() = default;
  explicit TextLine(std::span<const TextAtom> atoms);

  void append(TextAtom atom);
  std::span<const TextRun> runs() const noexcept { return runs_; }
  TextExtent measure(render::TextMeasurer& measurer) const noexcept;
  void invalidate_measurements() noexcept;

  float minimum_height() const noexcept { return minimum_height_; }
  void set_minimum_height(float value) noexcept;
  TextHorizontalAlignment horizontal_alignment() const noexcept {
    return horizontal_;
  }
  void set_horizontal_alignment(TextHorizontalAlignment value) noexcept {
    horizontal_ = value;
  }
  TextVerticalAlignment vertical_alignment() const noexcept {
    return vertical_;
  }
  void set_vertical_alignment(TextVerticalAlignment value) noexcept {
    vertical_ = value;
  }

 private:
  std::vector<TextRun> runs_;
  float minimum_height_{};
  TextHorizontalAlignment horizontal_{TextHorizontalAlignment::start};
  TextVerticalAlignment vertical_{TextVerticalAlignment::font_center};
  mutable std::optional<TextExtent> extent_;
  mutable std::optional<bool> cache_mode_;
};

class TextDocument {
 public:
  TextLine& append_line(std::span<const TextAtom> atoms = {});
  std::span<const TextLine> lines() const noexcept { return lines_; }
  TextLine& line(std::size_t index) noexcept;
  const TextLine& line(std::size_t index) const noexcept;
  TextExtent measure(render::TextMeasurer& measurer) const noexcept;
  void invalidate_measurements() noexcept;

 private:
  std::vector<TextLine> lines_;
};

// f625 constructs one literal line, including for an empty atom span. Markup
// parsing and explicit line breaks are separate operations in the original.
TextDocument make_single_line_text_document(std::span<const TextAtom> atoms);

struct TextDocumentView {
  std::uint32_t context{};
  input::Affine transform{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f};
  input::Point origin{};
  CheckboxPalette palette{};
  CheckboxCanvasState canvas_state{};
  TextDocumentMeasurementSurface* measurement_surface{};
};

// f612's text-only placement, using f401 for each outlined text run. The
// supplied affine is already composed; the parent Canvas state is preserved.
void render_text_document(render::CanvasCommands& commands,
                          render::TextMeasurer& measurer,
                          const TextDocument& document,
                          const TextDocumentView& view) noexcept;

}  // namespace florr::client::ui
