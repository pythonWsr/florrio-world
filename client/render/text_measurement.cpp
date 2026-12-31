#include "render/text_measurement.hpp"

#include <bit>
#include <cmath>
#include <iterator>
#include <limits>

namespace florr::client::render {

MeasuredText::MeasuredText(std::string_view text, float font_size)
    : text_(text), font_size_(font_size) {}

void MeasuredText::set_text(std::string_view text) {
  text_ = text;
  invalidate();
}

void MeasuredText::append_text(std::string_view text) {
  if (text.empty()) return;
  text_.append(text);
  invalidate();
}

void MeasuredText::set_font_size(float font_size) noexcept {
  font_size_ = font_size;
  invalidate();
}

TextMeasurer::TextMeasurer(TextMeasurementHost host) noexcept : host_(host) {
  if (!host_.width ||
      (host_.native_font_bounds &&
       (!host_.font_bounds ||
        (host_.cache_measurements && !host_.eviction_index)))) {
    __builtin_trap();
  }
}

float TextMeasurer::width(MeasuredText& text) const noexcept {
  if (text.width_) return *text.width_;
  const auto value = static_cast<float>(
      host_.width(host_.context, text.text_, text.font_size_));
  if (host_.cache_measurements) text.width_ = value;
  return value;
}

FontBounds TextMeasurer::font_bounds(float font_size) noexcept {
  if (!host_.native_font_bounds) return fallback_font_bounds(font_size);
  if (const auto found = bounds_.find(font_size); found != bounds_.end()) {
    return found->second;
  }

  const auto measured = host_.font_bounds(host_.context, font_size);
  if (bounds_.size() >= font_cache_capacity) {
    const auto index = host_.eviction_index(
        host_.context, static_cast<std::uint32_t>(bounds_.size()));
    if (index >= bounds_.size()) __builtin_trap();
    bounds_.erase(std::next(bounds_.begin(), index));
  }
  if (!host_.cache_measurements) return measured;
  bounds_.emplace(font_size, measured);
  return measured;
}

void TextMeasurer::reset() noexcept { bounds_.clear(); }

FontBounds fallback_font_bounds(float font_size) noexcept {
  return {font_size * -9.0f / 10.0f, (font_size + font_size) / 10.0f};
}

float text_outline_padding(float font_size, float outline_ratio) noexcept {
  const float stroke = font_size * outline_ratio;
  const float doubled = stroke + stroke;
  const auto truncated = std::abs(doubled) < 0x1p31f
      ? static_cast<std::int32_t>(doubled)
      : std::numeric_limits<std::int32_t>::min();
  const auto wrapped = static_cast<std::uint32_t>(truncated) << 1;
  return static_cast<float>(std::bit_cast<std::int32_t>(wrapped));
}

}  // namespace florr::client::render
