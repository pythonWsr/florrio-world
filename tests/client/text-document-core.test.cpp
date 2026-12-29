#include "ui/text_document.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <string>

using namespace florr::client;

namespace {

struct Host {
  std::size_t calls{};
  double scale{0.5};

  render::TextMeasurementHost callbacks(bool cache = true) noexcept {
    return {
        .context = this,
        .width = [](void* context, std::string_view text,
                    float font_size) noexcept {
          auto& self = *static_cast<Host*>(context);
          ++self.calls;
          return static_cast<double>(text.size()) * font_size * self.scale;
        },
        .cache_measurements = cache,
    };
  }
};

void literal_construction_and_ownership() {
  Host host;
  render::TextMeasurer measure(host.callbacks());
  auto empty = ui::make_single_line_text_document({});
  assert(empty.lines().size() == 1);
  assert(empty.line(0).runs().empty());
  assert((empty.measure(measure) == ui::TextExtent{0.0f, 0.0f}));
  assert(host.calls == 0);
  assert(empty.line(0).horizontal_alignment() ==
         ui::TextHorizontalAlignment::start);
  assert(empty.line(0).vertical_alignment() ==
         ui::TextVerticalAlignment::font_center);

  std::string source = "A<c>red</c>\nB";
  const std::array atoms{ui::TextAtom{source}};
  auto literal = ui::make_single_line_text_document(atoms);
  source.assign("replaced");
  assert(literal.lines().size() == 1);
  assert(literal.line(0).runs().size() == 1);
  assert(literal.line(0).runs()[0].text() == "A<c>red</c>\nB");
  assert(literal.line(0).runs()[0].style().font_size == 16.0f);
  assert(literal.line(0).runs()[0].style().outline_ratio == 0.12f);
  assert((literal.measure(measure) ==
          ui::TextExtent{104.0f, static_cast<float>(16.0 * 1.4)}));

  const std::array empty_atom{ui::TextAtom{}};
  auto empty_text = ui::make_single_line_text_document(empty_atom);
  assert(empty_text.line(0).runs().size() == 1);
  assert((empty_text.measure(measure) ==
          ui::TextExtent{0.0f, static_cast<float>(16.0 * 1.4)}));
  static render::CanvasCommands commands;
  commands.reset();
  ui::render_text_document(commands, measure, empty_text, {});
  assert(commands.command_bytes().empty());
}

void style_merging() {
  ui::TextLine line;
  line.append({"one "});
  line.append({"two"});
  assert(line.runs().size() == 1 && line.runs()[0].text() == "one two");
  line.append({"", {.stroke = {3, 4, 5}}});
  assert(line.runs().size() == 2);
  line.append({"", {.font_size = 18.0f}});
  assert(line.runs().size() == 3);
  line.append({"", {.fill = {1, 2, 3}}});
  assert(line.runs().size() == 4);
  line.append({"", {.outline_ratio = 0.0f}});
  assert(line.runs().size() == 5);

  for (const auto ratio : {0.0f, -0.0f, -0.25f}) {
    ui::TextLine no_stroke;
    no_stroke.append({"a", {.outline_ratio = ratio, .stroke = {1, 2, 3}}});
    no_stroke.append({"b", {.outline_ratio = ratio, .stroke = {9, 8, 7}}});
    assert(no_stroke.runs().size() == 1);
    assert(no_stroke.runs()[0].text() == "ab");
    assert((no_stroke.runs()[0].style().stroke == ui::CheckboxColor{1, 2, 3}));
  }
  const float nan = std::numeric_limits<float>::quiet_NaN();
  ui::TextLine unordered_font;
  unordered_font.append({"a", {.font_size = nan}});
  unordered_font.append({"b", {.font_size = nan}});
  assert(unordered_font.runs().size() == 2);
  ui::TextLine unordered_outline;
  unordered_outline.append({"a", {.outline_ratio = nan}});
  unordered_outline.append({"b", {.outline_ratio = nan}});
  assert(unordered_outline.runs().size() == 2);
}

void measurements_and_invalidation() {
  Host host;
  render::TextMeasurer uncached(host.callbacks(false));
  render::TextMeasurer cached(host.callbacks());
  const std::array atoms{ui::TextAtom{"A", {.font_size = 18.0f}},
                         ui::TextAtom{"BC", {.font_size = 12.0f}}};
  auto document = ui::make_single_line_text_document(atoms);
  auto& line = document.line(0);
  const ui::TextExtent measured{21.0f, static_cast<float>(18.0 * 1.4)};
  assert(line.measure(uncached) == measured);
  assert(line.measure(uncached) == measured && host.calls == 2);
  line.set_minimum_height(36.0f);
  assert((line.measure(uncached) == ui::TextExtent{21.0f, 36.0f}));
  assert(host.calls == 4);
  assert((line.measure(cached) == ui::TextExtent{21.0f, 36.0f}));
  assert(host.calls == 6);
  assert((line.measure(uncached) == ui::TextExtent{21.0f, 36.0f}));
  assert(host.calls == 6);
  document.invalidate_measurements();
  host.scale = 1.0;
  assert((document.measure(cached) == ui::TextExtent{42.0f, 36.0f}));
  assert(host.calls == 8);
  line.append({"", {.font_size = 12.0f}});
  assert((document.measure(cached) == ui::TextExtent{42.0f, 36.0f}));
  assert(host.calls == 8);
  line.append({"D", {.font_size = 12.0f}});
  assert((document.measure(cached) == ui::TextExtent{54.0f, 36.0f}));
  assert(host.calls == 9);

  document.append_line().set_minimum_height(7.0f);
  assert((document.measure(cached) == ui::TextExtent{54.0f, 43.0f}));
  auto& last = document.line(1);
  last.set_minimum_height(std::numeric_limits<float>::quiet_NaN());
  last.append({"text"});
  assert(std::isnan(last.measure(cached).height));
  assert(std::isnan(document.measure(cached).height));
}

void expect_commands(const render::CanvasCommands& actual,
                     const render::CanvasCommands& expected) {
  const auto bytes = actual.command_bytes();
  const auto wanted = expected.command_bytes();
  assert(bytes.size() == wanted.size());
  assert(std::equal(bytes.begin(), bytes.end(), wanted.begin()));
}

void expected_run(render::CanvasCommands& commands, std::string_view text,
                  float font_size, float width, float left, float top) {
  commands.save(77);
  commands.set_transform(77, {1, 0, 0, 1, left, top});
  const auto bounds = render::fallback_font_bounds(font_size);
  const auto extent = ui::measure_checkbox_text({width, font_size, 0.12f});
  const float x = extent.width * 0.5f;
  const float y = static_cast<float>(
      static_cast<double>((bounds.top + bounds.bottom) * -0.5f) +
      static_cast<double>(extent.height * 0.5f));
  commands.set_font_size(77, font_size);
  commands.set_line_join(77, render::LineJoin::round);
  commands.set_line_cap(77, render::LineCap::round);
  commands.set_text_align(77, render::TextAlign::center);
  commands.set_font_size(77, font_size);
  commands.set_line_width(77, font_size * 0.12f);
  commands.set_stroke_color(77, 0, 0, 0);
  commands.set_fill_color(77, 255, 255, 255);
  commands.stroke_text(77, text, x, y);
  commands.fill_text(77, text, x, y);
  commands.begin_path(77);
  commands.restore(77);
}

void mixed_vertical_placement() {
  Host host;
  render::TextMeasurer measure(host.callbacks());
  const std::array atoms{ui::TextAtom{"A", {.font_size = 18.0f}},
                         ui::TextAtom{"BC", {.font_size = 12.0f}}};
  auto document = ui::make_single_line_text_document(atoms);
  document.line(0).set_minimum_height(36.0f);
  constexpr std::array placements{
      std::array{20.0f, 20.0f},
      std::array{25.399999618530273f, 29.600000381469727f},
      std::array{25.399999618530273f, 31.700000762939453f},
      std::array{30.799999237060547f, 39.200000762939453f},
  };
  static render::CanvasCommands actual, expected;
  for (std::size_t index = 0; index < placements.size(); ++index) {
    actual.reset();
    expected.reset();
    document.line(0).set_vertical_alignment(
        static_cast<ui::TextVerticalAlignment>(index));
    ui::render_text_document(
        actual, measure, document, {.context = 77, .origin = {10.0f, 20.0f}});
    expected_run(expected, "A", 18.0f, 9.0f, 6.0f, placements[index][0]);
    expected_run(expected, "BC", 12.0f, 12.0f, 17.0f, placements[index][1]);
    expect_commands(actual, expected);
  }
}

void horizontal_placement_and_single_run() {
  Host host;
  render::TextMeasurer measure(host.callbacks());
  ui::TextDocument document;
  const std::array wide{ui::TextAtom{"LONG", {.font_size = 18.0f}}};
  const std::array narrow{ui::TextAtom{"A", {.font_size = 18.0f}}};
  document.append_line(wide);
  document.append_line(narrow);
  document.line(0).set_minimum_height(36.0f);
  document.line(1).set_minimum_height(36.0f);
  static render::CanvasCommands actual, expected;
  for (const auto vertical :
       {ui::TextVerticalAlignment::top, ui::TextVerticalAlignment::center,
        ui::TextVerticalAlignment::font_center,
        ui::TextVerticalAlignment::bottom}) {
    document.line(0).set_vertical_alignment(vertical);
    document.line(1).set_vertical_alignment(vertical);
    for (unsigned horizontal = 0; horizontal < 3; ++horizontal) {
      document.line(1).set_horizontal_alignment(
          static_cast<ui::TextHorizontalAlignment>(horizontal));
      actual.reset();
      expected.reset();
      ui::render_text_document(
          actual, measure, document,
          {.context = 77, .origin = {10.0f, 20.0f}});
      expected_run(expected, "LONG", 18.0f, 36.0f, 6.0f, 20.0f);
      expected_run(expected, "A", 18.0f, 9.0f,
                   6.0f + static_cast<float>(horizontal) * 13.5f, 56.0f);
      expect_commands(actual, expected);
    }
  }
}

void descriptor_font_bounds_surface() {
  Host host;
  render::TextMeasurer measure(host.callbacks());
  const std::array atoms{
      ui::TextAtom{"A", {.font_size = 18.0f}},
      ui::TextAtom{"BC", {.font_size = 12.0f}},
  };
  auto document = ui::make_single_line_text_document(atoms);
  document.line(0).set_minimum_height(36.0f);
  static render::CanvasCommands actual, expected;
  actual.reset();
  expected.reset();
  ui::TextDocumentMeasurementSurface surface(
      actual, 9, 10.0f, input::Affine{1, 0, 0, 1, 3, 4});
  const ui::TextDocumentView view{
      .context = 77,
      .origin = {10.0f, 20.0f},
      .measurement_surface = &surface,
  };
  ui::render_text_document(actual, measure, document, view);
  expected.set_transform(9, {1, 0, 0, 1, 3, 4});
  expected.set_font_size(9, 18.0f);
  expected.set_font_size(9, 10.0f);
  expected.set_font_size(9, 12.0f);
  expected.set_font_size(9, 10.0f);
  expected_run(expected, "A", 18.0f, 9.0f, 6.0f, 25.399999618530273f);
  expected_run(expected, "BC", 12.0f, 12.0f, 17.0f, 31.700000762939453f);
  expect_commands(actual, expected);

  actual.reset();
  expected.reset();
  document.invalidate_measurements();
  ui::render_text_document(actual, measure, document, view);
  expected_run(expected, "A", 18.0f, 9.0f, 6.0f, 25.399999618530273f);
  expected_run(expected, "BC", 12.0f, 12.0f, 17.0f, 31.700000762939453f);
  expect_commands(actual, expected);
}

}  // namespace

int main() {
  literal_construction_and_ownership();
  style_merging();
  measurements_and_invalidation();
  mixed_vertical_placement();
  horizontal_placement_and_single_run();
  descriptor_font_bounds_surface();
}
