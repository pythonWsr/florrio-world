#if defined(CLIENT_BROWSER_RUNTIME)

#include "host/linear_memory.hpp"
#include "render/text_measurement.hpp"

#include <emscripten/emscripten.h>

#include <cstdint>
#include <cstring>
#include <optional>
#include <random>
#include <string_view>

EM_JS(void, prepare_text_host, (), {
  if (!Module['clientMeasureText']) {
    const context = typeof OffscreenCanvas !== 'undefined'
      ? new OffscreenCanvas(1, 1).getContext('2d')
      : document.createElement('canvas').getContext('2d');
    Module['clientMeasureText'] = (text, size) => {
      context.font = '700 ' + ((2048 * size | 0) / 2048) +
        'px Game, Microsoft YaHei, sans-serif';
      return context.measureText(text);
    };
  }
  if (Module['clientFontBoundsAvailable'] === undefined) {
    Module['clientFontBoundsAvailable'] = typeof TextMetrics !== 'undefined' &&
      'fontBoundingBoxDescent' in TextMetrics.prototype;
  }
});

EM_JS(int, native_font_bounds_available, (), {
  return !!Module['clientFontBoundsAvailable'];
});

EM_JS(double, measure_browser_text,
      (const char* text, std::uint32_t length, float size), {
  const state = measure_browser_text.state ||
    (measure_browser_text.state = {
      decoder: new TextDecoder('utf8'), decodedBytes: 0
    });
  state.decodedBytes += length;
  if (state.decodedBytes > 10485760) {
    state.decodedBytes = 0;
    state.decoder = new TextDecoder('utf8');
  }
  const decoded = state.decoder.decode(
    HEAPU8.subarray(text, text + length));
  return Module['clientMeasureText'](decoded, size).width;
});

EM_JS(void, measure_browser_font, (float size, float* top, float* bottom), {
  const measured = Module['clientMeasureText']('0aA-_', size);
  setValue(top, -measured.fontBoundingBoxAscent, 'float');
  setValue(bottom, measured.fontBoundingBoxDescent, 'float');
});
EM_JS_DEPS(browser_font_dependencies, "$setValue");

namespace {

using florr::client::render::FontBounds;
using florr::client::render::MeasuredText;
using florr::client::render::TextMeasurementHost;
using florr::client::render::TextMeasurer;

MeasuredText text;
std::optional<TextMeasurer> measurer;
std::minstd_rand eviction_random;

double measure_width(void*, std::string_view value, float size) noexcept {
  return measure_browser_text(value.data(),
                              static_cast<std::uint32_t>(value.size()), size);
}

FontBounds measure_bounds(void*, float size) noexcept {
  FontBounds bounds;
  measure_browser_font(size, &bounds.top, &bounds.bottom);
  return bounds;
}

std::uint32_t evict_font(void*, std::uint32_t count) noexcept {
  return std::uniform_int_distribution<std::uint32_t>(0, count - 1)(
      eviction_random);
}

TextMeasurer& measurements() {
  if (!measurer) {
    prepare_text_host();
    measurer.emplace(TextMeasurementHost{
        nullptr, measure_width, measure_bounds, evict_font,
        native_font_bounds_available() != 0, false});
  }
  return *measurer;
}

}  // namespace

extern "C" {

void initialize();

EMSCRIPTEN_KEEPALIVE void client_runtime_reset() {
  initialize();
  text = {};
  measurer.reset();
  eviction_random.seed();
}

EMSCRIPTEN_KEEPALIVE void client_text_set(std::uint32_t pointer,
                                         std::uint32_t length, float size) {
  const auto bytes = florr::client::core::wasm_memory().region(pointer, length);
  text = MeasuredText(
      {reinterpret_cast<const char*>(bytes.data()), bytes.size()}, size);
}

EMSCRIPTEN_KEEPALIVE float client_text_width() {
  return measurements().width(text);
}

EMSCRIPTEN_KEEPALIVE float client_font_top(float size) {
  return measurements().font_bounds(size).top;
}

EMSCRIPTEN_KEEPALIVE float client_font_bottom(float size) {
  return measurements().font_bounds(size).bottom;
}

EMSCRIPTEN_KEEPALIVE void client_font_measure(
    float size, std::uint32_t top, std::uint32_t bottom) {
  const auto memory = florr::client::core::wasm_memory();
  const auto top_output = memory.region(top, sizeof(float));
  const auto bottom_output = memory.region(bottom, sizeof(float));
  const auto bounds = measurements().font_bounds(size);
  std::memcpy(top_output.data(), &bounds.top, sizeof(float));
  std::memcpy(bottom_output.data(), &bounds.bottom, sizeof(float));
}

EMSCRIPTEN_KEEPALIVE std::uint32_t client_font_cache_count() {
  return static_cast<std::uint32_t>(measurements().cached_font_count());
}

}  // extern "C"

#endif
