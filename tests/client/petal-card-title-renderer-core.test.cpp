#include "ui/petal_card_title_renderer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>

namespace {

namespace core = florr::client::core;
namespace render = florr::client::render;
namespace ui = florr::client::ui;

struct Host {
  render::CanvasCommands& commands;
  unsigned calls{};

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Host*>(context);
    ++self.calls;
    self.commands.set_font_size(9, font);
    return static_cast<double>(text.size()) * font * 0.5;
  }
};

void hidden_title_retains_its_owner() {
  static render::CanvasCommands commands;
  commands.reset();
  Host host{commands};
  render::TextMeasurer measurer({.context = &host, .width = Host::width,
                                 .cache_measurements = true});
  core::LocalizationCatalog catalog;
  render::MeasuredText text("retained", 16);
  bool dirty = true;
  const auto result = ui::render_petal_card_title(
      commands, text, dirty, catalog, measurer,
      {.type = 1, .show_title = false, .side = 70}, {.canvas = 77});
  assert(!result.placement && !result.draw_cache_invalidated);
  assert(dirty && text.text() == "retained" && text.font_size() == 16);
  assert(!text.cached() && host.calls == 0 && commands.command_size() == 0);
}

void drawing_preserves_independent_caches_and_affine_bits() {
  static render::CanvasCommands actual, expected;
  actual.reset();
  expected.reset();
  Host host{actual};
  render::TextMeasurer measurer({.context = &host, .width = Host::width,
                                 .cache_measurements = true});
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  render::MeasuredText text("old", 16);
  bool dirty = true;
  const ui::PetalCardTitleFrame frame{
      .type = 1, .show_title = true, .side = 70, .outline_ratio = 0};
  ui::PetalCardTitlePaint paint{.canvas = 77};
  const auto first = ui::render_petal_card_title(
      actual, text, dirty, catalog, measurer, frame, paint);
  assert(first.placement && first.draw_cache_invalidated && !dirty);
  assert(text.text() == "Basic" && text.font_size() == 14 && text.cached());
  assert(host.calls == 1);
  assert(first.placement->origin.x == -17.5f);

  paint.synchronized_transform = first.placement->transform;
  for (const bool negative_zero : {false, true}) {
    actual.clear();
    expected.clear();
    if (negative_zero) paint.synchronized_transform[1] = -0.0f;
    const auto result = ui::render_petal_card_title(
        actual, text, dirty, catalog, measurer, frame, paint);
    assert(result.placement && !result.draw_cache_invalidated);
    assert(host.calls == 1);
    std::optional<florr::client::input::Affine> pending;
    if (negative_zero) pending = first.placement->transform;
    ui::render_measured_checkbox_text(
        expected, {}, measurer, text, {.context = 77, .pending_transform = pending});
    assert(std::ranges::equal(actual.command_bytes(), expected.command_bytes()));
    assert(std::signbit(paint.synchronized_transform[1]) == negative_zero);
  }
}

}  // namespace

int main() {
  hidden_title_retains_its_owner();
  drawing_preserves_independent_caches_and_affine_bits();
}
