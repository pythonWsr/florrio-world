#include "ui/petal_card_title.hpp"

#include <cassert>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {

struct Measurement {
  double factor{0.5};
  double fixed{-1};
  std::vector<float> fonts;

  static double width(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Measurement*>(context);
    self.fonts.push_back(font);
    return self.fixed >= 0 ? self.fixed
        : static_cast<double>(text.size()) * static_cast<double>(font) * self.factor;
  }
};

}  // namespace

int main() {
  namespace render = florr::client::render;
  using florr::client::ui::fit_petal_card_title;
  Measurement host;
  render::TextMeasurer measurer({
      .context = &host, .width = Measurement::width, .cache_measurements = true});
  render::MeasuredText short_text("Basic", 14);
  assert(!fit_petal_card_title(short_text, measurer, 70, 0.12f));
  assert(short_text.font_size() == 14);
  assert(host.fonts == std::vector<float>{14});
  host.fonts.clear();
  assert(!fit_petal_card_title(short_text, measurer, 70, 0.12f));
  assert(host.fonts.empty());

  render::MeasuredText long_text(std::string(100, 'x'), 14);
  assert(fit_petal_card_title(long_text, measurer, 70, 0.12f));
  assert(long_text.font_size() == 6);
  assert(host.fonts == std::vector<float>({14, 13, 12, 11, 10, 9, 8, 7, 6}));
  host.fonts.clear();

  host.fixed = 59.5;
  render::MeasuredText equal_width("x", 14);
  assert(fit_petal_card_title(equal_width, measurer, 70, 0));
  assert(equal_width.font_size() == 6);
  assert(host.fonts.size() == 9);
  host.fonts.clear();
  host.fixed = std::nextafter(59.5f, 0.0f);
  render::MeasuredText below_width("x", 14);
  assert(!fit_petal_card_title(below_width, measurer, 70, 0));
  assert(host.fonts.size() == 1);

  host.fonts.clear();
  render::MeasuredText unordered("x", 14);
  assert(fit_petal_card_title(unordered, measurer,
      std::numeric_limits<float>::quiet_NaN(), 0.12f));
  assert(std::isnan(unordered.font_size()));
  assert(host.fonts.size() == 9);

  namespace core = florr::client::core;
  namespace ui = florr::client::ui;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  host.fixed = -1;
  host.fonts.clear();
  render::MeasuredText title("stale", 14);
  (void)measurer.width(title);
  host.fonts.clear();
  bool dirty = true;
  ui::PetalCardTitleFrame frame{
      .type = 0, .show_title = true, .side = 70, .outline_ratio = 0.12f};
  auto prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(!prepared.placement && !prepared.draw_cache_invalidated);
  assert(dirty && title.text() == "stale" && title.cached() && host.fonts.empty());
  frame.type = 1;
  frame.show_title = false;
  prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(!prepared.placement && !prepared.draw_cache_invalidated);
  assert(dirty && title.text() == "stale" && title.cached() && host.fonts.empty());

  frame.show_title = true;
  prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(!dirty && title.text() == "Basic" && title.font_size() == 14);
  assert(prepared.placement && prepared.draw_cache_invalidated);
  assert(prepared.placement->origin.x == -20.5f);
  assert(prepared.placement->origin.y == 7.19999980926513671875f);
  assert(host.fonts == std::vector<float>{14});
  host.fonts.clear();
  dirty = true;
  prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(!dirty && !prepared.draw_cache_invalidated && prepared.placement);
  assert(host.fonts.empty());

  frame.side = 140;
  prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(!prepared.draw_cache_invalidated && prepared.placement);
  assert(title.font_size() == 14 && host.fonts.empty());
  assert(prepared.placement->origin.x == -20.5f);
  assert(prepared.placement->origin.y == 24.200000762939453125f);

  const std::string value("before\0after", 12);
  const auto loaded = catalog.load(
      "title_fixture", "title.txt", std::string("UI/Petal/Name=") + value);
  assert(loaded.loaded == 1 && loaded.invalid == 0);
  assert(catalog.select_locale("title_fixture"));
  dirty = true;
  prepared = ui::prepare_petal_card_title(title, dirty, catalog, measurer, frame);
  assert(prepared.draw_cache_invalidated && title.text() == value);
  assert(title.text().size() == 12);

  Measurement uncached_host;
  render::TextMeasurer uncached({
      .context = &uncached_host, .width = Measurement::width});
  render::MeasuredText uncached_title("Basic", 14);
  assert(catalog.select_locale("en_US"));
  frame.side = 70;
  dirty = true;
  prepared = ui::prepare_petal_card_title(
      uncached_title, dirty, catalog, uncached, frame);
  assert(!dirty && !prepared.draw_cache_invalidated && prepared.placement);
  assert(!uncached_title.cached());
  assert(uncached_host.fonts == std::vector<float>({14, 14}));
}
