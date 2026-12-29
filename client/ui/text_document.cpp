#include "ui/text_document.hpp"

#include <limits>

namespace florr::client::ui {
namespace {

bool matching_style(const TextStyle& first, const TextStyle& second) noexcept {
  return first.font_size == second.font_size && first.fill == second.fill &&
         first.outline_ratio == second.outline_ratio &&
         (!(second.outline_ratio > 0.0f) || first.stroke == second.stroke);
}

float text_height(float font_size) noexcept {
  return static_cast<float>(static_cast<double>(font_size) * 1.4);
}

float outline_origin_offset(const TextStyle& style) noexcept {
  const float width = style.font_size * style.outline_ratio;
  const float doubled = width + width;
  const auto integer =
      doubled < 0x1p31f && doubled > -0x1p31f
          ? static_cast<std::int32_t>(doubled)
          : std::numeric_limits<std::int32_t>::min();
  return static_cast<float>(integer);
}

input::Affine translated(const input::Affine& matrix, float x,
                         float y) noexcept {
  const auto [a, b, c, d, left, top] = matrix;
  const float zero_x = left * 0.0f;
  const float zero_y = top * 0.0f;
  return {zero_x + (a + c * 0.0f), zero_y + (b + d * 0.0f),
          zero_x + (c + a * 0.0f), zero_y + (d + b * 0.0f),
          left + (a * x + y * c), top + (b * x + y * d)};
}

}  // namespace

TextDocumentMeasurementSurface::TextDocumentMeasurementSurface(
    render::CanvasCommands& commands, std::uint32_t context, float font_size,
    std::optional<input::Affine> pending_transform) noexcept
    : commands_(commands),
      context_(context),
      font_size_(font_size),
      pending_transform_(pending_transform) {}

render::FontBounds TextDocumentMeasurementSurface::font_bounds(
    render::TextMeasurer& measurer, float font_size) noexcept {
  if (pending_transform_) {
    commands_.set_transform(context_, *pending_transform_);
    pending_transform_.reset();
  }
  commands_.set_font_size(context_, font_size);
  const auto bounds = measurer.font_bounds(font_size);
  commands_.set_font_size(context_, font_size_);
  return bounds;
}

TextRun::TextRun(TextAtom atom)
    : measured_(atom.text, atom.style.font_size), style_(atom.style) {}

float TextRun::width(render::TextMeasurer& measurer) const noexcept {
  return measurer.width(measured_);
}

render::FontBounds TextRun::font_bounds(
    render::TextMeasurer& measurer,
    TextDocumentMeasurementSurface* surface) const noexcept {
  if (bounds_) return *bounds_;
  const auto bounds = surface ? surface->font_bounds(measurer, style_.font_size)
                              : measurer.font_bounds(style_.font_size);
  if (measurer.cache_measurements()) bounds_ = bounds;
  return bounds;
}

void TextRun::render(render::CanvasCommands& commands,
                     render::TextMeasurer& measurer,
                     const CheckboxCanvasState& state,
                     const CheckboxMeasuredTextView& view) const noexcept {
  render_measured_checkbox_text(commands, state, measurer, measured_, view);
}

TextLine::TextLine(std::span<const TextAtom> atoms) {
  for (const auto atom : atoms) append(atom);
}

void TextLine::append(TextAtom atom) {
  extent_.reset();
  if (!runs_.empty() && matching_style(runs_.back().style_, atom.style)) {
    runs_.back().measured_.append_text(atom.text);
    return;
  }
  runs_.emplace_back(atom);
}

TextExtent TextLine::measure(render::TextMeasurer& measurer) const noexcept {
  const auto mode = measurer.cache_measurements();
  if (!cache_mode_ || *cache_mode_ != mode) {
    cache_mode_ = mode;
    extent_.reset();
  }
  if (!extent_) {
    TextExtent extent{0.0f, minimum_height_};
    for (const auto& run : runs_) {
      extent.width = run.width(measurer) + extent.width;
      const auto height = text_height(run.style().font_size);
      if (height > extent.height) extent.height = height;
    }
    extent_ = extent;
  }
  return *extent_;
}

void TextLine::invalidate_measurements() noexcept {
  extent_.reset();
  for (auto& run : runs_) run.measured_.invalidate();
}

void TextLine::set_minimum_height(float value) noexcept {
  minimum_height_ = value;
  extent_.reset();
}

TextLine& TextDocument::append_line(std::span<const TextAtom> atoms) {
  return lines_.emplace_back(atoms);
}

TextLine& TextDocument::line(std::size_t index) noexcept {
  if (index >= lines_.size()) __builtin_trap();
  return lines_[index];
}

const TextLine& TextDocument::line(std::size_t index) const noexcept {
  if (index >= lines_.size()) __builtin_trap();
  return lines_[index];
}

TextExtent TextDocument::measure(render::TextMeasurer& measurer) const noexcept {
  TextExtent extent{};
  for (const auto& line : lines_) {
    const auto measured = line.measure(measurer);
    if (extent.width < measured.width) extent.width = measured.width;
    extent.height = measured.height + extent.height;
  }
  return extent;
}

void TextDocument::invalidate_measurements() noexcept {
  for (auto& line : lines_) line.invalidate_measurements();
}

TextDocument make_single_line_text_document(std::span<const TextAtom> atoms) {
  TextDocument result;
  result.append_line(atoms);
  return result;
}

void render_text_document(render::CanvasCommands& commands,
                          render::TextMeasurer& measurer,
                          const TextDocument& document,
                          const TextDocumentView& view) noexcept {
  const auto maximum_width = document.measure(measurer).width;
  float line_y = view.origin.y;
  for (const auto& line : document.lines()) {
    const auto extent = line.measure(measurer);
    float run_x = view.origin.x;
    switch (line.horizontal_alignment()) {
      case TextHorizontalAlignment::center:
        run_x = (maximum_width - extent.width) * 0.5f + view.origin.x;
        break;
      case TextHorizontalAlignment::end:
        run_x = maximum_width - extent.width + view.origin.x;
        break;
      default: break;
    }

    float maximum_font_center = 0.0f;
    if (line.vertical_alignment() == TextVerticalAlignment::font_center) {
      for (const auto& run : line.runs()) {
        const auto bounds = run.font_bounds(measurer, view.measurement_surface);
        const float center = (bounds.bottom + bounds.top) * -0.5f + 0.0f;
        if (center > maximum_font_center) maximum_font_center = center;
      }
    }
    for (const auto& run : line.runs()) {
      const auto& style = run.style();
      float run_y = line_y;
      if (line.runs().size() >= 2) {
        const auto negative_height =
            static_cast<float>(static_cast<double>(style.font_size) * -1.4);
        switch (line.vertical_alignment()) {
          case TextVerticalAlignment::center:
            run_y += (extent.height + negative_height) * 0.5f;
            break;
          case TextVerticalAlignment::font_center: {
            const auto bounds =
                run.font_bounds(measurer, view.measurement_surface);
            run_y = extent.height * 0.5f +
                    (run_y - (0.0f -
                              (bounds.bottom + bounds.top) * 0.5f -
                              maximum_font_center) +
                     negative_height * 0.5f);
            break;
          }
          case TextVerticalAlignment::bottom:
            run_y = run_y + (extent.height + negative_height);
            break;
          default: break;
        }
      }
      if (!run.text().empty()) {
        run.render(
            commands, measurer, view.canvas_state,
            {.context = view.context,
             .outline_ratio = style.outline_ratio,
             .fill = style.fill,
             .stroke = style.stroke,
             .palette = view.palette,
             .pending_transform =
                 translated(view.transform,
                            run_x - outline_origin_offset(style), run_y)});
      }
      run_x = run.width(measurer) + run_x;
    }
    line_y = extent.height + line_y;
  }
}

}  // namespace florr::client::ui
