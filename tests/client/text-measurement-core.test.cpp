#include "render/text_measurement.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

using namespace florr::client::render;

namespace {

struct Host {
  std::uint32_t width_calls{};
  std::uint32_t bounds_calls{};
  std::uint32_t eviction_calls{};
  std::string text;
  float size{};
  double width_value{123.456789};
  static double width(void* context, std::string_view text, float size) noexcept {
    auto& self = *static_cast<Host*>(context);
    ++self.width_calls;
    self.text = text;
    self.size = size;
    return self.width_value;
  }
  static FontBounds bounds(void* context, float size) noexcept {
    ++static_cast<Host*>(context)->bounds_calls;
    return {-size, size * 0.25f};
  }
  static std::uint32_t evict(void* context, std::uint32_t count) noexcept {
    ++static_cast<Host*>(context)->eviction_calls;
    assert(count == TextMeasurer::font_cache_capacity);
    return count - 1;
  }
  TextMeasurementHost callbacks(bool native = false, bool cache = false) {
    return {this, width, bounds, evict, native, cache};
  }
};

void descriptor_width() {
  Host host;
  TextMeasurer uncached(host.callbacks());
  MeasuredText text("Ready", 24.25f);
  assert(uncached.width(text) == static_cast<float>(host.width_value));
  assert(host.text == "Ready" && host.size == 24.25f);
  host.width_value = 31.5;
  assert(uncached.width(text) == 31.5f);
  assert(host.width_calls == 2 && !text.cached());

  TextMeasurer cached(host.callbacks(false, true));
  assert(cached.width(text) == 31.5f && text.cached());
  host.width_value = 5;
  assert(uncached.width(text) == 31.5f);
  assert(host.width_calls == 3);
  text.set_text(std::string_view("a\0b", 3));
  assert(!text.cached() && text.text().size() == 3);
  assert(cached.width(text) == 5);
  assert(host.text.size() == 3);
  text.set_font_size(48);
  host.width_value = 9;
  assert(cached.width(text) == 9 && host.size == 48);
  text.invalidate();
  assert(!text.cached());
  text.set_text({});
  assert(cached.width(text) == 9 && host.text.empty());
}

void fallback() {
  Host host;
  TextMeasurer measure(host.callbacks());
  for (const float size : {0.0f, -0.0f, 1.0f, 16.3f, 10000.0f, -12.0f}) {
    const auto value = measure.font_bounds(size);
    assert(std::bit_cast<std::uint32_t>(value.top) ==
           std::bit_cast<std::uint32_t>(size * -9.0f / 10.0f));
    assert(std::bit_cast<std::uint32_t>(value.bottom) ==
           std::bit_cast<std::uint32_t>((size + size) / 10.0f));
  }
  assert(host.bounds_calls == 0 && measure.cached_font_count() == 0);
  const auto invalid = measure.font_bounds(std::numeric_limits<float>::quiet_NaN());
  assert(std::isnan(invalid.top) && std::isnan(invalid.bottom));
}

void bounded_native_cache() {
  Host host;
  TextMeasurer uncached(host.callbacks(true));
  uncached.font_bounds(20);
  uncached.font_bounds(20);
  assert(host.bounds_calls == 2 && uncached.cached_font_count() == 0);
  host.bounds_calls = 0;
  TextMeasurer measure(host.callbacks(true, true));
  assert((measure.font_bounds(20) == FontBounds{-20, 5}));
  assert((measure.font_bounds(20) == FontBounds{-20, 5}));
  assert(host.bounds_calls == 1 && measure.cached_font_count() == 1);
  measure.reset();
  assert(measure.cached_font_count() == 0);
  measure.font_bounds(0);
  measure.font_bounds(-0.0f);
  assert(host.bounds_calls == 2 && measure.cached_font_count() == 1);
  for (std::uint32_t index = 1; index < 500; ++index) {
    measure.font_bounds(static_cast<float>(index));
  }
  assert(measure.cached_font_count() == 500 && host.eviction_calls == 0);
  measure.font_bounds(500);
  assert(measure.cached_font_count() == 500 && host.eviction_calls == 1);
  for (std::uint32_t index = 0; index < 10; ++index) {
    measure.font_bounds(std::numeric_limits<float>::quiet_NaN());
  }
  assert(measure.cached_font_count() == 500 && host.eviction_calls == 11);
}

}  // namespace

int main() {
  descriptor_width();
  fallback();
  bounded_native_cache();
}
