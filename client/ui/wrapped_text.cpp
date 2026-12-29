#include "ui/wrapped_text.hpp"

#include "core/byte_memory.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace florr::client::ui {
namespace {

constexpr float outline_ratio = 0.12f;

double wrapping_outline_width(float font_size) noexcept {
  const float outline = font_size * outline_ratio;
  const float doubled = outline + outline;
  const auto integer =
      std::abs(doubled) < 0x1p31f
          ? static_cast<std::int32_t>(doubled)
          : std::numeric_limits<std::int32_t>::min();
  const auto shifted = static_cast<std::uint32_t>(integer) << 1u;
  return static_cast<double>(std::bit_cast<std::int32_t>(shifted));
}

bool continuation(char value) noexcept {
  return (static_cast<unsigned char>(value) & 0xc0u) == 0x80u;
}

bool skipped_space(char value) noexcept {
  return value == ' ' || value == '\n';
}

bool break_after_code_point(std::uint32_t value) noexcept {
  return value == 0x200bu ||
         (value >= 0x0c82u && value <= 0x0cf2u) ||
         (value >= 0x2e80u && value <= 0x2fdfu) ||
         (value >= 0x2ff0u && value <= 0x30ffu) ||
         (value >= 0x3105u && value <= 0x312cu) ||
         (value >= 0x3190u && value <= 0x9fffu) ||
         (value >= 0xf900u && value <= 0xfaffu) ||
         (value >= 0xfe30u && value <= 0xfe4fu) ||
         (value >= 0x20000u && value <= 0x2a6d6u) ||
         (value >= 0x2a700u && value <= 0x2b81fu) ||
         (value >= 0x2f800u && value <= 0x2fa1fu);
}

std::optional<std::size_t> break_after(std::string_view text,
                                     std::size_t position) noexcept {
  const char value = text[position];
  if (value == ',' || value == '-' || value == '.') return position + 1;
  if (continuation(value)) return {};
  const auto bytes = std::as_bytes(std::span(text.data(), text.size()));
  const auto scalar = core::decode_utf8_code_point(bytes.subspan(position));
  if (!scalar.ok() || !break_after_code_point(scalar.value)) return {};
  auto next = position + 1;
  while (next < text.size() && continuation(text[next])) ++next;
  return next;
}

std::size_t choose_boundary(std::string_view text,
                            std::size_t candidate) noexcept {
  if (candidate != text.size() && candidate != 0) {
    auto cursor = candidate;
    while (cursor != 0) {
      if (skipped_space(text[cursor])) return cursor;
      if (const auto next = break_after(text, cursor - 1)) return *next;
      --cursor;
    }
  } else if (candidate == text.size()) {
    return candidate;
  }

  for (std::size_t cursor = 0; cursor < text.size(); ++cursor) {
    if (skipped_space(text[cursor])) return cursor;
    if (const auto next = break_after(text, cursor)) return *next;
  }
  return text.size();
}

}  // namespace

WrappedTextLine::WrappedTextLine(std::string_view text, float font_size)
    : measured_(text, font_size) {}

TextExtent WrappedTextLine::measure(render::TextMeasurer& measurer) const noexcept {
  const auto measured = measure_checkbox_text(
      {measurer.width(measured_), measured_.font_size(), outline_ratio});
  return {measured.width, measured.height};
}

void WrappedTextLine::render(render::CanvasCommands& commands,
                             render::TextMeasurer& measurer,
                             const CheckboxCanvasState& state,
                             const CheckboxMeasuredTextView& view) const noexcept {
  render_measured_checkbox_text(commands, state, measurer, measured_, view);
}

WrappedText::WrappedText(std::string_view text, float font_size)
    : text_(text), font_size_(font_size) {}

void WrappedText::set_text(std::string_view text) {
  if (text_ == text) return;
  text_ = text;
  width_.reset();
}

void WrappedText::set_font_size(float font_size) noexcept {
  if (font_size_ == font_size) return;
  font_size_ = font_size;
  width_.reset();
  for (auto& line : lines_) line.measured_.set_font_size(font_size);
}

void WrappedText::append_line(std::size_t& index, std::string_view text) {
  if (index == lines_.size()) {
    lines_.emplace_back(text, font_size_);
  } else if (lines_[index].text() != text) {
    lines_[index].measured_.set_text(text);
  }
  ++index;
}

void WrappedText::wrap_segment(std::size_t& index, std::string_view segment,
                              float width,
                              const render::TextMeasurementHost& host) {
  if (segment.empty()) {
    append_line(index, {});
    return;
  }
  while (!segment.empty()) {
    std::size_t first = 0, count = segment.size();
    const auto padding = wrapping_outline_width(font_size_);
    while (count != 0) {
      const auto half = count / 2;
      const auto middle = first + half;
      const auto measured = host.width(host.context, segment.substr(0, middle),
                                       font_size_);
      if (measured + padding > static_cast<double>(width)) {
        count = half;
      } else {
        first = middle + 1;
        count -= half + 1;
      }
    }
    auto boundary = choose_boundary(segment, first);
    if (boundary == 0) {
      boundary = 1;
      while (boundary < segment.size() && continuation(segment[boundary]))
        ++boundary;
    }
    append_line(index, segment.substr(0, boundary));
    segment.remove_prefix(boundary);
    while (!segment.empty() && skipped_space(segment.front()))
      segment.remove_prefix(1);
  }
}

bool WrappedText::layout(float width, const render::TextMeasurementHost& host) {
  if (!host.width) __builtin_trap();
  if (width_ && std::abs(*width_ - width) <
                    std::numeric_limits<float>::epsilon())
    return false;
  width_ = width;
  std::size_t index = 0, first = 0;
  while (first < text_.size()) {
    const auto newline = text_.find('\n', first);
    const auto end = newline == std::string::npos ? text_.size() : newline;
    wrap_segment(index, std::string_view(text_).substr(first, end - first),
                 width, host);
    first = end + (newline != std::string::npos);
  }
  lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(index), lines_.end());
  return true;
}

TextExtent WrappedText::measure(render::TextMeasurer& measurer) const noexcept {
  TextExtent result;
  for (const auto& line : lines_) {
    const auto extent = line.measure(measurer);
    if (result.width < extent.width) result.width = extent.width;
    result.height += extent.height;
  }
  return result;
}

void WrappedText::invalidate_measurements() noexcept {
  for (auto& line : lines_) line.measured_.invalidate();
}

void render_wrapped_text(render::CanvasCommands& commands,
                         render::TextMeasurer& measurer, WrappedText& text,
                         float width, const render::TextMeasurementHost& host,
                         const WrappedTextView& view) {
  text.layout(width, host);
  float line_y = 0.0f;
  for (const auto& line : text.lines()) {
    const auto extent = line.measure(measurer);
    const float left = view.clip_origin.x + 0.0f;
    const float top = line_y + view.clip_origin.y;
    const float clipped_width = view.allocated.width > extent.width
                                    ? extent.width
                                    : view.allocated.width;
    const float clipped_height = extent.height < view.allocated.height
                                     ? extent.height
                                     : view.allocated.height;
    if (!(view.clip.left > left + clipped_width ||
          view.clip.left + view.clip.width < left ||
          view.clip.top > top + clipped_height ||
          view.clip.top + view.clip.height < top)) {
      const auto [a, b, c, d, x, y] = view.transform;
      const float zero_x = x * 0.0f;
      const float zero_y = y * 0.0f;
      const input::Affine translated{
          zero_x + a + c * 0.0f, zero_y + b + d * 0.0f,
          zero_x + c + a * 0.0f, zero_y + d + b * 0.0f,
          x + a * 0.0f + line_y * c, y + b * 0.0f + line_y * d};
      line.render(commands, measurer, view.canvas_state,
                   {.context = view.context,
                    .outline_ratio = outline_ratio,
                    .palette = view.palette,
                    .pending_transform = translated});
    }
    line_y = line_y + extent.height;
  }
}

}  // namespace florr::client::ui
