#include "ui/petal_card_badge.hpp"

#include <bit>
#include <cassert>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {

struct Measurement {
  double width{35};
  std::vector<float> fonts;
  std::vector<std::string> texts;

  static double measure(void* context, std::string_view text, float font) noexcept {
    auto& self = *static_cast<Measurement*>(context);
    self.fonts.push_back(font);
    self.texts.emplace_back(text);
    return self.width;
  }
};

}  // namespace

int main() {
  namespace core = florr::client::core;
  namespace render = florr::client::render;
  namespace ui = florr::client::ui;
  core::LocalizationCatalog catalog;
  catalog.load_resources(core::resources());
  assert(catalog.select_locale("en_US"));
  ui::GroupedQuantityFormatter formatter(catalog);
  Measurement host;
  render::TextMeasurer measurer({
      .context = &host, .width = Measurement::measure, .cache_measurements = true});
  render::MeasuredText text("1", 14);
  auto prepared = ui::prepare_petal_card_badge(
      text, formatter, measurer, true, 1, 0.12f);
  assert(prepared.width == 41 && !prepared.draw_cache_invalidated);
  assert(text.cached() && host.fonts == std::vector<float>{14});
  host.fonts.clear();
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, true, 1, 0.12f);
  assert(prepared.width == 41 && !prepared.draw_cache_invalidated);
  assert(host.fonts.empty());

  host.width = 100;
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, true, 2, 0);
  assert(prepared.width == 44 && prepared.draw_cache_invalidated);
  assert(text.text() == "2" && text.font_size() == 616.0f / 100.0f);
  assert(!text.cached() && host.fonts == std::vector<float>{14});
  host.fonts.clear();
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, false, 99, 0);
  assert(prepared.width == 44 && prepared.draw_cache_invalidated);
  assert(text.text() == "2" && host.fonts == std::vector<float>{14});
  host.fonts.clear();
  host.width = 44;
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, false, 99, 0);
  assert(prepared.width == 44 && prepared.draw_cache_invalidated);
  assert(text.font_size() == 14 && text.cached());
  host.fonts.clear();
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, false, 99, 0);
  assert(!prepared.draw_cache_invalidated && host.fonts.empty());

  const std::string resource =
      std::string("UI/Tooltip/Group0=before") + '\0' + "after{0}\n";
  catalog.load("badge_fixture", "badge.txt", resource);
  assert(catalog.select_locale("badge_fixture"));
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, true, 3, 0);
  assert(prepared.draw_cache_invalidated && text.text() == "before");
  catalog.load("badge_fixture", "badge.txt", "UI/Tooltip/Group0=before\n");
  prepared = ui::prepare_petal_card_badge(text, formatter, measurer, true, 4, 0);
  assert(!prepared.draw_cache_invalidated);

  Measurement uncached_host;
  render::TextMeasurer uncached({
      .context = &uncached_host, .width = Measurement::measure});
  render::MeasuredText retained(std::string("old\0tail", 8), 14);
  prepared = ui::prepare_petal_card_badge(
      retained, formatter, uncached, false, 1, 0);
  assert(retained.text().size() == 8 && !retained.cached());
  assert(!prepared.draw_cache_invalidated && uncached_host.texts[0].size() == 8);
  uncached_host.width = std::numeric_limits<double>::quiet_NaN();
  prepared = ui::prepare_petal_card_badge(
      retained, formatter, uncached, false, 1, 0);
  assert(std::isnan(prepared.width) && retained.font_size() == 14);
  assert(!prepared.draw_cache_invalidated);
  uncached_host.width = std::numeric_limits<double>::infinity();
  prepared = ui::prepare_petal_card_badge(
      retained, formatter, uncached, false, 1, 0);
  assert(prepared.width == 44 && retained.font_size() == 0 && !retained.cached());
  assert(prepared.draw_cache_invalidated);

  assert(render::text_outline_padding(14, 0.12f) == 6);
  assert(render::text_outline_padding(14, -0.12f) == -6);
  assert(render::text_outline_padding(1, 0x1p30f) == 0);
  assert(render::text_outline_padding(
      1, std::numeric_limits<float>::quiet_NaN()) == 0);
  assert(render::text_outline_padding(1, 0x1.fffffep29f) == -256.0f);
}
