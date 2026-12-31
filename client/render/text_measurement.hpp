#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

namespace florr::client::render {

struct FontBounds {
  float top{};
  float bottom{};

  bool operator==(const FontBounds&) const = default;
};

struct TextMeasurementHost {
  void* context{};
  double (*width)(void*, std::string_view, float) noexcept{};
  FontBounds (*font_bounds)(void*, float) noexcept{};
  std::uint32_t (*eviction_index)(void*, std::uint32_t) noexcept{};
  bool native_font_bounds{};
  bool cache_measurements{};
};

class MeasuredText {
 public:
  MeasuredText() = default;
  MeasuredText(std::string_view text, float font_size);

  void set_text(std::string_view text);
  void append_text(std::string_view text);
  void set_font_size(float font_size) noexcept;
  void invalidate() noexcept { width_.reset(); }
  std::string_view text() const noexcept { return text_; }
  float font_size() const noexcept { return font_size_; }
  bool cached() const noexcept { return width_.has_value(); }

 private:
  friend class TextMeasurer;
  std::string text_;
  float font_size_{};
  std::optional<float> width_;
};

class TextMeasurer {
 public:
  explicit TextMeasurer(TextMeasurementHost host) noexcept;

  float width(MeasuredText& text) const noexcept;
  FontBounds font_bounds(float font_size) noexcept;
  void reset() noexcept;
  std::size_t cached_font_count() const noexcept { return bounds_.size(); }
  bool cache_measurements() const noexcept { return host_.cache_measurements; }

  static constexpr std::size_t font_cache_capacity = 500;

 private:
  TextMeasurementHost host_;
  std::unordered_map<float, FontBounds> bounds_;
};

FontBounds fallback_font_bounds(float font_size) noexcept;
float text_outline_padding(float font_size, float outline_ratio) noexcept;

}  // namespace florr::client::render
