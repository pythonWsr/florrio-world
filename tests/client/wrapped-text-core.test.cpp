#include "ui/wrapped_text.hpp"

#include <cassert>
#include <cmath>
#include <cstddef>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace ui = florr::client::ui;
namespace render = florr::client::render;

namespace {

struct Measurement {
  std::string text;
  float font_size{};
};

struct Fixture {
  std::vector<Measurement> measurements;
  double bias{};

  static double width(void* context, std::string_view text,
                       float font_size) noexcept {
    auto& fixture = *static_cast<Fixture*>(context);
    fixture.measurements.push_back({std::string(text), font_size});
    return static_cast<double>(text.size()) * static_cast<double>(font_size) * 0.5 +
           fixture.bias;
  }

  render::TextMeasurementHost host(bool cache = true) noexcept {
    return {.context = this, .width = width, .cache_measurements = cache};
  }
};

std::vector<std::string> lines(const ui::WrappedText& wrapped) {
  std::vector<std::string> result;
  for (const auto& line : wrapped.lines()) result.emplace_back(line.text());
  return result;
}

void source_and_newline_lifetimes() {
  Fixture fixture;
  ui::WrappedText wrapped;
  wrapped.layout(10, fixture.host());
  assert(wrapped.lines().empty());

  std::string source = "\nalpha\n\nbeta\n";
  wrapped.set_text(source);
  source = "changed";
  wrapped.layout(1000, fixture.host());
  assert((lines(wrapped) == std::vector<std::string>{"", "alpha", "", "beta"}));
  wrapped.set_text("");
  wrapped.layout(1000, fixture.host());
  assert(wrapped.lines().empty());
}

void whitespace_and_explicit_breaks() {
  Fixture fixture;
  ui::WrappedText wrapped("  alpha  beta gamma  ");
  wrapped.layout(24, fixture.host());
  assert((lines(wrapped) == std::vector<std::string>{" ", "alpha", "beta", "gamma"}));
  wrapped.set_text("alpha,beta-gamma.delta/epsilon");
  wrapped.layout(24, fixture.host());
  assert((lines(wrapped) ==
          std::vector<std::string>{"alpha,", "beta-", "gamma.", "delta/epsilon"}));
  wrapped.set_text("abcdefghijk");
  wrapped.layout(1, fixture.host());
  assert((lines(wrapped) == std::vector<std::string>{"abcdefghijk"}));
}

void utf8_and_binary_source() {
  Fixture fixture;
  ui::WrappedText wrapped("\xe4\xb8\xad\xe6\x96\x87");
  wrapped.layout(24, fixture.host());
  assert((lines(wrapped) == std::vector<std::string>{"\xe4\xb8\xad", "\xe6\x96\x87"}));
  bool partial_measured = false;
  for (const auto& measurement : fixture.measurements)
    partial_measured |= measurement.text == "\xe4\xb8";
  assert(partial_measured);

  wrapped.set_text(std::string_view("a\0b c", 5));
  wrapped.layout(24, fixture.host());
  assert((lines(wrapped) == std::vector<std::string>{std::string("a\0b", 3), "c"}));
  wrapped.set_text("alpha\xe2\x80\x8b""beta");
  wrapped.layout(24, fixture.host());
  assert((lines(wrapped) ==
          std::vector<std::string>{"alpha\xe2\x80\x8b", "beta"}));
}

void width_cache_and_raw_precision() {
  Fixture fixture;
  ui::WrappedText wrapped("a,b c");
  assert(wrapped.layout(0, fixture.host()));
  auto count = fixture.measurements.size();
  assert(!wrapped.layout(std::numeric_limits<float>::epsilon() * 0.5f, fixture.host()));
  assert(fixture.measurements.size() == count);
  assert(wrapped.layout(std::numeric_limits<float>::epsilon(), fixture.host()));
  assert(fixture.measurements.size() > count);

  wrapped.set_text("a,b");
  fixture.measurements.clear();
  fixture.bias = 0x1p-30;
  wrapped.layout(14, fixture.host());
  assert(fixture.measurements[0].text == "a");
  assert(fixture.measurements.size() == 3);
  assert(fixture.measurements[1].text.empty());
}

void measurement_cache_and_invalidation() {
  Fixture fixture;
  ui::WrappedText wrapped("a,b c");
  wrapped.layout(24, fixture.host());
  render::TextMeasurer measurer(fixture.host());
  fixture.measurements.clear();
  assert((wrapped.measure(measurer) == ui::TextExtent{30, 44.8f}));
  assert(fixture.measurements.size() == 2);
  fixture.measurements.clear();
  wrapped.measure(measurer);
  assert(fixture.measurements.empty());

  wrapped.layout(25, fixture.host());
  fixture.measurements.clear();
  wrapped.measure(measurer);
  assert(fixture.measurements.empty());
  wrapped.invalidate_measurements();
  wrapped.measure(measurer);
  assert(fixture.measurements.size() == 2);

  wrapped.set_font_size(20);
  wrapped.layout(24, fixture.host());
  for (const auto& line : wrapped.lines()) assert(line.font_size() == 20);
  render::TextMeasurer uncached(fixture.host(false));
  fixture.measurements.clear();
  wrapped.invalidate_measurements();
  wrapped.measure(uncached);
  const auto count = fixture.measurements.size();
  wrapped.measure(uncached);
  assert(fixture.measurements.size() == count * 2);
}

}  // namespace

int main() {
  source_and_newline_lifetimes();
  whitespace_and_explicit_breaks();
  utf8_and_binary_source();
  width_cache_and_raw_precision();
  measurement_cache_and_invalidation();
}
